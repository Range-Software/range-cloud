#ifndef FILE_MANAGER_TASK_H
#define FILE_MANAGER_TASK_H

#include <QSharedPointer>
#include <QString>

#include <rcl_user_info.h>

#include "file_object.h"

class FileManagerTask
{

    protected:

        //! Internal initialization function.
        void _init(const FileManagerTask *pFileManagerTask = nullptr);

    public:

        enum Action
        {
            NoAction = 0,
            ListFiles,
            FileInfo,
            StoreFile,
            ReplaceFile,
            UpdateFile,
            UpdateFileAccessOwner,
            UpdateFileAccessMode,
            UpdateFileVersion,
            UpdateFileTags,
            RetrieveFile,
            RemoveFile,
            FileAudit,
            NTypes
        };

    protected:

        QUuid id;
        RUserInfo executor;
        //! Requestor address (may be empty).
        QString from;
        Action action;
        QSharedPointer<FileObject> object;

    public:

        //! Constructor.
        explicit FileManagerTask(const RUserInfo &executor, const QString &from, Action action, FileObject *object);

        //! Copy constructor.
        FileManagerTask(const FileManagerTask &fileManagerTask);

        //! Destructor.
        ~FileManagerTask();

        //! Assignment operator.
        FileManagerTask &operator =(const FileManagerTask &fileManagerTask);

        //! Get action.
        const QUuid &getId() const;

        //! Get executor.
        const RUserInfo &getExecutor() const;

        //! Get requestor address.
        const QString &getFrom() const;

        //! Get action.
        Action getAction() const;

        //! Get const pointer to object.
        const FileObject *getObject() const;

        //! Get pointer to object.
        FileObject *getObject();

        //! Get shared pointer to object.
        const QSharedPointer<FileObject> &getObjectShared() const;

        static QString actionToString(const FileManagerTask::Action &action);

};

#endif // FILE_MANAGER_TASK_H
