#ifndef FILE_AUDIT_LOG_H
#define FILE_AUDIT_LOG_H

#include <functional>

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QMutex>
#include <QString>

#include "file_audit_event.h"

//! Append-only file audit log. One Json object per line, one file per UTC day
//! ("file-audit-YYYY-MM-DD.log"); files older than the retention period are removed.
class FileAuditLog
{

    public:

        //! Event filter used by query().
        struct Filter
        {
            //! Only events at or after this time (null = no limit).
            QDateTime from;
            //! Only events at or before this time (null = no limit).
            QDateTime to;
            //! Maximum number of events returned.
            qsizetype limit = 100;
            //! Additional event predicate (empty = accept all).
            std::function<bool(const FileAuditEvent &)> accept;
        };

    protected:

        static const QString fileNamePrefix;
        static const QString fileNameSuffix;

        //! Directory holding the log files.
        QString directory;
        //! Number of days to keep log files (<= 0 keeps them forever).
        int retentionDays;
        //! Day of the last append (pruning runs once per day).
        QDate lastAppendDate;
        //! Serializes appends and pruning.
        QMutex mutex;

    public:

        //! Maximum number of events a single query may return.
        static const qsizetype maxQueryLimit;

        //! Constructor. Creates the directory if needed.
        explicit FileAuditLog(const QString &directory, int retentionDays);

        //! Append event (thread-safe).
        void append(const FileAuditEvent &event);

        //! Remove log files older than the retention period (thread-safe).
        void prune();

        //! Call function for every retained event, oldest first.
        void replay(const std::function<void(const FileAuditEvent &)> &function) const;

        //! Return events matching the filter, newest first. Sets truncated when more events matched than limit.
        QList<FileAuditEvent> query(const Filter &filter, bool &truncated) const;

    protected:

        //! Build log file path for given day.
        QString buildFilePath(const QDate &date) const;

        //! List log files with their dates, oldest first.
        QList<QPair<QDate,QString>> listFiles() const;

        //! Read events stored in file, in file order.
        static QList<FileAuditEvent> readFile(const QString &filePath);

};

#endif // FILE_AUDIT_LOG_H
