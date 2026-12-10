#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QMutexLocker>

#include <rbl_logger.h>

#include "file_audit_log.h"

const QString FileAuditLog::fileNamePrefix = "file-audit-";
const QString FileAuditLog::fileNameSuffix = ".log";
const qsizetype FileAuditLog::maxQueryLimit = 10000;

FileAuditLog::FileAuditLog(const QString &directory, int retentionDays)
    : directory{QDir(directory).absolutePath()}
    , retentionDays{retentionDays}
{
    QDir dir(this->directory);
    if (!dir.exists() && !dir.mkpath(this->directory))
    {
        RLogger::error("[FileAuditLog] Failed to create directory \"%s\".\n",this->directory.toUtf8().constData());
    }
}

void FileAuditLog::append(const FileAuditEvent &event)
{
    QDate date = event.getDateTime().toUTC().date();
    QByteArray line = QJsonDocument(event.toJson()).toJson(QJsonDocument::Compact);
    line.append('\n');

    QMutexLocker locker(&this->mutex);

    QString filePath = this->buildFilePath(date);
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append))
    {
        RLogger::error("[FileAuditLog] Failed to open file \"%s\". %s\n",
                       filePath.toUtf8().constData(),
                       file.errorString().toUtf8().constData());
        return;
    }
    if (file.write(line) != line.size())
    {
        RLogger::error("[FileAuditLog] Failed to write to file \"%s\". %s\n",
                       filePath.toUtf8().constData(),
                       file.errorString().toUtf8().constData());
    }
    file.close();

    if (this->lastAppendDate != date)
    {
        this->lastAppendDate = date;
        locker.unlock();
        this->prune();
    }
}

void FileAuditLog::prune()
{
    if (this->retentionDays <= 0)
    {
        return;
    }

    QMutexLocker locker(&this->mutex);

    QDate oldestKept = QDateTime::currentDateTimeUtc().date().addDays(-this->retentionDays);
    const QList<QPair<QDate,QString>> files = this->listFiles();
    for (const QPair<QDate,QString> &file : files)
    {
        if (file.first >= oldestKept)
        {
            break;
        }
        RLogger::info("[FileAuditLog] Removing expired audit file \"%s\".\n",file.second.toUtf8().constData());
        if (!QFile::remove(file.second))
        {
            RLogger::error("[FileAuditLog] Failed to remove file \"%s\".\n",file.second.toUtf8().constData());
        }
    }
}

void FileAuditLog::replay(const std::function<void(const FileAuditEvent &)> &function) const
{
    const QList<QPair<QDate,QString>> files = this->listFiles();
    for (const QPair<QDate,QString> &file : files)
    {
        const QList<FileAuditEvent> events = FileAuditLog::readFile(file.second);
        for (const FileAuditEvent &event : events)
        {
            function(event);
        }
    }
}

QList<FileAuditEvent> FileAuditLog::query(const Filter &filter, bool &truncated) const
{
    QList<FileAuditEvent> result;
    truncated = false;

    qsizetype limit = qBound(qsizetype(1),filter.limit,FileAuditLog::maxQueryLimit);

    const QList<QPair<QDate,QString>> files = this->listFiles();
    for (auto fileIter = files.crbegin(); fileIter != files.crend(); ++fileIter)
    {
        if (filter.to.isValid() && fileIter->first > filter.to.toUTC().date())
        {
            continue;
        }
        if (filter.from.isValid() && fileIter->first < filter.from.toUTC().date())
        {
            break;
        }

        const QList<FileAuditEvent> events = FileAuditLog::readFile(fileIter->second);
        for (auto eventIter = events.crbegin(); eventIter != events.crend(); ++eventIter)
        {
            if (filter.from.isValid() && eventIter->getDateTime() < filter.from)
            {
                continue;
            }
            if (filter.to.isValid() && eventIter->getDateTime() > filter.to)
            {
                continue;
            }
            if (filter.accept && !filter.accept(*eventIter))
            {
                continue;
            }
            if (result.size() >= limit)
            {
                truncated = true;
                return result;
            }
            result.append(*eventIter);
        }
    }

    return result;
}

QString FileAuditLog::buildFilePath(const QDate &date) const
{
    return QDir(this->directory).absoluteFilePath(FileAuditLog::fileNamePrefix + date.toString(Qt::ISODate) + FileAuditLog::fileNameSuffix);
}

QList<QPair<QDate,QString>> FileAuditLog::listFiles() const
{
    QList<QPair<QDate,QString>> files;

    QDir dir(this->directory);
    const QStringList fileNames = dir.entryList(QStringList() << (FileAuditLog::fileNamePrefix + "*" + FileAuditLog::fileNameSuffix),
                                                QDir::Files,
                                                QDir::Name);
    for (const QString &fileName : fileNames)
    {
        QString dateString = fileName.mid(FileAuditLog::fileNamePrefix.size(),
                                          fileName.size() - FileAuditLog::fileNamePrefix.size() - FileAuditLog::fileNameSuffix.size());
        QDate date = QDate::fromString(dateString,Qt::ISODate);
        if (date.isValid())
        {
            files.append(QPair<QDate,QString>(date,dir.absoluteFilePath(fileName)));
        }
    }

    return files;
}

QList<FileAuditEvent> FileAuditLog::readFile(const QString &filePath)
{
    QList<FileAuditEvent> events;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
    {
        // The file may have been pruned in the meantime.
        return events;
    }

    while (!file.atEnd())
    {
        QByteArray line = file.readLine().trimmed();
        if (line.isEmpty())
        {
            continue;
        }
        // A line being appended concurrently may be incomplete: skip anything that does not parse.
        QJsonParseError parseError;
        QJsonDocument document = QJsonDocument::fromJson(line,&parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject())
        {
            continue;
        }
        FileAuditEvent event = FileAuditEvent::fromJson(document.object());
        if (!event.isNull() && event.getDateTime().isValid())
        {
            events.append(event);
        }
    }

    return events;
}
