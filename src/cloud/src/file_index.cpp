#include <QFile>
#include <QSaveFile>
#include <QTextStream>

#include <rbl_error.h>
#include <rbl_logger.h>
#include <rbl_statistics.h>

#include "file_index.h"

void FileIndex::_init(const FileIndex *pFileIndex)
{
    if (pFileIndex)
    {
        this->index = pFileIndex->index;
        this->totals = pFileIndex->totals;
        this->userTotals = pFileIndex->userTotals;
    }
}

FileIndex::FileIndex()
{
    this->_init();
}

FileIndex::FileIndex(const FileIndex &fileIndex)
{
    this->_init(&fileIndex);
}

FileIndex::~FileIndex()
{

}

FileIndex &FileIndex::operator =(const FileIndex &fileIndex)
{
    this->_init(&fileIndex);
    return (*this);
}

void FileIndex::readFromFile(const QString &fileName)
{
    QFile indexFile(fileName);
    if (!indexFile.exists())
    {
        return;
    }

    if(!indexFile.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        throw RError(RError::Type::OpenFile,R_ERROR_REF,
                     "Failed to open index file \"%s\" for reading. %s.",
                     indexFile.fileName().toUtf8().constData(),
                     indexFile.errorString().toUtf8().constData());
    }

    QTextStream in(&indexFile);

    while(!in.atEnd())
    {
        RFileInfo info = RFileInfo::fromString(in.readLine());
        this->registerObject(info);
    }

    indexFile.close();
}

void FileIndex::writeToFile(const QString &fileName) const
{
    // Atomic write: a crash mid-write must never leave a truncated index,
    // which would make the stored files unreachable.
    QSaveFile indexFile(fileName);
    if(!indexFile.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        throw RError(RError::Type::OpenFile,R_ERROR_REF,
                     "Failed to open index file \"%s\" for writing. %s.",
                     indexFile.fileName().toUtf8().constData(),
                     indexFile.errorString().toUtf8().constData());
    }

    {
        QTextStream out(&indexFile);
        for (auto iter = this->index.cbegin(); iter != this->index.cend(); ++iter)
        {
            out << iter.value().toString() << "\n";
        }
        out.flush();
        if (out.status() != QTextStream::Ok)
        {
            indexFile.cancelWriting();
        }
    }

    if (!indexFile.commit())
    {
        throw RError(RError::Type::WriteFile,R_ERROR_REF,
                     "Failed to write index file \"%s\". %s.",
                     fileName.toUtf8().constData(),
                     indexFile.errorString().toUtf8().constData());
    }
}

void FileIndex::registerObject(const RFileInfo &fileInfo)
{
    auto iter = this->index.find(fileInfo.getId());
    if (iter != this->index.end())
    {
        // Replacing an entry: size or owner may have changed.
        this->removeFromTotals(iter.value());
        iter.value() = fileInfo;
    }
    else
    {
        this->index.insert(fileInfo.getId(),fileInfo);
    }
    this->addToTotals(fileInfo);
}

RFileInfo FileIndex::unregisterObject(const QUuid &id)
{
    auto iter = this->index.find(id);
    if (iter == this->index.end())
    {
        return RFileInfo();
    }
    RFileInfo fileInfo = iter.value();
    this->removeFromTotals(fileInfo);
    this->index.erase(iter);
    return fileInfo;
}

void FileIndex::addToTotals(const RFileInfo &fileInfo)
{
    this->totals.size += fileInfo.getSize();
    this->totals.count++;

    StoreTotals &userTotal = this->userTotals[fileInfo.getAccessRights().getOwner().getUser()];
    userTotal.size += fileInfo.getSize();
    userTotal.count++;
}

void FileIndex::removeFromTotals(const RFileInfo &fileInfo)
{
    this->totals.size -= fileInfo.getSize();
    this->totals.count--;

    const QString &user = fileInfo.getAccessRights().getOwner().getUser();
    auto iter = this->userTotals.find(user);
    if (iter != this->userTotals.end())
    {
        iter->size -= fileInfo.getSize();
        iter->count--;
        if (iter->count <= 0)
        {
            this->userTotals.erase(iter);
        }
    }
}

bool FileIndex::objectExists(QUuid objectId) const
{
    return this->index.contains(objectId);
}

RFileInfo FileIndex::getObjectInfo(const QUuid &id) const
{
    return this->index[id];
}

qsizetype FileIndex::getSize() const
{
    return this->index.size();
}

qint64 FileIndex::findStoreSize(const QString &user) const
{
    if (user.isEmpty())
    {
        return this->totals.size;
    }
    return this->userTotals.value(user).size;
}

qint64 FileIndex::findStoreCount(const QString &user) const
{
    if (user.isEmpty())
    {
        return this->totals.count;
    }
    return this->userTotals.value(user).count;
}

QJsonObject FileIndex::getStatisticsJson() const
{
    RLogger::debug("[%s] Producting statistics\n",QString("FileIndex").toUtf8().constData());
    QJsonObject jObject;

    RRVector fileSize(this->index.count());

    uint i=0;
    for (auto it = this->index.cbegin(); it != this->index.cend(); ++it)
    {
        fileSize[i++] = it.value().getSize();
    }

    jObject["files"] = RStatistics(fileSize).toJson();
    jObject["bytes"] = this->findStoreSize();
    jObject["size"] = this->getSize();

    return jObject;
}
