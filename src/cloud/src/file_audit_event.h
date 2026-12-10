#ifndef FILE_AUDIT_EVENT_H
#define FILE_AUDIT_EVENT_H

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QUuid>

#include <rbl_error.h>

//! Single file store operation recorded in the audit log.
class FileAuditEvent
{

    public:

        struct Result
        {
            static const QString Success;
            static const QString Denied;
            static const QString Failed;
        };

    protected:

        //! Internal initialization function.
        void _init(const FileAuditEvent *pFileAuditEvent = nullptr);

    protected:

        //! Event time (UTC).
        QDateTime dateTime;
        //! Action key (RCloudAction::Action::*::key).
        QString action;
        //! Executing user.
        QString user;
        //! Requestor IP address (empty if unknown or not recorded).
        QString from;
        //! File id.
        QUuid fileId;
        //! File name (path).
        QString fileName;
        //! File owner at the time of the event.
        QString fileOwner;
        //! File version at the time of the event.
        QString fileVersion;
        //! Number of bytes transferred (or file size for operations without transfer).
        qint64 size;
        //! Error type.
        RError::Type errorType;
        //! Files removed by a replace operation.
        QList<QUuid> replacedFileIds;

    public:

        //! Constructor.
        FileAuditEvent();

        //! Copy constructor.
        FileAuditEvent(const FileAuditEvent &fileAuditEvent);

        //! Destructor.
        ~FileAuditEvent() {}

        //! Assignment operator.
        FileAuditEvent &operator =(const FileAuditEvent &fileAuditEvent);

        //! Return true if event has no action.
        bool isNull() const;

        const QDateTime &getDateTime() const;
        void setDateTime(const QDateTime &dateTime);

        const QString &getAction() const;
        void setAction(const QString &action);

        const QString &getUser() const;
        void setUser(const QString &user);

        const QString &getFrom() const;
        void setFrom(const QString &from);

        const QUuid &getFileId() const;
        void setFileId(const QUuid &fileId);

        const QString &getFileName() const;
        void setFileName(const QString &fileName);

        const QString &getFileOwner() const;
        void setFileOwner(const QString &fileOwner);

        const QString &getFileVersion() const;
        void setFileVersion(const QString &fileVersion);

        qint64 getSize() const;
        void setSize(qint64 size);

        RError::Type getErrorType() const;
        void setErrorType(RError::Type errorType);

        const QList<QUuid> &getReplacedFileIds() const;
        void setReplacedFileIds(const QList<QUuid> &replacedFileIds);

        //! Result category (success, denied, failed).
        QString getResult() const;

        //! Create object from Json.
        static FileAuditEvent fromJson(const QJsonObject &json);

        //! Create Json from object.
        QJsonObject toJson() const;

};

#endif // FILE_AUDIT_EVENT_H
