#ifndef FILE_ACCESS_STATISTICS_H
#define FILE_ACCESS_STATISTICS_H

#include <functional>

#include <QDateTime>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QString>
#include <QUuid>

#include "file_audit_event.h"

//! Aggregated per-user and per-file access counters built from audit events.
//! Not thread-safe: the owner serializes access.
class FileAccessStatistics
{

    public:

        struct UserCounters
        {
            qsizetype uploads = 0;
            qsizetype downloads = 0;
            qsizetype updates = 0;
            qsizetype metadataUpdates = 0;
            qsizetype removes = 0;
            qsizetype denied = 0;
            qsizetype failed = 0;
            qint64 bytesIn = 0;
            qint64 bytesOut = 0;
            QDateTime lastActivity;

            QJsonObject toJson() const;
        };

        struct FileCounters
        {
            QString fileName;
            QString fileOwner;
            qsizetype downloads = 0;
            qsizetype updates = 0;
            qsizetype metadataUpdates = 0;
            qsizetype denied = 0;
            QSet<QString> downloaders;
            QString uploadedBy;
            QDateTime uploadedAt;
            QString lastDownloadedBy;
            QDateTime lastDownloadedAt;
            QString lastUpdatedBy;
            QDateTime lastUpdatedAt;

            QJsonObject toJson(const QUuid &id) const;
        };

    protected:

        //! Per-user counters.
        QMap<QString,UserCounters> users;
        //! Per-file counters (only for files currently in the store).
        QMap<QUuid,FileCounters> files;

    public:

        //! Constructor.
        FileAccessStatistics() {}

        //! Apply audit event.
        void record(const FileAuditEvent &event);

        //! Drop counters of files for which the predicate returns false.
        void retainFiles(const std::function<bool(const QUuid &)> &exists);

        //! Find counters for given file. Returns false if there are none.
        bool findFile(const QUuid &id, FileCounters &fileCounters) const;

        //! Json with all users and the most downloaded files.
        QJsonObject toJson(qsizetype maxFiles) const;

};

#endif // FILE_ACCESS_STATISTICS_H
