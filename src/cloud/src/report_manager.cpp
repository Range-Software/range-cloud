#include <QDir>
#include <QFile>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTimeZone>

#include <algorithm>

#include <rbl_error.h>
#include <rbl_logger.h>

#include <rcl_user_info.h>

#include "report_manager.h"

const qsizetype ReportManager::defaultQueryLimit = 100;
const qsizetype ReportManager::maxQueryLimit = 1000;
const qint64 ReportManager::maxDownloadSize = 64 * 1024 * 1024;

bool ReportManager::Filter::matchesFile(const ReportFile &reportFile) const
{
    return (this->ids.isEmpty() || this->ids.contains(reportFile.id)) &&
           (!this->from.isValid() || reportFile.receivedDateTime >= this->from) &&
           (!this->to.isValid() || reportFile.receivedDateTime <= this->to);
}

ReportManager::ReportManager(const ReportManagerSettings &settings, QObject *parent)
    : QObject{parent}
    , settings{settings}
    , nReportsSubmitted{0}
{
    R_LOG_TRACE_IN;
    this->statistics.setName(this->settings.getName());
    R_LOG_TRACE_OUT;
}

QUuid ReportManager::submitReport(const QString &user, const QString &address, const RReportRecord &reportRecord)
{
    R_LOG_TRACE_IN;
    if (this->settings.getMaxReportLength() >= 0 && reportRecord.getReport().size() > this->settings.getMaxReportLength())
    {
        R_LOG_TRACE_OUT;
        throw RError(RError::Type::InvalidInput, R_ERROR_REF,
                     "Report length '%u' is bigger then maximum allowed '%u'.",
                     reportRecord.getReport().size(),
                     this->settings.getMaxReportLength());
    }
    if (this->settings.getMaxCommentLength() >= 0 && reportRecord.getComment().size() > this->settings.getMaxCommentLength())
    {
        R_LOG_TRACE_OUT;
        throw RError(RError::Type::InvalidInput, R_ERROR_REF,
                     "Comment length '%u' is bigger then maximum allowed '%u'.",
                     reportRecord.getComment().size(),
                     this->settings.getMaxCommentLength());
    }

    RReportInfo reportInfo;
    reportInfo.setId(QUuid::createUuid());
    reportInfo.setUser(user);
    reportInfo.setAddress(address);
    reportInfo.setReceivedDateTime(QDateTime::currentDateTimeUtc());
    reportInfo.setRecord(reportRecord);

    QDir reportDir(this->settings.getReportDirectory());
    QString reportFile = reportDir.absoluteFilePath(QString("%1Z-%2.json").arg(reportInfo.getReceivedDateTime().toString("yyyyMMdd-hhmmsszzz"),
                                                                              reportInfo.getId().toString(QUuid::WithoutBraces)));

    RLogger::info("[%s] Writing report file \"%s\".\n",
                  this->settings.getName().toUtf8().constData(),reportFile.toUtf8().constData());

    // The file appears under its name only after it was completely written.
    QSaveFile outFile(reportFile);

    if (!outFile.open(QIODevice::WriteOnly))
    {
        R_LOG_TRACE_OUT;
        throw RError(RError::Type::OpenFile,R_ERROR_REF,
                     "Failed to open report file \"%s\" for writing. %s.",
                     outFile.fileName().toUtf8().constData(),
                     outFile.errorString().toUtf8().constData());
    }

    const QByteArray data = QJsonDocument(reportInfo.toJson()).toJson();

    if (outFile.write(data) != data.size() || !outFile.commit())
    {
        R_LOG_TRACE_OUT;
        throw RError(RError::Type::WriteFile,R_ERROR_REF,
                     "Failed to write report file \"%s\". %s.",
                     outFile.fileName().toUtf8().constData(),
                     outFile.errorString().toUtf8().constData());
    }

    RLogger::info("[%s] Successfuly wrote \"%lld\" bytes to \"%s\".\n",
                  this->settings.getName().toUtf8().constData(),
                  static_cast<long long>(data.size()),
                  outFile.fileName().toUtf8().constData());

    this->nReportsSubmitted++;

    R_LOG_TRACE_RETURN(reportInfo.getId());
}

QJsonObject ReportManager::listReports(const QByteArray &filterData) const
{
    return this->queryReports(ReportManager::parseFilter(filterData),false);
}

QJsonObject ReportManager::downloadReports(const QUuid &id, const QByteArray &filterData) const
{
    if (id.isNull())
    {
        if (filterData.trimmed().isEmpty())
        {
            throw RError(RError::Type::InvalidInput,R_ERROR_REF,"Valid report ID or filter must be provided.");
        }
        return this->queryReports(ReportManager::parseFilter(filterData),true);
    }

    const QList<ReportFile> reportFiles = this->findReportFiles();
    for (const ReportFile &reportFile : reportFiles)
    {
        if (reportFile.id == id)
        {
            QJsonObject json;
            json["reports"] = QJsonArray{ReportManager::readReportFile(reportFile).toJson()};
            json["truncated"] = false;
            return json;
        }
    }
    throw RError(RError::Type::NotFound,R_ERROR_REF,"Report id = \"%s\" was not found.",id.toString(QUuid::WithoutBraces).toUtf8().constData());
}

QJsonObject ReportManager::removeReports(const QString &executor, const QUuid &id, const QByteArray &filterData) const
{
    const bool hasFilter = !filterData.trimmed().isEmpty();
    if (id.isNull() != hasFilter)
    {
        throw RError(RError::Type::InvalidInput,R_ERROR_REF,"Either valid report ID or filter must be provided.");
    }

    Filter filter;
    if (hasFilter)
    {
        filter = ReportManager::parseFilter(filterData);
        if (filter.ids.isEmpty() && filter.user.isEmpty() && !filter.from.isValid() && !filter.to.isValid())
        {
            throw RError(RError::Type::InvalidInput,R_ERROR_REF,
                         "Report filter must contain at least one of \"from\", \"to\", \"user\" or \"ids\" to remove reports.");
        }
    }
    else
    {
        filter.ids.insert(id);
        filter.limit = 1;
    }

    QJsonArray removedArray;
    QJsonArray unreadableArray;
    QJsonArray failedArray;
    QSet<QUuid> missingIds(filter.ids);
    QString failureMessage;
    qsizetype nMatched = 0;
    bool truncated = false;

    const QList<ReportFile> reportFiles = this->findReportFiles();
    for (const ReportFile &reportFile : reportFiles)
    {
        missingIds.remove(reportFile.id);
        if (truncated || !filter.matchesFile(reportFile))
        {
            continue;
        }

        const QString reportId = reportFile.id.toString(QUuid::WithoutBraces);

        // The file is read only if its content decides, so damaged reports can be removed too.
        if (!filter.user.isEmpty())
        {
            try
            {
                if (ReportManager::readReportFile(reportFile).getUser() != filter.user)
                {
                    continue;
                }
            }
            catch (const RError &error)
            {
                RLogger::warning("[%s] %s\n",
                                 this->settings.getName().toUtf8().constData(),
                                 error.getMessage().toUtf8().constData());
                unreadableArray.append(reportId);
                continue;
            }
        }

        if (nMatched >= filter.limit)
        {
            truncated = true;
            continue;
        }
        nMatched++;

        QFile file(reportFile.path);
        if (file.remove())
        {
            RLogger::info("[%s] User \"%s\" removed report file \"%s\".\n",
                          this->settings.getName().toUtf8().constData(),
                          executor.toUtf8().constData(),
                          reportFile.path.toUtf8().constData());
            removedArray.append(reportId);
        }
        else
        {
            failureMessage = QString("Failed to remove report id = \"%1\". %2.").arg(reportId,file.errorString());
            RLogger::error("[%s] %s\n",
                           this->settings.getName().toUtf8().constData(),
                           failureMessage.toUtf8().constData());
            failedArray.append(reportId);
        }
    }

    if (!id.isNull() && !missingIds.isEmpty())
    {
        throw RError(RError::Type::NotFound,R_ERROR_REF,"Report id = \"%s\" was not found.",id.toString(QUuid::WithoutBraces).toUtf8().constData());
    }
    if (removedArray.isEmpty() && !failedArray.isEmpty())
    {
        throw RError(RError::Type::WriteFile,R_ERROR_REF,"%s",failureMessage.toUtf8().constData());
    }

    QJsonObject json;
    json["removed"] = removedArray;
    json["truncated"] = truncated;
    if (!missingIds.isEmpty())
    {
        QJsonArray missingArray;
        for (const QUuid &missingId : std::as_const(missingIds))
        {
            missingArray.append(missingId.toString(QUuid::WithoutBraces));
        }
        json["missing"] = missingArray;
    }
    if (!unreadableArray.isEmpty())
    {
        json["unreadable"] = unreadableArray;
    }
    if (!failedArray.isEmpty())
    {
        json["failed"] = failedArray;
    }
    return json;
}

QJsonObject ReportManager::getStatisticsJson() const
{
    R_LOG_TRACE_IN;
    RLogger::debug("[%s] Producting statistics\n",this->settings.getName().toUtf8().constData());
    ServiceStatistics snapshotStatistics(this->statistics);
    snapshotStatistics.recordCounter("reports",this->nReportsSubmitted);
    R_LOG_TRACE_RETURN(snapshotStatistics.toJson());
}

QJsonObject ReportManager::queryReports(const Filter &filter, bool includeContent) const
{
    QJsonArray reportsArray;
    QJsonArray unreadableArray;
    QSet<QUuid> missingIds(filter.ids);
    bool truncated = false;
    qint64 totalSize = 0;

    const QList<ReportFile> reportFiles = this->findReportFiles();
    for (const ReportFile &reportFile : reportFiles)
    {
        missingIds.remove(reportFile.id);
        if (truncated)
        {
            // Only finishing the search for missing IDs.
            if (missingIds.isEmpty())
            {
                break;
            }
            continue;
        }
        if (!filter.matchesFile(reportFile))
        {
            continue;
        }

        RReportInfo reportInfo;
        try
        {
            reportInfo = ReportManager::readReportFile(reportFile);
        }
        catch (const RError &error)
        {
            // One damaged file must not make the other reports inaccessible.
            RLogger::warning("[%s] %s\n",
                             this->settings.getName().toUtf8().constData(),
                             error.getMessage().toUtf8().constData());
            unreadableArray.append(reportFile.id.toString(QUuid::WithoutBraces));
            continue;
        }

        if (!filter.user.isEmpty() && reportInfo.getUser() != filter.user)
        {
            continue;
        }

        const QJsonObject reportJson = includeContent ? reportInfo.toJson() : reportInfo.toSummaryJson();
        if (includeContent)
        {
            totalSize += QJsonDocument(reportJson).toJson(QJsonDocument::Compact).size();
        }
        if (reportsArray.size() >= filter.limit ||
            (totalSize > ReportManager::maxDownloadSize && !reportsArray.isEmpty()))
        {
            truncated = true;
            continue;
        }
        reportsArray.append(reportJson);
    }

    QJsonObject json;
    json["reports"] = reportsArray;
    json["truncated"] = truncated;
    if (!missingIds.isEmpty())
    {
        QJsonArray missingArray;
        for (const QUuid &id : std::as_const(missingIds))
        {
            missingArray.append(id.toString(QUuid::WithoutBraces));
        }
        json["missing"] = missingArray;
    }
    if (!unreadableArray.isEmpty())
    {
        json["unreadable"] = unreadableArray;
    }
    return json;
}

QList<ReportManager::ReportFile> ReportManager::findReportFiles() const
{
    static const QRegularExpression nameExpression("^(?:(\\d{8}-\\d{9})Z|(\\d{8}-\\d{6}))-([0-9a-fA-F-]{36})\\.(?:json|rpt)$");

    const QDir reportDir(this->settings.getReportDirectory());
    const QStringList fileNames = reportDir.entryList(QDir::Files);

    QList<ReportFile> reportFiles;
    for (const QString &fileName : fileNames)
    {
        const QRegularExpressionMatch match = nameExpression.match(fileName);
        if (!match.hasMatch())
        {
            continue;
        }
        ReportFile reportFile;
        reportFile.path = reportDir.absoluteFilePath(fileName);
        reportFile.id = QUuid(match.captured(3));
        if (match.hasCaptured(1))
        {
            reportFile.receivedDateTime = QDateTime::fromString(match.captured(1),"yyyyMMdd-hhmmsszzz");
            reportFile.receivedDateTime.setTimeZone(QTimeZone::UTC);
        }
        else
        {
            reportFile.receivedDateTime = QDateTime::fromString(match.captured(2),"yyyyMMdd-hhmmss").toUTC();
        }
        if (reportFile.id.isNull() || !reportFile.receivedDateTime.isValid())
        {
            continue;
        }
        reportFiles.append(reportFile);
    }

    std::stable_sort(reportFiles.begin(),reportFiles.end(),[](const ReportFile &a, const ReportFile &b)
    {
        return a.receivedDateTime > b.receivedDateTime;
    });

    return reportFiles;
}

ReportManager::Filter ReportManager::parseFilter(const QByteArray &filterData)
{
    Filter filter;

    QJsonObject json;
    if (!filterData.trimmed().isEmpty())
    {
        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(filterData,&parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject())
        {
            throw RError(RError::Type::InvalidInput,R_ERROR_REF,"Report filter must be a Json object.");
        }
        json = document.object();
    }

    auto parseDateTime = [](const QString &key, const QJsonValue &value)
    {
        const QDateTime dateTime = QDateTime::fromString(value.toString(),Qt::ISODateWithMs);
        if (!dateTime.isValid())
        {
            throw RError(RError::Type::InvalidInput,R_ERROR_REF,
                         "Invalid \"%s\" date-time \"%s\" (expected ISO 8601).",
                         key.toUtf8().constData(),
                         value.toString().toUtf8().constData());
        }
        return dateTime;
    };

    bool hasLimit = false;

    for (auto iter = json.constBegin(); iter != json.constEnd(); ++iter)
    {
        const QString key = iter.key();
        const QJsonValue value = iter.value();

        if (key == "from")
        {
            filter.from = parseDateTime(key,value);
        }
        else if (key == "to")
        {
            filter.to = parseDateTime(key,value);
        }
        else if (key == "user")
        {
            filter.user = value.toString();
            if (filter.user.isEmpty())
            {
                throw RError(RError::Type::InvalidInput,R_ERROR_REF,"Report filter \"user\" must be a user name.");
            }
        }
        else if (key == "ids")
        {
            const QJsonArray idsArray = value.toArray();
            for (const QJsonValue &idValue : idsArray)
            {
                const QUuid id(idValue.toString());
                if (id.isNull())
                {
                    throw RError(RError::Type::InvalidInput,R_ERROR_REF,"Invalid report ID \"%s\".",idValue.toString().toUtf8().constData());
                }
                filter.ids.insert(id);
            }
            // An empty list must not be understood as "all reports".
            if (filter.ids.isEmpty())
            {
                throw RError(RError::Type::InvalidInput,R_ERROR_REF,"Report filter \"ids\" must be a non-empty array of report IDs.");
            }
        }
        else if (key == "limit")
        {
            filter.limit = value.toInteger();
            if (filter.limit <= 0)
            {
                throw RError(RError::Type::InvalidInput,R_ERROR_REF,"Report filter \"limit\" must be a positive integer.");
            }
            hasLimit = true;
        }
        else
        {
            // A misspelled filter would silently return more reports than requested.
            throw RError(RError::Type::InvalidInput,R_ERROR_REF,"Unknown report filter \"%s\".",key.toUtf8().constData());
        }
    }

    if (!hasLimit)
    {
        filter.limit = filter.ids.isEmpty() ? ReportManager::defaultQueryLimit : ReportManager::maxQueryLimit;
    }
    filter.limit = std::min(filter.limit,ReportManager::maxQueryLimit);

    return filter;
}

RReportInfo ReportManager::readReportFile(const ReportFile &reportFile)
{
    QFile inFile(reportFile.path);
    if (!inFile.open(QIODevice::ReadOnly))
    {
        throw RError(RError::Type::OpenFile,R_ERROR_REF,
                     "Failed to open report file \"%s\" for reading. %s.",
                     reportFile.path.toUtf8().constData(),
                     inFile.errorString().toUtf8().constData());
    }
    const QByteArray data = inFile.readAll();

    RReportInfo reportInfo;
    if (reportFile.path.endsWith(".rpt"))
    {
        try
        {
            reportInfo = ReportManager::parseTextReport(data);
        }
        catch (const RError &)
        {
            throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"Report file \"%s\" is not valid.",reportFile.path.toUtf8().constData());
        }
    }
    else
    {
        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(data,&parseError);
        if (parseError.error != QJsonParseError::NoError || !document.object()["record"].isObject())
        {
            throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"Report file \"%s\" is not valid.",reportFile.path.toUtf8().constData());
        }
        reportInfo = RReportInfo::fromJson(document.object());
    }

    // Reports are searched by file name, so it decides also what is returned.
    reportInfo.setId(reportFile.id);
    reportInfo.setReceivedDateTime(reportFile.receivedDateTime);
    return reportInfo;
}

RReportInfo ReportManager::parseTextReport(const QByteArray &data)
{
    const QByteArray thinLine(80,'-');
    const QByteArray thickLine(80,'=');
    const QByteArray reportBegin = thickLine + "\n\nREPORT BEGIN\n" + thinLine + "\n";
    const QByteArray commentBegin = "\n" + thinLine + "\nREPORT END\n\n" + thickLine + "\n\nCOMMENT BEGIN\n" + thinLine + "\n";
    const QByteArray commentEnd = "\n" + thinLine + "\nCOMMENT END\n";

    const qsizetype reportBeginPosition = data.indexOf(reportBegin);
    const qsizetype reportPosition = reportBeginPosition + reportBegin.size();
    // The report itself may contain the separator, so the last one is used.
    const qsizetype commentBeginPosition = data.lastIndexOf(commentBegin);
    const qsizetype commentPosition = commentBeginPosition + commentBegin.size();

    if (reportBeginPosition < 0 || commentBeginPosition < reportPosition || !data.endsWith(commentEnd) || data.size() - commentEnd.size() < commentPosition)
    {
        throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"Text report is not valid.");
    }

    RReportRecord record;
    record.setReport(QString::fromUtf8(data.mid(reportPosition,commentBeginPosition - reportPosition)));
    record.setComment(QString::fromUtf8(data.mid(commentPosition,data.size() - commentEnd.size() - commentPosition)));

    RReportInfo reportInfo;

    const QList<QByteArray> headerLines = data.left(reportBeginPosition).split('\n');
    for (const QByteArray &line : headerLines)
    {
        if (line.startsWith("FROM: "))
        {
            // Format is "<user>@<address>:<port>"; user name may contain '@' and is empty for guests.
            const QString from = QString::fromUtf8(line.mid(6));
            const qsizetype separator = from.lastIndexOf('@');
            const QString user = from.left(std::max<qsizetype>(separator,0));
            reportInfo.setUser(user.isEmpty() ? RUserInfo::guestUser : user);
            reportInfo.setAddress(from.mid(separator + 1));
        }
        else if (line.startsWith("CREATED: "))
        {
            record.setCreationDateTime(QDateTime::fromString(QString::fromUtf8(line.mid(9))).toSecsSinceEpoch());
        }
    }

    reportInfo.setRecord(record);
    return reportInfo;
}
