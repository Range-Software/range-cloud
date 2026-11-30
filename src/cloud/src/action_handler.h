#ifndef ACTION_HANDLER_H
#define ACTION_HANDLER_H

#include <QObject>
#include <QMap>
#include <QDateTime>
#include <QSharedPointer>

#include <rcl_cloud_action.h>

#include "access_filter_manager.h"
#include "action_manager.h"
#include "ai_query_manager.h"
#include "file_manager.h"
#include "mailer.h"
#include "process_manager.h"
#include "report_manager.h"
#include "user_manager.h"

class ActionHandler : public QObject
{

    Q_OBJECT

    protected:

        //! Pointer to user manager.
        UserManager *userManager;
        //! Pointer to action manager.
        ActionManager *actionManager;
        //! Pointer to process manager.
        ProcessManager *processManager;
        //! Pointer to AI query manager.
        AIQueryManager *aiQueryManager;
        //! Pointer to file manager.
        FileManager *fileManager;
        //! Pointer to report manager.
        ReportManager *reportManager;
        //! Pointer to mailer.
        Mailer *mailer;
        //! Pointer to IP access filter manager.
        AccessFilterManager *accessFilterManager;

        //! Map of file requests.
        QMap<QUuid,QUuid> fileRequests;
        //! Map of process requests.
        QMap<QUuid,QUuid> processRequests;
        //! Service start time (for uptime statistics).
        QDateTime startTime;

    public:

        //! Constructor.
        explicit ActionHandler(UserManager *userManager,
                               ActionManager *actionManager,
                               ProcessManager *processManager,
                               AIQueryManager *aiQueryManager,
                               FileManager *fileManager,
                               ReportManager *reportManager,
                               Mailer *mailer,
                               AccessFilterManager *accessFilterManager,
                               QObject *parent = nullptr);

        //! Resolve action.
        void resolveAction(const RCloudAction &action, const QString &from);

    protected slots:

        //! File manager request is completed.
        void onFileRequestCompleted(const QUuid &requestId, QSharedPointer<const FileObject> object);
        //! Process manager request is completed.
        void onProcessRequestCompleted(const QUuid &requestId, const RCloudProcessResult &result);

    protected:

        //! Extract IP address from "user@address:port" string.
        static QHostAddress findRequestorAddress(const QString &from);

    signals:

        //! Action resolved.
        void resolved(const RCloudAction &action);

};

#endif // ACTION_HANDLER_H
