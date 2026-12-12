#ifndef APPLICATION_H
#define APPLICATION_H

#include <QCoreApplication>
#include <QJsonObject>

#include <rbl_tool_input.h>

#include <rcl_http_client.h>
#include <rcl_report_record.h>

class Application : public QCoreApplication
{

    Q_OBJECT

    protected:

        //! HTTP client.
        RHttpClient *httpClient;
        //! Number of started services.
        uint nStartedServices;

        //! Tool input.
        RToolInput toolInput;

        //! Action output file name.
        QString outputFileName;

        //! Directory into which downloaded reports are written.
        QString reportDirectory;

        //! Authentication user.
        QString authUser;
        //! Authentication token.
        QString authToken;

    public:

        //! Constructor.
        explicit Application(int &argc, char **argv);

        //! Return application instance.
        static Application *instance() noexcept;

        //! Return const reference to tool input.
        const RToolInput &getToolInput() const;

        //! Return pointer to HTTP client.
        RHttpClient *getHttpClient();

        //! Return const reference to authentication user.
        const QString &getAuthUser() const;

        //! Return const reference to authentication token.
        const QString &getAuthToken() const;

        //! Return const reference to an action output file name.
        const QString &getOutputFileName() const;

        //! Return const reference to a directory for downloaded reports (empty if reports should be printed).
        const QString &getReportDirectory() const;

        //! Disconnect all running clients.
        void disconnect();

    private:

        //! Parse value of the Json content option. Throws RError if it is not a Json object.
        static QJsonObject parseJsonContent(const QString &jsonContent, const QString &example);

        //! Build report record from a text file. Throws RError on failure.
        static RReportRecord readReportRecord(const QString &fileName, const QJsonObject &json);

    signals:

        //! Application has started.
        void started();

    protected slots:

        //! Catch started signal.
        void onStarted();

};

#endif // APPLICATION_H
