#ifndef FILE_MANAGER_H
#define FILE_MANAGER_H

#include <QObject>
#include <QMap>
#include <QFile>
#include <QQueue>
#include <QScopedPointer>
#include <QSharedPointer>
#include <QUuid>
#include <QMutex>
#include <QReadWriteLock>
#include <QThreadPool>
#include <QWaitCondition>

#include <rbl_job.h>

#include "file_access_statistics.h"
#include "file_audit_event.h"
#include "file_audit_log.h"
#include "file_index.h"
#include "file_manager_settings.h"
#include "file_manager_statistics.h"
#include "file_manager_task.h"
#include "file_object.h"
#include "user_manager.h"

class FileManager : public RJob
{
    Q_OBJECT

    private:

        //! File manager settings.
        FileManagerSettings settings;
        //! File manager statistics.
        FileManagerStatistics statistics;
        //! Per-user and per-file access counters (protected by statisticsMutex).
        FileAccessStatistics accessStatistics;
        //! Audit log (null when auditing is disabled).
        QScopedPointer<FileAuditLog> auditLog;

        //! User manager service.
        //! Not thread-safe: never dereference from the worker thread (perform()).
        const UserManager *userManager;

        //! Flag signaling to stop service.
        bool stopFlag;
        //! File store path.
        QString storePath;
        //! Index file.
        QString indexFileName;
        //! Index map.
        FileIndex fileIndex;

        QQueue<FileManagerTask> tasks;

        //! Protects the task queue and the stop flag.
        QMutex syncMutex;
        QMutex serviceMutex;
        //! Signaled when a task is enqueued or stop is requested.
        QWaitCondition taskCondition;
        //! Protects fileIndex and totalSize: read tasks share it, write tasks
        //! (and anything modifying the index) hold it exclusively.
        mutable QReadWriteLock dataLock;
        //! Protects statistics and accessStatistics (recorded by concurrent read tasks too).
        mutable QMutex statisticsMutex;
        //! Last statistics snapshot, returned while a write task holds dataLock
        //! for a long operation. Accessed only from the caller's (main) thread.
        mutable QJsonObject lastStatisticsJson;
        //! Threads running read tasks concurrently.
        QThreadPool readThreadPool;

        //! Total file size in store.
        qint64 totalSize;

    public:

        //! How long getStatisticsJson() waits for the worker before returning the last snapshot.
        static const int statisticsLockTimeoutMs = 100;

        //! Number of most downloaded files listed in statistics.
        static const qsizetype statisticsMaxFiles = 10;

        //! Constructor.
        explicit FileManager(const FileManagerSettings &fileManagerSettings, const UserManager *userManager);

        //! Run server.
        virtual int perform() override final;

        //! Request stop service.
        void stop();

        //! Request list files.
        QUuid requestListFiles(const RUserInfo &executor, FileObject *object, const QString &from = QString());

        //! Request file information.
        QUuid requestFileInfo(const RUserInfo &executor, FileObject *object, const QString &from = QString());

        //! Request store file.
        QUuid requestStoreFile(const RUserInfo &executor, FileObject *object, const QString &from = QString());

        //! Request replace file.
        QUuid requestReplaceFile(const RUserInfo &executor, FileObject *object, const QString &from = QString());

        //! Request update file.
        QUuid requestUpdateFile(const RUserInfo &executor, FileObject *object, const QString &from = QString());

        //! Request update file access mode.
        QUuid requestUpdateFileAccessOwner(const RUserInfo &executor, FileObject *object, const QString &from = QString());

        //! Request update file access mode.
        QUuid requestUpdateFileAccessMode(const RUserInfo &executor, FileObject *object, const QString &from = QString());

        //! Request update file version.
        QUuid requestUpdateFileVersion(const RUserInfo &executor, FileObject *object, const QString &from = QString());

        //! Request update file tags.
        QUuid requestUpdateFileTags(const RUserInfo &executor, FileObject *object, const QString &from = QString());

        //! Request retrieve file.
        QUuid requestRetrieveFile(const RUserInfo &executor, FileObject *object, const QString &from = QString());

        //! Request remove file.
        QUuid requestRemoveFile(const RUserInfo &executor, FileObject *object, const QString &from = QString());

        //! Request file audit. Object content holds the Json filter.
        QUuid requestFileAudit(const RUserInfo &executor, FileObject *object, const QString &from = QString());

        //! Get statistics output in Json form.
        QJsonObject getStatisticsJson() const;

        //! Return const pointer to user manager.
        const UserManager *getUserManager() const;

    private:

        //! Initialize the store.
        void initialize();

        //! Whether the action only reads the store (may run concurrently with other reads).
        static bool isReadOnlyAction(FileManagerTask::Action action);

        //! Execute the task and store its result in the task's object. The
        //! caller holds dataLock (shared for read-only actions, exclusive
        //! otherwise). Fills auditEvent (left null if the task is not audited).
        //! Returns true if the index has been modified.
        bool executeTask(FileManagerTask &task, FileAuditEvent &auditEvent);

        //! Record a statistics value (thread-safe).
        void recordStatisticsValue(const QString &key, double value);

        //! Record audit event in access statistics and audit log (thread-safe).
        //! Must be called without holding dataLock.
        void recordAuditEvent(const FileAuditEvent &auditEvent);

        //! Map task action to cloud action key used in audit events.
        static QString findAuditActionKey(FileManagerTask::Action action);

        //! Return true if executor may see all audit events.
        static bool isAuditAdministrator(const RUserInfo &executor);

        //! Execute file audit task. Takes dataLock only briefly.
        void executeFileAudit(FileManagerTask &task);

        //! Enqueue task.
        QUuid enqueueTask(const FileManagerTask &task);

        //! Build absolute path to file in store.
        QString findFilePath(const RFileInfo &fileInfo) const;

        //! Compute MD5 checksum of in-memory content (same format as RFileInfo::findMd5Checksum).
        static QByteArray findContentMd5Checksum(const QByteArray &content);

        //! List files.
        RError::Type listFiles(const RUserInfo &executor, QByteArray &output) const;

        //! Detailed file information.
        RError::Type fileInfo(const RUserInfo &executor, const QUuid &id, QByteArray &output) const;

        //! Store file.
        RError::Type storeFile(const RUserInfo &executor, const FileObject &object, QByteArray &output);

        //! Replace file.
        RError::Type replaceFile(const RUserInfo &executor, const FileObject &object, QByteArray &output, QList<QUuid> &replacedFileIds);

        //! Update file.
        RError::Type updateFile(const RUserInfo &executor, const FileObject &object, QByteArray &output);

        //! Update file ownership.
        RError::Type updateFileAccessOwner(const RUserInfo &executor, const FileObject &object, QByteArray &output);

        //! Update file access mode.
        RError::Type updateFileAccessMode(const RUserInfo &executor, const FileObject &object, QByteArray &output);

        //! Update file version.
        RError::Type updateFileVersion(const RUserInfo &executor, const FileObject &object, QByteArray &output);

        //! Update file tags.
        RError::Type updateFileTags(const RUserInfo &executor, const FileObject &object, QByteArray &output);

        //! Retrieve file.
        RError::Type retrieveFile(const RUserInfo &executor, FileObject &object, QByteArray &output);

        //! Remove file.
        RError::Type removeFile(const RUserInfo &executor, const QUuid &id, QByteArray &output);

    signals:

        //! Service is ready.
        void ready();

        //! Request completed.
        void requestCompleted(const QUuid &requestId, QSharedPointer<const FileObject> object);

};

#endif // FILE_MANAGER_H
