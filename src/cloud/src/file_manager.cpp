#include <QDir>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSet>

#include <rbl_error.h>
#include <rbl_file_tools.h>
#include <rbl_logger.h>
#include <rcl_cloud_action.h>

#include "file_manager.h"

FileManager::FileManager(const FileManagerSettings &fileManagerSettings,
                         const UserManager *userManager)
    : settings{fileManagerSettings}
    , userManager{userManager}
    , stopFlag{false}
    , totalSize{0}
{
    R_LOG_TRACE_IN;
    this->setBlocking(false);
    this->setParallel(true);

    this->readThreadPool.setMaxThreadCount(this->settings.getMaxReadThreads());

    this->initialize();
    R_LOG_TRACE_OUT;
}

int FileManager::perform()
{
    R_LOG_TRACE_IN;
    try
    {
        this->serviceMutex.lock();
        emit this->ready();

        this->syncMutex.lock();
        while (!this->stopFlag)
        {
            if (this->tasks.isEmpty())
            {
                this->taskCondition.wait(&this->syncMutex);
                continue;
            }

            RLogger::trace("[%s] Processing task\n",this->settings.getName().toUtf8().constData());

            FileManagerTask task = this->tasks.dequeue();

            // Process without holding the queue lock so enqueueTask() (main
            // thread) is never blocked behind disk I/O.
            this->syncMutex.unlock();

            if (task.getAction() == FileManagerTask::Action::FileAudit)
            {
                // Audit queries read the audit log, not the store: they hold
                // dataLock only briefly so a long query does not block writes.
                this->readThreadPool.start([this,task]() mutable {
                    this->executeFileAudit(task);
                    emit this->requestCompleted(task.getId(),task.getObjectShared());
                });
            }
            else if (FileManager::isReadOnlyAction(task.getAction()))
            {
                // Reads run concurrently with each other (never with a
                // write) on the read pool, so a large download or a listing
                // does not queue behind other reads.
                this->readThreadPool.start([this,task]() mutable {
                    FileAuditEvent auditEvent;
                    {
                        QReadLocker dataLocker(&this->dataLock);
                        this->executeTask(task,auditEvent);
                    }
                    this->recordAuditEvent(auditEvent);
                    emit this->requestCompleted(task.getId(),task.getObjectShared());
                });
            }
            else
            {
                // Writes run here, one at a time and in submission order.
                FileAuditEvent auditEvent;
                {
                    QWriteLocker dataLocker(&this->dataLock);
                    if (this->executeTask(task,auditEvent))
                    {
                        try
                        {
                            RLogger::debug("[%s] Writing index file \"%s\".\n",
                                           this->settings.getName().toUtf8().constData(),
                                           this->indexFileName.toUtf8().constData());
                            this->fileIndex.writeToFile(this->indexFileName);
                        }
                        catch (const RError &error)
                        {
                            RLogger::error("[%s] Failed to write index file \"%s\". %s\n",
                                           this->settings.getName().toUtf8().constData(),
                                           this->indexFileName.toUtf8().constData(),
                                           error.getMessage().toUtf8().constData());
                        }
                    }
                }
                this->recordAuditEvent(auditEvent);
                emit this->requestCompleted(task.getId(),task.getObjectShared());
            }

            this->syncMutex.lock();
        }
        this->stopFlag = false;
        this->syncMutex.unlock();

        // Read tasks still running use this object.
        this->readThreadPool.waitForDone();

        this->serviceMutex.unlock();
    }
    catch (const std::exception &e)
    {
        RLogger::error("%s\n",e.what());
    }
    catch (const RError &e)
    {
        RLogger::error("%s\n",e.getMessage().toUtf8().constData());
    }

    R_LOG_TRACE_RETURN(0);
}

bool FileManager::isReadOnlyAction(FileManagerTask::Action action)
{
    return (action == FileManagerTask::Action::ListFiles ||
            action == FileManagerTask::Action::FileInfo ||
            action == FileManagerTask::Action::RetrieveFile ||
            action == FileManagerTask::Action::FileAudit);
}

bool FileManager::executeTask(FileManagerTask &task, FileAuditEvent &auditEvent)
{
    bool writeIndex = false;
    RError::Type resultErrorType = RError::None;
    QByteArray result;
    QList<QUuid> replacedFileIds;

    // Capture what is needed for the audit event before the task modifies the
    // index and replaces the object content with the result.
    const QUuid fileId = task.getObject()->getInfo().getId();
    const qint64 payloadSize = task.getObject()->getContent().size();
    const bool existedBefore = !fileId.isNull() && this->fileIndex.objectExists(fileId);
    const RFileInfo infoBefore = existedBefore ? this->fileIndex.getObjectInfo(fileId) : task.getObject()->getInfo();

    if (task.getAction() == FileManagerTask::Action::ListFiles)
    {
        resultErrorType = this->listFiles(task.getExecutor(),result);
        writeIndex = false;
    }
    else if (task.getAction() == FileManagerTask::Action::FileInfo)
    {
        resultErrorType = this->fileInfo(task.getExecutor(),task.getObject()->getInfo().getId(),result);
        writeIndex = false;
    }
    else if (task.getAction() == FileManagerTask::Action::StoreFile)
    {
        resultErrorType = this->storeFile(task.getExecutor(),*task.getObject(),result);
        writeIndex = true;
    }
    else if (task.getAction() == FileManagerTask::Action::ReplaceFile)
    {
        resultErrorType = this->replaceFile(task.getExecutor(),*task.getObject(),result,replacedFileIds);
        writeIndex = true;
    }
    else if (task.getAction() == FileManagerTask::Action::UpdateFile)
    {
        resultErrorType = this->updateFile(task.getExecutor(),*task.getObject(),result);
        writeIndex = true;
    }
    else if (task.getAction() == FileManagerTask::Action::UpdateFileAccessOwner)
    {
        resultErrorType = this->updateFileAccessOwner(task.getExecutor(),*task.getObject(),result);
        writeIndex = true;
    }
    else if (task.getAction() == FileManagerTask::Action::UpdateFileAccessMode)
    {
        resultErrorType = this->updateFileAccessMode(task.getExecutor(),*task.getObject(),result);
        writeIndex = true;
    }
    else if (task.getAction() == FileManagerTask::Action::UpdateFileVersion)
    {
        resultErrorType = this->updateFileVersion(task.getExecutor(),*task.getObject(),result);
        writeIndex = true;
    }
    else if (task.getAction() == FileManagerTask::Action::UpdateFileTags)
    {
        resultErrorType = this->updateFileTags(task.getExecutor(),*task.getObject(),result);
        writeIndex = true;
    }
    else if (task.getAction() == FileManagerTask::Action::RetrieveFile)
    {
        resultErrorType = this->retrieveFile(task.getExecutor(),*task.getObject(),result);
        writeIndex = false;
    }
    else if (task.getAction() == FileManagerTask::Action::RemoveFile)
    {
        resultErrorType = this->removeFile(task.getExecutor(),task.getObject()->getInfo().getId(),result);
        writeIndex = true;
    }
    else
    {
        RLogger::error("[%s] Unknown task \"%d\"\n",
                       this->settings.getName().toUtf8().constData(),
                       task.getAction());
        resultErrorType = RError::Unknown;
    }

    task.getObject()->getContent().clear();
    task.getObject()->getContent().push_back(result);
    task.getObject()->setErrorType(resultErrorType);

    bool isRead = (task.getAction() == FileManagerTask::Action::ListFiles ||
                   task.getAction() == FileManagerTask::Action::FileInfo);
    if (!isRead || this->settings.getAuditIncludeReads())
    {
        const RFileInfo fileInfo = (!fileId.isNull() && this->fileIndex.objectExists(fileId)) ? this->fileIndex.getObjectInfo(fileId) : infoBefore;

        auditEvent.setDateTime(QDateTime::currentDateTimeUtc());
        auditEvent.setAction(FileManager::findAuditActionKey(task.getAction()));
        auditEvent.setUser(task.getExecutor().getName());
        if (this->settings.getAuditRecordRemoteAddress())
        {
            auditEvent.setFrom(task.getFrom());
        }
        auditEvent.setErrorType(resultErrorType);
        if (!fileId.isNull())
        {
            auditEvent.setFileId(fileId);
            auditEvent.setFileName(fileInfo.getPath());
            auditEvent.setFileOwner(fileInfo.getAccessRights().getOwner().getUser());
            if (existedBefore || resultErrorType == RError::None)
            {
                auditEvent.setFileVersion(fileInfo.getVersion().toString());
            }
        }
        if (task.getAction() == FileManagerTask::Action::StoreFile ||
            task.getAction() == FileManagerTask::Action::ReplaceFile ||
            task.getAction() == FileManagerTask::Action::UpdateFile)
        {
            // Bytes received from the client.
            auditEvent.setSize(payloadSize);
        }
        else if (task.getAction() == FileManagerTask::Action::ListFiles)
        {
            auditEvent.setSize(0);
        }
        else
        {
            auditEvent.setSize(fileInfo.getSize());
        }
        auditEvent.setReplacedFileIds(replacedFileIds);
    }

    return writeIndex;
}

void FileManager::recordAuditEvent(const FileAuditEvent &auditEvent)
{
    if (auditEvent.isNull())
    {
        return;
    }
    {
        QMutexLocker statisticsLocker(&this->statisticsMutex);
        this->accessStatistics.record(auditEvent);
    }
    if (this->auditLog)
    {
        this->auditLog->append(auditEvent);
    }
}

QString FileManager::findAuditActionKey(FileManagerTask::Action action)
{
    switch (action)
    {
        case FileManagerTask::ListFiles:             return RCloudAction::Action::ListFiles::key;
        case FileManagerTask::FileInfo:              return RCloudAction::Action::FileInfo::key;
        case FileManagerTask::StoreFile:             return RCloudAction::Action::FileUpload::key;
        case FileManagerTask::ReplaceFile:           return RCloudAction::Action::FileReplace::key;
        case FileManagerTask::UpdateFile:            return RCloudAction::Action::FileUpdate::key;
        case FileManagerTask::UpdateFileAccessOwner: return RCloudAction::Action::FileUpdateAccessOwner::key;
        case FileManagerTask::UpdateFileAccessMode:  return RCloudAction::Action::FileUpdateAccessMode::key;
        case FileManagerTask::UpdateFileVersion:     return RCloudAction::Action::FileUpdateVersion::key;
        case FileManagerTask::UpdateFileTags:        return RCloudAction::Action::FileUpdateTags::key;
        case FileManagerTask::RetrieveFile:          return RCloudAction::Action::FileDownload::key;
        case FileManagerTask::RemoveFile:            return RCloudAction::Action::FileRemove::key;
        case FileManagerTask::FileAudit:             return RCloudAction::Action::FileAudit::key;
        default:                                     return FileManagerTask::actionToString(action);
    }
}

bool FileManager::isAuditAdministrator(const RUserInfo &executor)
{
    return (executor.isUser(RUserInfo::rootUser) || executor.hasGroup(RUserInfo::rootGroup));
}

void FileManager::executeFileAudit(FileManagerTask &task)
{
    R_LOG_TRACE_IN;
    const RUserInfo &executor = task.getExecutor();
    const QString executorName = executor.getName();
    const bool isAdministrator = FileManager::isAuditAdministrator(executor);

    RLogger::debug("[%s] fileAudit: executor=\"%s\".\n",
                   this->settings.getName().toUtf8().constData(),
                   executorName.toUtf8().constData());

    QByteArray output;
    RError::Type errorType = RError::None;

    try
    {
        if (!this->auditLog)
        {
            throw RError(RError::InvalidInput,R_ERROR_REF,"File audit is disabled on this server.");
        }

        QJsonParseError parseError;
        QJsonObject filterJson;
        if (!task.getObject()->getContent().isEmpty())
        {
            QJsonDocument filterDocument = QJsonDocument::fromJson(task.getObject()->getContent(),&parseError);
            if (parseError.error != QJsonParseError::NoError || !filterDocument.isObject())
            {
                throw RError(RError::InvalidInput,R_ERROR_REF,"File audit filter must be a Json object.");
            }
            filterJson = filterDocument.object();
        }

        const QUuid fileId = task.getObject()->getInfo().getId();
        const QString userFilter = task.getObject()->getInfo().getPath();
        const QString actionFilter = filterJson.value("action").toString();

        FileAuditLog::Filter filter;
        if (filterJson.contains("from"))
        {
            filter.from = QDateTime::fromString(filterJson.value("from").toString(),Qt::ISODateWithMs);
            if (!filter.from.isValid())
            {
                throw RError(RError::InvalidInput,R_ERROR_REF,"Invalid \"from\" date-time \"%s\" (expected ISO 8601).",filterJson.value("from").toString().toUtf8().constData());
            }
        }
        if (filterJson.contains("to"))
        {
            filter.to = QDateTime::fromString(filterJson.value("to").toString(),Qt::ISODateWithMs);
            if (!filter.to.isValid())
            {
                throw RError(RError::InvalidInput,R_ERROR_REF,"Invalid \"to\" date-time \"%s\" (expected ISO 8601).",filterJson.value("to").toString().toUtf8().constData());
            }
        }
        if (filterJson.contains("limit"))
        {
            filter.limit = filterJson.value("limit").toInteger(filter.limit);
        }

        // Files currently owned by the executor: their whole history is visible
        // to the owner, also events recorded before an ownership change.
        QSet<QUuid> ownedFileIds;
        if (!isAdministrator)
        {
            QReadLocker dataLocker(&this->dataLock);
            const QList<RFileInfo> ownedFiles = this->fileIndex.listUserObjects(
                [&](const RFileInfo &fileInfo)
                {
                    return executor.isUser(fileInfo.getAccessRights().getOwner().getUser());
                }
            );
            for (const RFileInfo &fileInfo : ownedFiles)
            {
                ownedFileIds.insert(fileInfo.getId());
            }
        }

        filter.accept = [&](const FileAuditEvent &event)
        {
            if (!fileId.isNull() && event.getFileId() != fileId)
            {
                return false;
            }
            if (!userFilter.isEmpty() && event.getUser() != userFilter)
            {
                return false;
            }
            if (!actionFilter.isEmpty() && event.getAction() != actionFilter)
            {
                return false;
            }
            if (isAdministrator)
            {
                return true;
            }
            return (event.getUser() == executorName ||
                    event.getFileOwner() == executorName ||
                    ownedFileIds.contains(event.getFileId()));
        };

        bool truncated = false;
        const QList<FileAuditEvent> events = this->auditLog->query(filter,truncated);

        QJsonArray jEvents;
        for (const FileAuditEvent &event : events)
        {
            QJsonObject jEvent = event.toJson();
            // Requestor addresses of other users are visible only to administrators.
            if (!isAdministrator && event.getUser() != executorName)
            {
                jEvent.remove("from");
            }
            jEvents.append(jEvent);
        }

        QJsonObject jOutput;
        jOutput["events"] = jEvents;
        jOutput["truncated"] = truncated;

        if (!fileId.isNull() && (isAdministrator || ownedFileIds.contains(fileId)))
        {
            FileAccessStatistics::FileCounters fileCounters;
            bool found = false;
            {
                QMutexLocker statisticsLocker(&this->statisticsMutex);
                found = this->accessStatistics.findFile(fileId,fileCounters);
            }
            if (found)
            {
                jOutput["summary"] = fileCounters.toJson(fileId);
            }
        }

        output = QJsonDocument(jOutput).toJson();
    }
    catch (const RError &error)
    {
        RLogger::error("[%s] %s\n",
                       this->settings.getName().toUtf8().constData(),
                       error.getMessage().toUtf8().constData());
        output = error.getMessage().toUtf8();
        errorType = error.getType();
    }

    task.getObject()->getContent() = output;
    task.getObject()->setErrorType(errorType);
    R_LOG_TRACE_OUT;
}

void FileManager::recordStatisticsValue(const QString &key, double value)
{
    QMutexLocker statisticsLocker(&this->statisticsMutex);
    this->statistics.recordValue(key,value);
}

void FileManager::stop()
{
    R_LOG_TRACE_IN;
    RLogger::info("[%s] Signal service to stop.\n",
                  this->settings.getName().toUtf8().constData());
    this->syncMutex.lock();
    this->stopFlag = true;
    this->taskCondition.wakeAll();
    this->syncMutex.unlock();

    while (!this->serviceMutex.tryLock())
    {
        QThread::msleep(10);
    }
    this->serviceMutex.unlock();

    this->syncMutex.lock();
    this->tasks.clear();
    this->syncMutex.unlock();

    RLogger::info("[%s] Service has been stopped.\n",
                  this->settings.getName().toUtf8().constData());
    R_LOG_TRACE_OUT;
}

QUuid FileManager::requestListFiles(const RUserInfo &executor, FileObject *object, const QString &from)
{
    return this->enqueueTask(FileManagerTask(executor,from,FileManagerTask::ListFiles,object));
}

QUuid FileManager::requestFileInfo(const RUserInfo &executor, FileObject *object, const QString &from)
{
    return this->enqueueTask(FileManagerTask(executor,from,FileManagerTask::FileInfo,object));
}

QUuid FileManager::requestStoreFile(const RUserInfo &executor, FileObject *object, const QString &from)
{
    return this->enqueueTask(FileManagerTask(executor,from,FileManagerTask::StoreFile,object));
}

QUuid FileManager::requestReplaceFile(const RUserInfo &executor, FileObject *object, const QString &from)
{
    return this->enqueueTask(FileManagerTask(executor,from,FileManagerTask::ReplaceFile,object));
}

QUuid FileManager::requestUpdateFile(const RUserInfo &executor, FileObject *object, const QString &from)
{
    return this->enqueueTask(FileManagerTask(executor,from,FileManagerTask::UpdateFile,object));
}

QUuid FileManager::requestUpdateFileAccessOwner(const RUserInfo &executor, FileObject *object, const QString &from)
{
    return this->enqueueTask(FileManagerTask(executor,from,FileManagerTask::UpdateFileAccessOwner,object));
}

QUuid FileManager::requestUpdateFileAccessMode(const RUserInfo &executor, FileObject *object, const QString &from)
{
    return this->enqueueTask(FileManagerTask(executor,from,FileManagerTask::UpdateFileAccessMode,object));
}

QUuid FileManager::requestUpdateFileVersion(const RUserInfo &executor, FileObject *object, const QString &from)
{
    return this->enqueueTask(FileManagerTask(executor,from,FileManagerTask::UpdateFileVersion,object));
}

QUuid FileManager::requestUpdateFileTags(const RUserInfo &executor, FileObject *object, const QString &from)
{
    return this->enqueueTask(FileManagerTask(executor,from,FileManagerTask::UpdateFileTags,object));
}

QUuid FileManager::requestRetrieveFile(const RUserInfo &executor, FileObject *object, const QString &from)
{
    return this->enqueueTask(FileManagerTask(executor,from,FileManagerTask::RetrieveFile,object));
}

QUuid FileManager::requestRemoveFile(const RUserInfo &executor, FileObject *object, const QString &from)
{
    return this->enqueueTask(FileManagerTask(executor,from,FileManagerTask::RemoveFile,object));
}

QUuid FileManager::requestFileAudit(const RUserInfo &executor, FileObject *object, const QString &from)
{
    return this->enqueueTask(FileManagerTask(executor,from,FileManagerTask::FileAudit,object));
}

QJsonObject FileManager::getStatisticsJson() const
{
    RLogger::debug("[%s] Producting statistics\n",this->settings.getName().toUtf8().constData());

    // A write task holds dataLock for the full duration of disk I/O. Do not
    // stall the event loop behind a large upload: wait briefly, then fall back
    // to the last snapshot. Concurrent reads do not block this.
    if (!this->dataLock.tryLockForRead(statisticsLockTimeoutMs))
    {
        RLogger::debug("[%s] File service is busy, returning last statistics snapshot\n",this->settings.getName().toUtf8().constData());
        QJsonObject jObject = this->lastStatisticsJson;
        jObject["stale"] = true;
        {
            // Access counters do not depend on dataLock and are always current.
            QMutexLocker statisticsLocker(&this->statisticsMutex);
            jObject["access"] = this->accessStatistics.toJson(FileManager::statisticsMaxFiles);
        }
        return jObject;
    }

    QJsonObject jObject;
    {
        QMutexLocker statisticsLocker(&this->statisticsMutex);
        jObject = this->statistics.toJson();
        jObject["access"] = this->accessStatistics.toJson(FileManager::statisticsMaxFiles);
    }
    jObject["index"] = this->fileIndex.getStatisticsJson();
    this->dataLock.unlock();

    this->lastStatisticsJson = jObject;
    return jObject;
}

const UserManager *FileManager::getUserManager() const
{
    return this->userManager;
}

void FileManager::initialize()
{
    R_LOG_TRACE_IN;
    RLogger::info("[%s] Store path: \"%s\"\n",
                  this->settings.getName().toUtf8().constData(),
                  this->settings.getFileStore().toUtf8().constData());

    QDir storeDir(this->settings.getFileStore());

    this->storePath = storeDir.absolutePath();
    this->indexFileName = storeDir.absoluteFilePath("index.txt");

    if (!storeDir.exists() && !storeDir.mkpath(this->settings.getFileStore()))
    {
        RLogger::error("[%s] Failed to create path \"%s\".\n",
                       this->settings.getName().toUtf8().constData(),
                       this->settings.getFileStore().toUtf8().constData());
    }

    try
    {
        RLogger::info("[%s] Reading index file \"%s\".\n",
                      this->settings.getName().toUtf8().constData(),
                      this->indexFileName.toUtf8().constData());
        this->fileIndex.readFromFile(this->indexFileName);
        this->totalSize = this->fileIndex.findStoreSize();
    }
    catch (const RError &error)
    {
        RLogger::error("[%s] Failed to read index file \"%s\". %s\n",
                       this->settings.getName().toUtf8().constData(),
                       this->indexFileName.toUtf8().constData(),
                       error.getMessage().toUtf8().constData());
    }

    if (this->settings.getAuditEnabled())
    {
        RLogger::info("[%s] Audit log directory: \"%s\" (retention: %d days).\n",
                      this->settings.getName().toUtf8().constData(),
                      this->settings.getAuditDirectory().toUtf8().constData(),
                      this->settings.getAuditRetentionDays());
        this->auditLog.reset(new FileAuditLog(this->settings.getAuditDirectory(),this->settings.getAuditRetentionDays()));
        this->auditLog->prune();

        // Rebuild access counters from retained events.
        qsizetype nEvents = 0;
        this->auditLog->replay([this,&nEvents](const FileAuditEvent &event)
        {
            this->accessStatistics.record(event);
            nEvents++;
        });
        this->accessStatistics.retainFiles([this](const QUuid &id)
        {
            return this->fileIndex.objectExists(id);
        });
        RLogger::info("[%s] Access statistics rebuilt from %lld audit events.\n",
                      this->settings.getName().toUtf8().constData(),
                      qlonglong(nEvents));
    }
    else
    {
        RLogger::info("[%s] Audit log is disabled.\n",this->settings.getName().toUtf8().constData());
    }
    R_LOG_TRACE_OUT;
}

QUuid FileManager::enqueueTask(const FileManagerTask &task)
{
    R_LOG_TRACE_IN;
    RLogger::debug("[%s] request-id=\"%s\", action=\"%s\", executor=\"%s\", object-id=\"%s\"\n",
                   this->settings.getName().toUtf8().constData(),
                   task.getId().toString(QUuid::WithoutBraces).toUtf8().constData(),
                   FileManagerTask::actionToString(task.getAction()).toUtf8().constData(),
                   task.getExecutor().getName().toUtf8().constData(),
                   task.getObject()->getInfo().getId().toString(QUuid::WithoutBraces).toUtf8().constData());
    this->syncMutex.lock();
    this->tasks.enqueue(task);
    this->taskCondition.wakeAll();
    this->syncMutex.unlock();
    R_LOG_TRACE_RETURN(task.getId());
}

QString FileManager::findFilePath(const RFileInfo &fileInfo) const
{
    QDir storeDir(this->storePath);
    return storeDir.absoluteFilePath(fileInfo.getId().toString(QUuid::WithoutBraces));
}

QByteArray FileManager::findContentMd5Checksum(const QByteArray &content)
{
    // Must produce the same format as RFileInfo::findMd5Checksum().
    return QCryptographicHash::hash(content,QCryptographicHash::Md5).toBase64(QByteArray::Base64Encoding | QByteArray::OmitTrailingEquals);
}

RError::Type FileManager::listFiles(const RUserInfo &executor, QByteArray &output) const
{
    R_LOG_TRACE_IN;

    RLogger::debug("[%s] listFiles: executor=\"%s\".\n",
                   this->settings.getName().toUtf8().constData(),
                   executor.getName().toUtf8().constData());

    QList<RFileInfo> files = this->fileIndex.listUserObjects(
        [=](const RFileInfo &fileInfo)
        {
            return UserManager::authorizeUserAccess(executor,fileInfo.getAccessRights(),RAccessMode::Read);
        }
    );

    QJsonObject filesJson;

    QJsonArray filesArray;
    for (const RFileInfo &fileInfo : std::as_const(files))
    {
        filesArray.append(fileInfo.toJson());
    }
    filesJson["files"] = filesArray;
    output = QJsonDocument(filesJson).toJson();

    R_LOG_TRACE_RETURN(RError::None);
}

RError::Type FileManager::fileInfo(const RUserInfo &executor, const QUuid &id, QByteArray &output) const
{
    R_LOG_TRACE_IN;

    RLogger::debug("[%s] fileInfo: executor=\"%s\".\n",
                   this->settings.getName().toUtf8().constData(),
                   executor.getName().toUtf8().constData());

    if (!this->fileIndex.objectExists(id))
    {
        output = QString("File object \"%1\" does not exist").arg(id.toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    RFileInfo fileInfo(this->fileIndex.getObjectInfo(id));

    if (!UserManager::authorizeUserAccess(executor,fileInfo.getAccessRights(),RAccessMode::Read))
    {
        output = QString("User \"%1\" is not authorized to retrieve file id=\"%2\"").arg(executor.getName(),id.toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::Unauthorized);
    }

    output = QJsonDocument(fileInfo.toJson()).toJson();

    R_LOG_TRACE_RETURN(RError::None);
}

RError::Type FileManager::storeFile(const RUserInfo &executor, const FileObject &object, QByteArray &output)
{
    R_LOG_TRACE_IN;
    RLogger::debug("[%s] storeFile: executor=\"%s\", storePath=\"%s\".\n",
                   this->settings.getName().toUtf8().constData(),
                   executor.getName().toUtf8().constData(),
                   this->storePath.toUtf8().constData());

    if (!UserManager::authorizeUserAccess(executor,object.getInfo().getAccessRights(),RAccessMode::Write))
    {
        output = QString("User \"%1\" is not authorized to store file id=\"%2\"").arg(executor.getName(),object.getInfo().getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::Unauthorized);
    }

    RFileQuota userStoreQuota(this->fileIndex.findStoreSize(executor.getName())+object.getContent().size(),
                              object.getContent().size(),
                              this->fileIndex.findStoreCount(executor.getName())+1);

    if (executor.getFileQuota().quotaExceeded(userStoreQuota))
    {
        output = QString("User file quota exceeded.").toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    if (this->settings.getMaxFileSize() > 0)
    {
        if (object.getContent().size() > this->settings.getMaxFileSize())
        {
            output = QString("Invalid file size \"%1 bytes\" (max: \"%2 bytes\")").arg(object.getContent().size()).arg(this->settings.getMaxFileSize()).toUtf8();
            RLogger::error("[%s] %s.\n",
                           this->settings.getName().toUtf8().constData(),
                           output.constData());
            R_LOG_TRACE_RETURN(RError::InvalidInput);
        }
    }

    if (this->settings.getMaxStoreSize() > 0)
    {
        if (object.getContent().size() + this->totalSize > this->settings.getMaxStoreSize())
        {
            output = QString("Invalid file size \"%1 bytes\". File store is full.").arg(object.getContent().size()).toUtf8();
            RLogger::error("[%s] %s.\n",
                           this->settings.getName().toUtf8().constData(),
                           output.constData());
            R_LOG_TRACE_RETURN(RError::InvalidInput);
        }
    }

    if (!RFileInfo::isPathValid(object.getInfo().getPath()))
    {
        output = QString("Invalid path \"%1\"").arg(object.getInfo().getPath()).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    RFileInfo fileInfo(object.getInfo());

    // Atomic write: a crash mid-write must never leave a truncated file in the store.
    if (!RFileTools::writeBinaryFileAtomic(this->findFilePath(fileInfo),object.getContent()))
    {
        output = QString("Failed to write file id=\"%1\"").arg(fileInfo.getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::WriteFile);
    }

    fileInfo.setSize(object.getContent().size());
    fileInfo.setMd5Checksum(FileManager::findContentMd5Checksum(object.getContent()));

    this->fileIndex.registerObject(fileInfo);

    this->totalSize += fileInfo.getSize();
    this->recordStatisticsValue(FileManagerStatistics::Type::FileSizeStore,double(fileInfo.getSize()));

    output = QJsonDocument(fileInfo.toJson()).toJson();

    R_LOG_TRACE_RETURN(RError::None);
}

RError::Type FileManager::replaceFile(const RUserInfo &executor, const FileObject &object, QByteArray &output, QList<QUuid> &replacedFileIds)
{
    R_LOG_TRACE_IN;
    RLogger::debug("[%s] replaceFile: executor=\"%s\", storePath=\"%s\".\n",
                   this->settings.getName().toUtf8().constData(),
                   executor.getName().toUtf8().constData(),
                   this->storePath.toUtf8().constData());

    // List all files owned by executor.
    QList<RFileInfo> files = this->fileIndex.listUserObjects(
        [=](const RFileInfo &fileInfo)
        {

            return (fileInfo.getPath() == object.getInfo().getPath() && // File paths must be equal.
                    executor.isUser(fileInfo.getAccessRights().getOwner().getUser()) && // File must be owned by the executor.
                    UserManager::authorizeUserAccess(executor,fileInfo.getAccessRights(),RAccessMode::Write)); // File must be writable.
        }
    );

    QJsonObject jsonOutput;
    QJsonArray jsonRemoveFileArray;

    // Store new file object.
    QByteArray uploadFileOutput;
    RError::Type errorType = this->storeFile(executor,object,uploadFileOutput);
    if (errorType != RError::None)
    {
        output = uploadFileOutput;
        R_LOG_TRACE_RETURN(errorType);
    }

    // Remove all replaced files. Do not abort on the first failure so the
    // response always describes the complete outcome.
    for (const RFileInfo &fileInfo : std::as_const(files))
    {
        QByteArray removeFileOutput;
        RError::Type removeErrorType = this->removeFile(executor,fileInfo.getId(),removeFileOutput);
        QJsonObject jsonRemoveFile = QJsonDocument::fromJson(removeFileOutput).object();
        if (removeErrorType != RError::None)
        {
            jsonRemoveFile["error"] = QString(removeFileOutput);
            errorType = removeErrorType;
        }
        else
        {
            replacedFileIds.append(fileInfo.getId());
        }
        jsonRemoveFileArray.append(jsonRemoveFile);
    }

    jsonOutput["upload"] = QJsonDocument::fromJson(uploadFileOutput).object();
    jsonOutput["remove"] = jsonRemoveFileArray;

    output = QJsonDocument(jsonOutput).toJson();

    R_LOG_TRACE_RETURN(errorType);
}

RError::Type FileManager::updateFile(const RUserInfo &executor, const FileObject &object, QByteArray &output)
{
    R_LOG_TRACE_IN;
    RLogger::debug("[%s] updateFile: executor=\"%s\", storePath=\"%s\".\n",
                   this->settings.getName().toUtf8().constData(),
                   executor.getName().toUtf8().constData(),
                   this->storePath.toUtf8().constData());

    if (!this->fileIndex.objectExists(object.getInfo().getId()))
    {
        output = QString("File object \"%1\" does not exist").arg(object.getInfo().getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    RFileInfo fileInfo(this->fileIndex.getObjectInfo(object.getInfo().getId()));

    if (!UserManager::authorizeUserAccess(executor,fileInfo.getAccessRights(),RAccessMode::Write))
    {
        output = QString("User \"%1\" is not authorized to update file id=\"%2\"").arg(executor.getName(),fileInfo.getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::Unauthorized);
    }

    RFileQuota userStoreQuota(this->fileIndex.findStoreSize(executor.getName()) + object.getContent().size() - fileInfo.getSize(),
                              object.getContent().size() - fileInfo.getSize(),
                              this->fileIndex.findStoreCount(executor.getName()));

    if (executor.getFileQuota().quotaExceeded(userStoreQuota))
    {
        output = QString("User file quota exceeded.").toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    if (!RFileInfo::isPathValid(object.getInfo().getPath()))
    {
        output = QString("Invalid path \"%1\"").arg(object.getInfo().getPath()).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    fileInfo.setPath(object.getInfo().getPath());
    fileInfo.setUpdateDateTime(QDateTime::currentSecsSinceEpoch());

    // Atomic write: readers must only ever see the old or the new complete content.
    if (!RFileTools::writeBinaryFileAtomic(this->findFilePath(fileInfo),object.getContent()))
    {
        output = QString("Failed to write file id=\"%1\"").arg(fileInfo.getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::WriteFile);
    }

    qint64 oldSize = fileInfo.getSize();
    fileInfo.setSize(object.getContent().size());
    fileInfo.setMd5Checksum(FileManager::findContentMd5Checksum(object.getContent()));

    this->fileIndex.registerObject(fileInfo);

    this->totalSize += fileInfo.getSize() - oldSize;
    this->recordStatisticsValue(FileManagerStatistics::Type::FileSizeUpdate,double(fileInfo.getSize()));

    output = QJsonDocument(fileInfo.toJson()).toJson();

    R_LOG_TRACE_RETURN(RError::None);
}

RError::Type FileManager::updateFileAccessOwner(const RUserInfo &executor, const FileObject &object, QByteArray &output)
{
    R_LOG_TRACE_IN;
    RLogger::debug("[%s] updateFileAccessOwner: executor=\"%s\", storePath=\"%s\".\n",
                   this->settings.getName().toUtf8().constData(),
                   executor.getName().toUtf8().constData(),
                   this->storePath.toUtf8().constData());

    if (!this->fileIndex.objectExists(object.getInfo().getId()))
    {
        output = QString("File object \"%1\" does not exist").arg(object.getInfo().getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    RFileInfo fileInfo(this->fileIndex.getObjectInfo(object.getInfo().getId()));

    if (!UserManager::authorizeUserAccess(executor,fileInfo.getAccessRights(),RAccessMode::None))
    {
        output = QString("User \"%1\" is not authorized to change access owner of file id=\"%2\"").arg(executor.getName(),object.getInfo().getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::Unauthorized);
    }

    if (!object.getInfo().getAccessRights().getOwner().isValid())
    {
        output = QString("Invalid access owner").toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    RAccessRights accessRights = fileInfo.getAccessRights();
    accessRights.setOwner(object.getInfo().getAccessRights().getOwner());
    fileInfo.setAccessRights(accessRights);

    // Existence of the new owner's user and group is validated by the caller
    // on the main thread: UserManager is not thread-safe and must not be
    // accessed from this worker thread.

    this->fileIndex.registerObject(fileInfo);

    output = QJsonDocument(fileInfo.toJson()).toJson();

    R_LOG_TRACE_RETURN(RError::None);
}

RError::Type FileManager::updateFileAccessMode(const RUserInfo &executor, const FileObject &object, QByteArray &output)
{
    R_LOG_TRACE_IN;
    RLogger::debug("[%s] updateFileAccessMode: executor=\"%s\", storePath=\"%s\".\n",
                   this->settings.getName().toUtf8().constData(),
                   executor.getName().toUtf8().constData(),
                   this->storePath.toUtf8().constData());

    if (!this->fileIndex.objectExists(object.getInfo().getId()))
    {
        output = QString("File object \"%1\" does not exist").arg(object.getInfo().getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    RFileInfo fileInfo(this->fileIndex.getObjectInfo(object.getInfo().getId()));

    if (!UserManager::authorizeUserAccess(executor,fileInfo.getAccessRights(),RAccessMode::None))
    {
        output = QString("User \"%1\" is not authorized to change access mode of file id=\"%2\"").arg(executor.getName(),object.getInfo().getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::Unauthorized);
    }

    if (!object.getInfo().getAccessRights().getMode().isValid())
    {
        output = QString("Invalid access rights").toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    RAccessRights accessRights = fileInfo.getAccessRights();
    accessRights.setMode(object.getInfo().getAccessRights().getMode());
    fileInfo.setAccessRights(accessRights);

    this->fileIndex.registerObject(fileInfo);

    output = QJsonDocument(fileInfo.toJson()).toJson();

    R_LOG_TRACE_RETURN(RError::None);
}

RError::Type FileManager::updateFileVersion(const RUserInfo &executor, const FileObject &object, QByteArray &output)
{
    R_LOG_TRACE_IN;
    RLogger::debug("[%s] updateFileVersion: executor=\"%s\", storePath=\"%s\".\n",
                   this->settings.getName().toUtf8().constData(),
                   executor.getName().toUtf8().constData(),
                   this->storePath.toUtf8().constData());

    if (!this->fileIndex.objectExists(object.getInfo().getId()))
    {
        output = QString("File object \"%1\" does not exist").arg(object.getInfo().getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    RFileInfo fileInfo(this->fileIndex.getObjectInfo(object.getInfo().getId()));

    if (!UserManager::authorizeUserAccess(executor,fileInfo.getAccessRights(),RAccessMode::Write))
    {
        output = QString("User \"%1\" is not authorized to change version of file id=\"%2\"").arg(executor.getName(),object.getInfo().getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::Unauthorized);
    }

    fileInfo.setVersion(object.getInfo().getVersion());

    this->fileIndex.registerObject(fileInfo);

    output = QJsonDocument(fileInfo.toJson()).toJson();

    R_LOG_TRACE_RETURN(RError::None);
}

RError::Type FileManager::updateFileTags(const RUserInfo &executor, const FileObject &object, QByteArray &output)
{
    R_LOG_TRACE_IN;
    RLogger::debug("[%s] updateFileTags: executor=\"%s\", storePath=\"%s\".\n",
                   this->settings.getName().toUtf8().constData(),
                   executor.getName().toUtf8().constData(),
                   this->storePath.toUtf8().constData());

    if (!this->fileIndex.objectExists(object.getInfo().getId()))
    {
        output = QString("File object \"%1\" does not exist").arg(object.getInfo().getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    RFileInfo fileInfo(this->fileIndex.getObjectInfo(object.getInfo().getId()));

    if (!UserManager::authorizeUserAccess(executor,fileInfo.getAccessRights(),RAccessMode::Write))
    {
        output = QString("User \"%1\" is not authorized to change tags of file id=\"%2\"").arg(executor.getName(),object.getInfo().getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::Unauthorized);
    }

    const QStringList &tags = object.getInfo().getTags();

    if (tags.size() > RFileInfo::MaxNumTags)
    {
        output = QString("Invalid number of tags \"%1\" (max=\"%2\")").arg(QString::number(tags.size()),QString::number(RFileInfo::MaxNumTags)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    for (const QString &tag : tags)
    {
        if (!RFileInfo::isTagValid(tag))
        {
            output = QString("Invalid tag \"%1\"").arg(tag).toUtf8();
            RLogger::error("[%s] %s.\n",
                           this->settings.getName().toUtf8().constData(),
                           output.constData());
            R_LOG_TRACE_RETURN(RError::InvalidInput);
        }
    }

    fileInfo.setTags(object.getInfo().getTags());

    this->fileIndex.registerObject(fileInfo);

    output = QJsonDocument(fileInfo.toJson()).toJson();

    R_LOG_TRACE_RETURN(RError::None);
}

RError::Type FileManager::retrieveFile(const RUserInfo &executor, FileObject &object, QByteArray &output)
{
    R_LOG_TRACE_IN;
    RLogger::debug("[%s] retrieveFile: executor=\"%s\", storePath=\"%s\".\n",
                   this->settings.getName().toUtf8().constData(),
                   executor.getName().toUtf8().constData(),
                   this->storePath.toUtf8().constData());

    if (!this->fileIndex.objectExists(object.getInfo().getId()))
    {
        output = QString("File object \"%1\" does not exist").arg(object.getInfo().getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    object.setInfo(this->fileIndex.getObjectInfo(object.getInfo().getId()));

    if (!UserManager::authorizeUserAccess(executor,object.getInfo().getAccessRights(),RAccessMode::Read))
    {
        output = QString("User \"%1\" is not authorized to retrieve file id=\"%2\"").arg(executor.getName(),object.getInfo().getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::Unauthorized);
    }

    if (!RFileTools::readBinaryFile(this->findFilePath(object.getInfo()),output))
    {
        output = QString("Failed to read file id=\"%1\"").arg(object.getInfo().getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::ReadFile);
    }
    this->recordStatisticsValue(FileManagerStatistics::Type::FileSizeRetrieve,double(object.getInfo().getSize()));

    R_LOG_TRACE_RETURN(RError::None);
}

RError::Type FileManager::removeFile(const RUserInfo &executor, const QUuid &id, QByteArray &output)
{
    R_LOG_TRACE_IN;
    RLogger::debug("[%s] removeFile: executor=\"%s\", storePath=\"%s\".\n",
                   this->settings.getName().toUtf8().constData(),
                   executor.getName().toUtf8().constData(),
                   this->storePath.toUtf8().constData());

    if (!this->fileIndex.objectExists(id))
    {
        output = QString("File object \"%1\" does not exist").arg(id.toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::InvalidInput);
    }

    RFileInfo fileInfo(this->fileIndex.getObjectInfo(id));

    if (!UserManager::authorizeUserAccess(executor,fileInfo.getAccessRights(),RAccessMode::Write))
    {
        output = QString("User \"%1\" is not authorized to remove file id=\"%2\"").arg(executor.getName(),fileInfo.getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::Unauthorized);
    }
    // Remove the file from disk first; only unregister it from the index once
    // the disk state is known so the index never references a lost file.
    QString filePath = this->findFilePath(fileInfo);
    if (QFile::exists(filePath) && !QFile::remove(filePath))
    {
        output = QString("Failed to remove file id=\"%1\"").arg(fileInfo.getId().toString(QUuid::WithoutBraces)).toUtf8();
        RLogger::error("[%s] %s.\n",
                       this->settings.getName().toUtf8().constData(),
                       output.constData());
        R_LOG_TRACE_RETURN(RError::WriteFile);
    }
    fileInfo = this->fileIndex.unregisterObject(id);

    this->totalSize -= fileInfo.getSize();
    this->recordStatisticsValue(FileManagerStatistics::Type::FileSizeRemove,double(fileInfo.getSize()));

    output = QJsonDocument(fileInfo.toJson()).toJson();
    R_LOG_TRACE_RETURN(RError::None);
}
