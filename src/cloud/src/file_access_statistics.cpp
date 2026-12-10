#include <algorithm>

#include <QJsonArray>

#include <rcl_cloud_action.h>

#include "file_access_statistics.h"

static QJsonValue dateTimeToJson(const QDateTime &dateTime)
{
    return dateTime.isValid() ? QJsonValue(dateTime.toUTC().toString(Qt::ISODate)) : QJsonValue();
}

QJsonObject FileAccessStatistics::UserCounters::toJson() const
{
    QJsonObject json;
    json["uploads"] = this->uploads;
    json["downloads"] = this->downloads;
    json["updates"] = this->updates;
    json["metadataUpdates"] = this->metadataUpdates;
    json["removes"] = this->removes;
    json["denied"] = this->denied;
    json["failed"] = this->failed;
    json["bytesIn"] = this->bytesIn;
    json["bytesOut"] = this->bytesOut;
    json["lastActivity"] = dateTimeToJson(this->lastActivity);
    return json;
}

QJsonObject FileAccessStatistics::FileCounters::toJson(const QUuid &id) const
{
    QStringList downloaderList(this->downloaders.cbegin(),this->downloaders.cend());
    downloaderList.sort();

    QJsonObject json;
    json["id"] = id.toString(QUuid::WithoutBraces);
    json["fileName"] = this->fileName;
    json["fileOwner"] = this->fileOwner;
    json["downloads"] = this->downloads;
    json["updates"] = this->updates;
    json["metadataUpdates"] = this->metadataUpdates;
    json["denied"] = this->denied;
    json["downloaders"] = QJsonArray::fromStringList(downloaderList);
    json["uploadedBy"] = this->uploadedBy;
    json["uploadedAt"] = dateTimeToJson(this->uploadedAt);
    json["lastDownloadedBy"] = this->lastDownloadedBy;
    json["lastDownloadedAt"] = dateTimeToJson(this->lastDownloadedAt);
    json["lastUpdatedBy"] = this->lastUpdatedBy;
    json["lastUpdatedAt"] = dateTimeToJson(this->lastUpdatedAt);
    return json;
}

void FileAccessStatistics::record(const FileAuditEvent &event)
{
    const QString &action = event.getAction();

    if (action == RCloudAction::Action::ListFiles::key ||
        action == RCloudAction::Action::FileInfo::key)
    {
        // Read-only metadata requests are audited (optionally) but not counted.
        return;
    }

    bool isUpload = (action == RCloudAction::Action::FileUpload::key ||
                     action == RCloudAction::Action::FileReplace::key);
    bool isDownload = (action == RCloudAction::Action::FileDownload::key);
    bool isUpdate = (action == RCloudAction::Action::FileUpdate::key);
    bool isMetadataUpdate = (action == RCloudAction::Action::FileUpdateAccessOwner::key ||
                             action == RCloudAction::Action::FileUpdateAccessMode::key ||
                             action == RCloudAction::Action::FileUpdateVersion::key ||
                             action == RCloudAction::Action::FileUpdateTags::key);
    bool isRemove = (action == RCloudAction::Action::FileRemove::key);

    UserCounters &userCounters = this->users[event.getUser()];
    if (!userCounters.lastActivity.isValid() || userCounters.lastActivity < event.getDateTime())
    {
        userCounters.lastActivity = event.getDateTime();
    }

    if (event.getErrorType() != RError::None)
    {
        if (event.getErrorType() == RError::Unauthorized)
        {
            userCounters.denied++;
            // A denied upload refers to a file which was never stored.
            if (!isUpload && !event.getFileId().isNull())
            {
                FileCounters &fileCounters = this->files[event.getFileId()];
                fileCounters.fileName = event.getFileName();
                fileCounters.fileOwner = event.getFileOwner();
                fileCounters.denied++;
            }
        }
        else
        {
            userCounters.failed++;
        }
        return;
    }

    if (isUpload)
    {
        userCounters.uploads++;
        userCounters.bytesIn += event.getSize();

        FileCounters &fileCounters = this->files[event.getFileId()];
        fileCounters.fileName = event.getFileName();
        fileCounters.fileOwner = event.getFileOwner();
        fileCounters.uploadedBy = event.getUser();
        fileCounters.uploadedAt = event.getDateTime();

        for (const QUuid &replacedId : event.getReplacedFileIds())
        {
            this->files.remove(replacedId);
        }
    }
    else if (isDownload)
    {
        userCounters.downloads++;
        userCounters.bytesOut += event.getSize();

        FileCounters &fileCounters = this->files[event.getFileId()];
        fileCounters.fileName = event.getFileName();
        fileCounters.fileOwner = event.getFileOwner();
        fileCounters.downloads++;
        fileCounters.downloaders.insert(event.getUser());
        fileCounters.lastDownloadedBy = event.getUser();
        fileCounters.lastDownloadedAt = event.getDateTime();
    }
    else if (isUpdate || isMetadataUpdate)
    {
        FileCounters &fileCounters = this->files[event.getFileId()];
        fileCounters.fileName = event.getFileName();
        fileCounters.fileOwner = event.getFileOwner();
        fileCounters.lastUpdatedBy = event.getUser();
        fileCounters.lastUpdatedAt = event.getDateTime();
        if (isUpdate)
        {
            userCounters.updates++;
            userCounters.bytesIn += event.getSize();
            fileCounters.updates++;
        }
        else
        {
            userCounters.metadataUpdates++;
            fileCounters.metadataUpdates++;
        }
    }
    else if (isRemove)
    {
        userCounters.removes++;
        this->files.remove(event.getFileId());
    }
}

void FileAccessStatistics::retainFiles(const std::function<bool (const QUuid &)> &exists)
{
    for (auto iter = this->files.begin(); iter != this->files.end();)
    {
        if (exists(iter.key()))
        {
            ++iter;
        }
        else
        {
            iter = this->files.erase(iter);
        }
    }
}

bool FileAccessStatistics::findFile(const QUuid &id, FileCounters &fileCounters) const
{
    auto iter = this->files.constFind(id);
    if (iter == this->files.cend())
    {
        return false;
    }
    fileCounters = iter.value();
    return true;
}

QJsonObject FileAccessStatistics::toJson(qsizetype maxFiles) const
{
    QJsonObject jUsers;
    for (auto iter = this->users.cbegin(); iter != this->users.cend(); ++iter)
    {
        jUsers[iter.key()] = iter.value().toJson();
    }

    QList<QUuid> fileIds = this->files.keys();
    std::sort(fileIds.begin(),fileIds.end(),[this](const QUuid &a, const QUuid &b)
    {
        return this->files.constFind(a)->downloads > this->files.constFind(b)->downloads;
    });

    QJsonArray jFiles;
    for (qsizetype i = 0; i < fileIds.size() && i < maxFiles; i++)
    {
        const FileCounters &fileCounters = *this->files.constFind(fileIds.at(i));
        if (fileCounters.downloads == 0)
        {
            break;
        }
        jFiles.append(fileCounters.toJson(fileIds.at(i)));
    }

    QJsonObject json;
    json["users"] = jUsers;
    json["mostDownloadedFiles"] = jFiles;
    return json;
}
