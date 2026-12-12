#include <QSettings>
#include <QDate>
#include <QFileInfo>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTimer>

#include <rbl_error.h>
#include <rbl_file_tools.h>
#include <rbl_job_manager.h>
#include <rbl_logger.h>
#include <rbl_tool_task.h>

#include <rcl_cloud_action.h>
#include <rcl_cloud_tool_action.h>
#include <rcl_report_info.h>

#include "main_task.h"

//! Reports are written by anybody, so control characters (terminal escape
//! sequences) are replaced before they are printed.
static QString toPrintable(const QString &text, bool multiLine)
{
    QString printable(text);
    for (QChar &c : printable)
    {
        if (c.category() == QChar::Other_Control && !(multiLine && (c == '\n' || c == '\t')))
        {
            c = ' ';
        }
    }
    return printable;
}

//! Report header followed by the comment and the report text.
static QString buildReportText(const RReportInfo &reportInfo)
{
    QString text;
    text += "ID:       " + reportInfo.getId().toString(QUuid::WithoutBraces) + "\n";
    text += "User:     " + reportInfo.getUser() + "\n";
    text += "Address:  " + reportInfo.getAddress() + "\n";
    text += "Received: " + reportInfo.getReceivedDateTime().toString(Qt::ISODate) + "\n";
    text += "Created:  " + QDateTime::fromSecsSinceEpoch(reportInfo.getRecord().getCreationDateTime()).toString("yyyy-MM-dd hh:mm:ss") + " (client time)\n";
    text += "Comment:\n" + reportInfo.getRecord().getComment() + "\n\n";
    text += "Report:\n" + reportInfo.getRecord().getReport() + "\n";
    return text;
}

MainTask::MainTask(Application *application)
    : QObject(application)
    , application(application)
    , aiQueryInFlight(false)
    , aiQueryPollCount(0)
{
    R_LOG_TRACE_IN;
    R_LOG_TRACE_OUT;
}

void MainTask::run()
{
    R_LOG_TRACE_IN;
    try
    {
        // Start tool.
        RToolTask *toolTask = new RToolTask(this->application->getToolInput());
        toolTask->setBlocking(false);

        QObject::connect(toolTask, &RToolTask::actionFinished, this, &MainTask::actionFinished);
        QObject::connect(toolTask, &RToolTask::actionFailed, this, &MainTask::actionFailed);
        QObject::connect(toolTask, &RToolTask::finished, this, &MainTask::taskFinished);
        QObject::connect(toolTask, &RToolTask::failed, this, &MainTask::taskFailed);

        RJobManager::getInstance().submit(toolTask);
    }
    catch (const RError &error)
    {
        RLogger::error("Failed to start tool. %s\n",error.getMessage().toUtf8().constData());
        this->application->exit(1);
    }
    R_LOG_TRACE_OUT;
}

void MainTask::actionFinished(const QSharedPointer<RToolAction> &action)
{
    R_LOG_TRACE_IN;
    RHttpMessage responseMessage = action.staticCast<RCloudToolAction>().data()->getResponseMessage();
    if (action.staticCast<RCloudToolAction>().data()->getType() == RCloudToolAction::AIQueryResult)
    {
        // Result polls repeat until the query settles; keep them quiet.
        RLogger::debug("Action has finished.\n");
    }
    else
    {
        RLogger::info("Action has finished.\n");
    }

    const QString &outputFileName = Application::instance()->getOutputFileName();

    switch (action.staticCast<RCloudToolAction>().data()->getType())
    {
        case RCloudToolAction::Test:
        {
            if (!outputFileName.isEmpty())
            {
                if (!RFileTools::writeAsciiFile(outputFileName,responseMessage.getBody().constData()))
                {
                    RLogger::error("Failed to write action output to file \"%s\".\n", outputFileName.toUtf8().constData());
                }
            }
            else
            {
                RLogger::info("Connection test response:\n");
                RLogger::info("%s\n",RCloudToolAction::processTestResponse(responseMessage.getBody()).toUtf8().constData());
            }

            break;
        }
        case RCloudToolAction::IpFilterInfo:
        case RCloudToolAction::IpFilterUpdate:
        {
            if (!outputFileName.isEmpty())
            {
                if (!RFileTools::writeAsciiFile(outputFileName,responseMessage.getBody().constData()))
                {
                    RLogger::error("Failed to write action output to file \"%s\".\n", outputFileName.toUtf8().constData());
                }
            }
            else
            {
                RLogger::info("IP filter rules:\n");
                RLogger::info("%s\n",responseMessage.getBody().constData());
            }
            break;
        }
        case RCloudToolAction::FileAudit:
        {
            if (!outputFileName.isEmpty())
            {
                if (!RFileTools::writeAsciiFile(outputFileName,responseMessage.getBody().constData()))
                {
                    RLogger::error("Failed to write action output to file \"%s\".\n", outputFileName.toUtf8().constData());
                }
            }
            else
            {
                RLogger::info("File audit:\n");
                RLogger::info("%s\n",responseMessage.getBody().constData());
            }
            break;
        }
        case RCloudToolAction::ReportSubmit:
        {
            RLogger::info("%s\n",RCloudToolAction::processReportSubmitResponse(responseMessage.getBody()).toUtf8().constData());
            break;
        }
        case RCloudToolAction::ListReports:
        case RCloudToolAction::ReportDownload:
        {
            this->processReports(responseMessage.getBody(),action.staticCast<RCloudToolAction>().data()->getType() == RCloudToolAction::ListReports);
            break;
        }
        case RCloudToolAction::ReportRemove:
        {
            this->processRemovedReports(responseMessage.getBody());
            break;
        }
        case RCloudToolAction::FileDownload:
        {
            QString path = responseMessage.getProperties()[RCloudAction::Resource::Name::key];
            if (!RFileTools::writeBinaryFile(path,responseMessage.getBody()))
            {
                RLogger::error("Failed to write downloaded file \"%s\".\n", path.toUtf8().constData());
            }
            break;
        }
        case RCloudToolAction::AIQuery:
        case RCloudToolAction::AIQueryResult:
        {
            RCloudAIQueryResponse aiQueryResponse = RCloudToolAction::processAIQueryResult(responseMessage.getBody());
            if (aiQueryResponse.getStatus() == RCloudAIQueryResponse::Pending)
            {
                // The query is answered asynchronously: keep polling the
                // server for the result until it settles.
                if (action.staticCast<RCloudToolAction>().data()->getType() == RCloudToolAction::AIQuery)
                {
                    RLogger::info("AI query submitted, id = \"%s\". Waiting for result.\n",
                                  aiQueryResponse.getId().toString(QUuid::WithoutBraces).toUtf8().constData());
                }
                if (this->aiQueryPollCount >= MainTask::aiQueryMaxPolls)
                {
                    RLogger::error("AI query id = \"%s\" did not complete in time. Giving up.\n",
                                   aiQueryResponse.getId().toString(QUuid::WithoutBraces).toUtf8().constData());
                    this->aiQueryInFlight = false;
                    break;
                }
                this->aiQueryInFlight = true;
                this->aiQueryPollCount++;
                this->scheduleAIQueryResultPoll(aiQueryResponse.getId());
            }
            else
            {
                this->aiQueryInFlight = false;
                const QString &aiResponse = aiQueryResponse.getResponseMessage();
                if (!outputFileName.isEmpty())
                {
                    if (!RFileTools::writeAsciiFile(outputFileName,aiResponse.toUtf8().constData()))
                    {
                        RLogger::error("Failed to write action output to file \"%s\".\n", outputFileName.toUtf8().constData());
                    }
                }
                else
                {
                    RLogger::info("AI query response:\n");
                    RLogger::info("%s\n",aiResponse.toUtf8().constData());
                }
            }
            break;
        }
        default:
        {
            if (!outputFileName.isEmpty())
            {
                if (!RFileTools::writeAsciiFile(outputFileName,responseMessage.getBody().constData()))
                {
                    RLogger::error("Failed to write action output to file \"%s\".\n", outputFileName.toUtf8().constData());
                }
            }
            else
            {
                RLogger::info("Unhandled action response:\n");
                RLogger::info("%s\n",responseMessage.getBody().constData());
            }
        }
    }

    R_LOG_TRACE_OUT;
}

void MainTask::processReports(const QByteArray &data, bool isList) const
{
    const QString &outputFileName = this->application->getOutputFileName();
    const QString &reportDirectory = this->application->getReportDirectory();

    const QJsonObject json = QJsonDocument::fromJson(data).object();
    const QList<RReportInfo> reports = RReportInfo::listFromJson(json);

    if (!outputFileName.isEmpty())
    {
        if (!RFileTools::writeBinaryFile(outputFileName,data))
        {
            RLogger::error("Failed to write action output to file \"%s\".\n", outputFileName.toUtf8().constData());
        }
    }

    if (isList)
    {
        if (outputFileName.isEmpty())
        {
            RLogger::info("%-36s  %-20s  %-20s  %10s  %s\n","ID","RECEIVED","USER","SIZE","COMMENT");
            for (const RReportInfo &reportInfo : reports)
            {
                RLogger::info("%-36s  %-20s  %-20s  %10lld  %s\n",
                              reportInfo.getId().toString(QUuid::WithoutBraces).toUtf8().constData(),
                              reportInfo.getReceivedDateTime().toString(Qt::ISODate).toUtf8().constData(),
                              toPrintable(reportInfo.getUser(),false).toUtf8().constData(),
                              static_cast<long long>(reportInfo.getSize()),
                              toPrintable(reportInfo.getRecord().getComment(),false).toUtf8().constData());
            }
        }
    }
    else if (!reportDirectory.isEmpty())
    {
        for (const RReportInfo &reportInfo : reports)
        {
            const QString path = QDir(reportDirectory).filePath(QString("%1Z-%2.txt").arg(reportInfo.getReceivedDateTime().toUTC().toString("yyyyMMdd-hhmmss"),
                                                                                         reportInfo.getId().toString(QUuid::WithoutBraces)));
            if (!RFileTools::writeBinaryFile(path,buildReportText(reportInfo).toUtf8()))
            {
                RLogger::error("Failed to write report file \"%s\".\n", path.toUtf8().constData());
            }
        }
    }
    else if (outputFileName.isEmpty())
    {
        for (const RReportInfo &reportInfo : reports)
        {
            RLogger::info("%s\n",QString(80,'=').toUtf8().constData());
            RLogger::info("%s\n",toPrintable(buildReportText(reportInfo),true).toUtf8().constData());
        }
    }

    RLogger::info("Number of reports: %lld\n",static_cast<long long>(reports.size()));
    if (json["truncated"].toBool())
    {
        RLogger::warning("More reports matched the filter. Use \"from\", \"to\" or \"limit\" to get the others.\n");
    }
    MainTask::printSkippedReports(json);
}

void MainTask::processRemovedReports(const QByteArray &data) const
{
    const QString &outputFileName = this->application->getOutputFileName();
    const QJsonObject json = QJsonDocument::fromJson(data).object();
    const QJsonArray removedArray = json["removed"].toArray();

    if (!outputFileName.isEmpty())
    {
        if (!RFileTools::writeBinaryFile(outputFileName,data))
        {
            RLogger::error("Failed to write action output to file \"%s\".\n", outputFileName.toUtf8().constData());
        }
    }
    else
    {
        for (const QJsonValue &id : removedArray)
        {
            RLogger::info("Report id = \"%s\" was removed.\n",id.toString().toUtf8().constData());
        }
    }

    RLogger::info("Number of removed reports: %lld\n",static_cast<long long>(removedArray.size()));
    if (json["truncated"].toBool())
    {
        RLogger::warning("More reports match the filter. Repeat the request or increase \"limit\" to remove them.\n");
    }
    MainTask::printSkippedReports(json);
    const QJsonArray failedArray = json["failed"].toArray();
    for (const QJsonValue &id : failedArray)
    {
        RLogger::error("Report id = \"%s\" could not be removed by the server.\n",id.toString().toUtf8().constData());
    }
}

void MainTask::printSkippedReports(const QJsonObject &json)
{
    const QJsonArray missingArray = json["missing"].toArray();
    for (const QJsonValue &id : missingArray)
    {
        RLogger::warning("Report id = \"%s\" was not found.\n",id.toString().toUtf8().constData());
    }
    const QJsonArray unreadableArray = json["unreadable"].toArray();
    for (const QJsonValue &id : unreadableArray)
    {
        RLogger::warning("Report id = \"%s\" could not be read by the server.\n",id.toString().toUtf8().constData());
    }
}

void MainTask::actionFailed(const QSharedPointer<RToolAction> &action)
{
    R_LOG_TRACE_IN;
    RHttpMessage responseMessage = action.staticCast<RCloudToolAction>().data()->getResponseMessage();
    RLogger::info("Action has failed.\n");
    this->aiQueryInFlight = false;
    if (action.staticCast<RCloudToolAction>().data()->getType() != RCloudToolAction::FileDownload)
    {
        RLogger::info("Unhandled action response:\n");
        RLogger::info("%s\n",responseMessage.getBody().constData());
    }
    R_LOG_TRACE_OUT;
}

void MainTask::scheduleAIQueryResultPoll(const QUuid &requestId)
{
    QTimer::singleShot(MainTask::aiQueryPollIntervalMs, this, [this,requestId]() {
        try
        {
            RToolInput toolInput;
            toolInput.addAction(RCloudToolAction::requestAIQueryResult(this->application->getHttpClient(),
                                                                       requestId,
                                                                       this->application->getAuthUser(),
                                                                       this->application->getAuthToken()));

            RToolTask *toolTask = new RToolTask(toolInput);
            toolTask->setBlocking(false);

            QObject::connect(toolTask, &RToolTask::actionFinished, this, &MainTask::actionFinished);
            QObject::connect(toolTask, &RToolTask::actionFailed, this, &MainTask::actionFailed);
            QObject::connect(toolTask, &RToolTask::finished, this, &MainTask::taskFinished);
            QObject::connect(toolTask, &RToolTask::failed, this, &MainTask::taskFailed);

            RJobManager::getInstance().submit(toolTask);
        }
        catch (const RError &error)
        {
            RLogger::error("Failed to poll AI query result. %s\n",error.getMessage().toUtf8().constData());
            this->aiQueryInFlight = false;
            this->application->disconnect();
        }
    });
}

void MainTask::taskFinished()
{
    R_LOG_TRACE_IN;
    if (this->aiQueryInFlight)
    {
        // An AI query result poll is scheduled; keep the application running.
        RLogger::debug("Task has finished.\n");
        R_LOG_TRACE_OUT;
        return;
    }
    RLogger::info("Task has finished.\n");
    this->application->disconnect();
    R_LOG_TRACE_OUT;
}

void MainTask::taskFailed()
{
    R_LOG_TRACE_IN;
    RLogger::info("Task has failed.\n");
    this->application->disconnect();
    R_LOG_TRACE_OUT;
}
