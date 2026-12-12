#ifndef REPORT_MANAGER_H
#define REPORT_MANAGER_H

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QUuid>

#include <rcl_report_info.h>
#include <rcl_report_record.h>

#include "report_manager_settings.h"
#include "service_statistics.h"

//! Stores submitted reports in the report directory, one file per report.
//! Reports are stored as Json ("<UTC time>Z-<id>.json"). Reports stored by
//! older versions as text ("<local time>-<id>.rpt") can still be read.
class ReportManager : public QObject
{

    Q_OBJECT

    public:

        //! Default number of reports returned by a single request.
        static const qsizetype defaultQueryLimit;
        //! Maximum number of reports returned by a single request.
        static const qsizetype maxQueryLimit;
        //! Maximum size of report files returned by a single download request.
        static const qint64 maxDownloadSize;

    protected:

        //! Report file found in the report directory.
        struct ReportFile
        {
            QString path;
            QUuid id;
            QDateTime receivedDateTime;
        };

        //! Report filter.
        struct Filter
        {
            //! Only reports received at or after this time (null = no limit).
            QDateTime from;
            //! Only reports received at or before this time (null = no limit).
            QDateTime to;
            //! Only reports submitted by this user (empty = all).
            QString user;
            //! Only reports with these IDs (empty = all).
            QSet<QUuid> ids;
            //! Maximum number of reports.
            qsizetype limit = 0;

            //! Check ID and time. User is known only after the report file is read.
            bool matchesFile(const ReportFile &reportFile) const;
        };

        ReportManagerSettings settings;
        //! Service statistics.
        ServiceStatistics statistics;

        uint64_t nReportsSubmitted;

    public:

        //! Constructor.
        explicit ReportManager(const ReportManagerSettings &settings, QObject *parent);

        //! Submit new report.
        QUuid submitReport(const QString &user, const QString &address, const RReportRecord &reportRecord);

        //! List reports matching the filter, newest first, without their content (thread-safe).
        QJsonObject listReports(const QByteArray &filterData) const;

        //! Return single report or, if ID is null, all reports matching the filter (thread-safe).
        QJsonObject downloadReports(const QUuid &id, const QByteArray &filterData) const;

        //! Remove single report or, if ID is null, all reports matching the filter (thread-safe).
        //! A filter which would match all reports is refused.
        QJsonObject removeReports(const QString &executor, const QUuid &id, const QByteArray &filterData) const;

        //! Get statistics output in Json form.
        QJsonObject getStatisticsJson() const;

    protected:

        //! Return reports matching the filter, newest first.
        QJsonObject queryReports(const Filter &filter, bool includeContent) const;

        //! Find all report files, newest first.
        QList<ReportFile> findReportFiles() const;

        //! Parse request filter. Throws RError if the filter is not valid.
        static Filter parseFilter(const QByteArray &filterData);

        //! Read report file. Throws RError on failure.
        static RReportInfo readReportFile(const ReportFile &reportFile);

        //! Parse report stored as text by older versions. Throws RError on failure.
        static RReportInfo parseTextReport(const QByteArray &data);

};

#endif // REPORT_MANAGER_H
