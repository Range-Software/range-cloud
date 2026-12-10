#include <QJsonArray>

#include "file_audit_event.h"

const QString FileAuditEvent::Result::Success = "success";
const QString FileAuditEvent::Result::Denied = "denied";
const QString FileAuditEvent::Result::Failed = "failed";

void FileAuditEvent::_init(const FileAuditEvent *pFileAuditEvent)
{
    if (pFileAuditEvent)
    {
        this->dateTime = pFileAuditEvent->dateTime;
        this->action = pFileAuditEvent->action;
        this->user = pFileAuditEvent->user;
        this->from = pFileAuditEvent->from;
        this->fileId = pFileAuditEvent->fileId;
        this->fileName = pFileAuditEvent->fileName;
        this->fileOwner = pFileAuditEvent->fileOwner;
        this->fileVersion = pFileAuditEvent->fileVersion;
        this->size = pFileAuditEvent->size;
        this->errorType = pFileAuditEvent->errorType;
        this->replacedFileIds = pFileAuditEvent->replacedFileIds;
    }
}

FileAuditEvent::FileAuditEvent()
    : size{0}
    , errorType{RError::None}
{
    this->_init();
}

FileAuditEvent::FileAuditEvent(const FileAuditEvent &fileAuditEvent)
{
    this->_init(&fileAuditEvent);
}

FileAuditEvent &FileAuditEvent::operator =(const FileAuditEvent &fileAuditEvent)
{
    this->_init(&fileAuditEvent);
    return (*this);
}

bool FileAuditEvent::isNull() const
{
    return this->action.isEmpty();
}

const QDateTime &FileAuditEvent::getDateTime() const
{
    return this->dateTime;
}

void FileAuditEvent::setDateTime(const QDateTime &dateTime)
{
    this->dateTime = dateTime;
}

const QString &FileAuditEvent::getAction() const
{
    return this->action;
}

void FileAuditEvent::setAction(const QString &action)
{
    this->action = action;
}

const QString &FileAuditEvent::getUser() const
{
    return this->user;
}

void FileAuditEvent::setUser(const QString &user)
{
    this->user = user;
}

const QString &FileAuditEvent::getFrom() const
{
    return this->from;
}

void FileAuditEvent::setFrom(const QString &from)
{
    this->from = from;
}

const QUuid &FileAuditEvent::getFileId() const
{
    return this->fileId;
}

void FileAuditEvent::setFileId(const QUuid &fileId)
{
    this->fileId = fileId;
}

const QString &FileAuditEvent::getFileName() const
{
    return this->fileName;
}

void FileAuditEvent::setFileName(const QString &fileName)
{
    this->fileName = fileName;
}

const QString &FileAuditEvent::getFileOwner() const
{
    return this->fileOwner;
}

void FileAuditEvent::setFileOwner(const QString &fileOwner)
{
    this->fileOwner = fileOwner;
}

const QString &FileAuditEvent::getFileVersion() const
{
    return this->fileVersion;
}

void FileAuditEvent::setFileVersion(const QString &fileVersion)
{
    this->fileVersion = fileVersion;
}

qint64 FileAuditEvent::getSize() const
{
    return this->size;
}

void FileAuditEvent::setSize(qint64 size)
{
    this->size = size;
}

RError::Type FileAuditEvent::getErrorType() const
{
    return this->errorType;
}

void FileAuditEvent::setErrorType(RError::Type errorType)
{
    this->errorType = errorType;
}

const QList<QUuid> &FileAuditEvent::getReplacedFileIds() const
{
    return this->replacedFileIds;
}

void FileAuditEvent::setReplacedFileIds(const QList<QUuid> &replacedFileIds)
{
    this->replacedFileIds = replacedFileIds;
}

QString FileAuditEvent::getResult() const
{
    if (this->errorType == RError::None)
    {
        return FileAuditEvent::Result::Success;
    }
    if (this->errorType == RError::Unauthorized)
    {
        return FileAuditEvent::Result::Denied;
    }
    return FileAuditEvent::Result::Failed;
}

FileAuditEvent FileAuditEvent::fromJson(const QJsonObject &json)
{
    FileAuditEvent event;

    event.dateTime = QDateTime::fromString(json["time"].toString(),Qt::ISODateWithMs);
    event.action = json["action"].toString();
    event.user = json["user"].toString();
    event.from = json["from"].toString();
    event.fileId = QUuid(json["fileId"].toString());
    event.fileName = json["fileName"].toString();
    event.fileOwner = json["fileOwner"].toString();
    event.fileVersion = json["fileVersion"].toString();
    event.size = json["size"].toInteger();
    event.errorType = RError::Type(json["errorType"].toInt(RError::None));
    const QJsonArray replacedArray = json["replacedFileIds"].toArray();
    for (const QJsonValue &value : replacedArray)
    {
        event.replacedFileIds.append(QUuid(value.toString()));
    }

    return event;
}

QJsonObject FileAuditEvent::toJson() const
{
    QJsonObject json;

    json["time"] = this->dateTime.toUTC().toString(Qt::ISODateWithMs);
    json["action"] = this->action;
    json["user"] = this->user;
    if (!this->from.isEmpty())
    {
        json["from"] = this->from;
    }
    if (!this->fileId.isNull())
    {
        json["fileId"] = this->fileId.toString(QUuid::WithoutBraces);
    }
    if (!this->fileName.isEmpty())
    {
        json["fileName"] = this->fileName;
    }
    if (!this->fileOwner.isEmpty())
    {
        json["fileOwner"] = this->fileOwner;
    }
    if (!this->fileVersion.isEmpty())
    {
        json["fileVersion"] = this->fileVersion;
    }
    json["size"] = this->size;
    json["result"] = this->getResult();
    json["errorType"] = int(this->errorType);
    if (this->errorType != RError::None)
    {
        json["error"] = RError::getTypeMessage(this->errorType);
    }
    if (!this->replacedFileIds.isEmpty())
    {
        QJsonArray replacedArray;
        for (const QUuid &id : this->replacedFileIds)
        {
            replacedArray.append(id.toString(QUuid::WithoutBraces));
        }
        json["replacedFileIds"] = replacedArray;
    }

    return json;
}
