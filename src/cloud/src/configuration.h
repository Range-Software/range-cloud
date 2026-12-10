#ifndef CONFIGURATION_H
#define CONFIGURATION_H

#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>

class Configuration
{

    protected:

        static const QString cloudDirectoryBase;
        static const QString rangeCaDirectoryBase;
        static const QString storeDirectoryBase;
        static const QString configurationDirectoryBase;
        static const QString certificateDirectoryBase;
        static const QString serverCertificateDirectoryBase;
        static const QString caCertificateDirectoryBase;
        static const QString logDirectoryBase;
        static const QString variableDirectoryBase;
        static const QString processesDirectoryBase;
        static const QString reportsDirectoryBase;
        static const QString fileAuditDirectoryBase;

        static const QString configurationFileBase;
        static const QString actionsFileBase;
        static const QString processesFileBase;
        static const QString aiQueriesFileBase;
        static const QString aiFileStoreIndexFileBase;
        static const QString usersFileBase;
        static const QString logFileBase;

    protected:

        //! Internal initialization function.
        void _init(const Configuration *pConfiguration = nullptr);

    protected:

        QString cloudDirectory;
        QString rangeCaDirectory;

        uint publicHttpPort;
        uint privateHttpPort;

        quint32 rateLimitPerSecond;
        qint64 maxBodySize;
        quint32 maxConnections;
        quint32 maxConnectionsPerHost;

        QString ipFilterMode;
        QStringList ipWhitelist;
        QStringList ipBlacklist;

        QString publicKey;
        QString privateKey;
        QString privateKeyPassword;
        QString caPublicKey;

        QString fileStore;
        qint64 fileStoreMaxSize;
        qint64 fileStoreMaxFileSize;

        bool fileAuditEnabled;
        QString fileAuditDirectory;
        int fileAuditRetentionDays;
        bool fileAuditRecordRemoteAddress;
        bool fileAuditIncludeReads;

        qint64 maxReportLength;
        qint64 maxCommentLength;

        QString senderEmailAddress;

        QString aiType;
        QString aiApiUrl;
        QString aiApiKey;
        QString aiModel;
        qint64 aiMaxTokens;
        qint64 aiMaxFileContextSize;
        qint64 aiRemoteFileStoreSize;

    public:

        //! Constructor.
        Configuration(const QString &cloudDirectory);

        //! Copy constructor.
        Configuration(const Configuration &configuration);

        //! Destructor.
        ~Configuration() { }

        //! Assignment operator.
        Configuration &operator =(const Configuration &configuration);

        const QString &getRangeCaDirectory() const;
        void setRangeCaDirectory(const QString &rangeCaDirectory);

        uint getPublicHttpPort() const;
        void setPublicHttpPort(uint publicHttpPort);

        uint getPrivateHttpPort() const;
        void setPrivateHttpPort(uint privateHttpPort);

        quint32 getRateLimitPerSecond() const;
        void setRateLimitPerSecond(quint32 rateLimitPerSecond);

        qint64 getMaxBodySize() const;
        void setMaxBodySize(qint64 maxBodySize);

        quint32 getMaxConnections() const;
        void setMaxConnections(quint32 maxConnections);

        quint32 getMaxConnectionsPerHost() const;
        void setMaxConnectionsPerHost(quint32 maxConnectionsPerHost);

        const QString &getIpFilterMode() const;
        void setIpFilterMode(const QString &ipFilterMode);

        const QStringList &getIpWhitelist() const;
        void setIpWhitelist(const QStringList &ipWhitelist);

        const QStringList &getIpBlacklist() const;
        void setIpBlacklist(const QStringList &ipBlacklist);

        const QString &getPublicKey() const;
        void setPublicKey(const QString &publicKey);

        const QString &getPrivateKey() const;
        void setPrivateKey(const QString &privateKey);

        const QString &getPrivateKeyPassword() const;
        void setPrivateKeyPassword(const QString &privateKeyPassword);

        const QString &getCaPublicKey() const;
        void setCaPublicKey(const QString &caPublicKey);

        const QString &getFileStore() const;
        void setFileStore(const QString &fileStore);

        qint64 getFileStoreMaxSize() const;
        void setFileStoreMaxSize(qint64 fileStoreMaxSize);

        qint64 getFileStoreMaxFileSize() const;
        void setFileStoreMaxFileSize(qint64 fileStoreMaxFileSize);

        bool getFileAuditEnabled() const;
        void setFileAuditEnabled(bool fileAuditEnabled);

        const QString &getFileAuditDirectory() const;
        void setFileAuditDirectory(const QString &fileAuditDirectory);

        int getFileAuditRetentionDays() const;
        void setFileAuditRetentionDays(int fileAuditRetentionDays);

        bool getFileAuditRecordRemoteAddress() const;
        void setFileAuditRecordRemoteAddress(bool fileAuditRecordRemoteAddress);

        bool getFileAuditIncludeReads() const;
        void setFileAuditIncludeReads(bool fileAuditIncludeReads);

        qint64 getMaxReportLength() const;
        void setMaxReportLength(qint64 maxReportLength);

        qint64 getMaxCommentLength() const;
        void setMaxCommentLength(qint64 maxCommentLength);

        const QString &getSenderEmailAddress() const;
        void setSenderEmailAddress(const QString &senderEmailAddress);

        const QString &getAiType() const;
        void setAiType(const QString &aiType);

        const QString &getAiApiUrl() const;
        void setAiApiUrl(const QString &aiApiUrl);

        const QString &getAiApiKey() const;
        void setAiApiKey(const QString &aiApiKey);

        const QString &getAiModel() const;
        void setAiModel(const QString &aiModel);

        qint64 getAiMaxTokens() const;
        void setAiMaxTokens(qint64 aiMaxTokens);

        qint64 getAiMaxFileContextSize() const;
        void setAiMaxFileContextSize(qint64 aiMaxFileContextSize);

        qint64 getAiRemoteFileStoreSize() const;
        void setAiRemoteFileStoreSize(qint64 aiRemoteFileStoreSize);

        //! Get AI remote file store index file path.
        QString getAiFileStoreIndexFilePath() const;

        //! Get log directory path.
        QString getLogDirectoryPath() const;

        //! Get configuration directory path.
        QString getConfigurationDirectoryPath() const;

        //! Get certificate directory path.
        QString getCertificateDirectoryPath() const;

        //! Get server certificate directory path.
        QString getServerCertificateDirectoryPath() const;

        //! Get CA certificate directory path.
        QString getCaCertificateDirectoryPath() const;

        //! Get variable directory path.
        QString getVariableDirectoryPath() const;

        //! Get processes scripts directory path.
        QString getProcessesDirectoryPath() const;

        //! Get reports directory path.
        QString getReportsDirectoryPath() const;

        //! Get users file path.
        QString getUsersFilePath() const;

        //! Get actions file path.
        QString getActionsFilePath() const;

        //! Get processes file path.
        QString getProcessesFilePath() const;

        //! Get AI queries file path.
        QString getAiQueriesFilePath() const;

        //! Get log file path.
        QString getLogFilePath() const;

        //! Print configuration to standard output.
        void print() const;

        //! Writes any unsaved changes to permanent storage.
        void sync() const;

    private:

        //! Create configuration object from Json.
        void fromJson(const QJsonObject &json);

        //! Create Json from configuration object.
        QJsonObject toJson() const;

        //! Convert Json array of strings to string list. Throws RError if any value is not a string.
        static QStringList stringListFromJson(const QJsonArray &jsonArray, const QString &key);

        //! Read boolean value stored either as Json bool or as "true"/"false" string.
        static bool boolFromJson(const QJsonValue &value, bool defaultValue);

        //! Read from file.
        void readFile(const QString fileName);

        //! Write to file.
        void writeFile(const QString fileName) const;

        //! Build path.
        static QString buildPath(const QString &direcotryPath, const QString &basename);

        //! Build configuration directory path.
        static QString buildConfigurationDirectoryPath(const QString &cloudDirectoryPath);

        //! Build log directory path.
        static QString buildLogDirectoryPath(const QString &cloudDirectoryPath);

        //! Build variable directory path.
        static QString buildVariableDirectoryPath(const QString &cloudDirectoryPath);

        //! Build processes scripts directory path.
        static QString buildProcessesDirectoryPath(const QString &cloudDirectoryPath);

        //! Build reports directory path.
        static QString buildReportsDirectoryPath(const QString &cloudDirectoryPath);

        //! Build certificate directory path.
        static QString buildCertificateDirectoryPath(const QString &cloudDirectoryPath);

        //! Build server certificate directory path.
        static QString buildServerCertificateDirectoryPath(const QString &cloudDirectoryPath);

        //! Build CA certificate directory path.
        static QString buildCaCertificateDirectoryPath(const QString &cloudDirectoryPath);

        //! Build configuration file name.
        static QString buildConfigurationFilePath(const QString &cloudDirectoryPath);

        //! Build users file path.
        static QString buildUsersFilePath(const QString &cloudDirectoryPath);

        //! Build actions file path.
        static QString buildActionsFilePath(const QString &cloudDirectoryPath);

        //! Build processes file path.
        static QString buildProcessesFilePath(const QString &cloudDirectoryPath);

        //! Build AI queries file path.
        static QString buildAiQueriesFilePath(const QString &cloudDirectoryPath);

        //! Build log file path.
        static QString buildLogFilePath(const QString &cloudDirectoryPath);

    public:

        //! Get default cloud directory path.
        static QString getDefaultCloudDirectoryPath();

        //! Get default Range CA directory path.
        static QString getDefaultRangeCaDirectoryPath();

        //! Get default file store path.
        static QString getDefaultFileStorePath(const QString &cloudDirectoryPath = Configuration::getDefaultCloudDirectoryPath());

        //! Get default maximum file store size.
        static qint64 getDefaultFileStoreMaxSize();

        //! Get default maximum file size in file store.
        static qint64 getDefaultFileStoreMaxFileSize();

        //! Return default file audit log directory.
        static QString getDefaultFileAuditDirectoryPath(const QString &cloudDirectoryPath = Configuration::getDefaultCloudDirectoryPath());

        //! Return default number of days file audit log files are kept.
        static int getDefaultFileAuditRetentionDays();

        //! Get maximum report length.
        static qint64 getDefaultMaxReportLength();

        //! Get maximum comment length.
        static qint64 getDefaultMaxCommentLength();

        //! Get default public HTTP port.
        static uint getDefaultPublicHttpPort();

        //! Get default private HTTP port.
        static uint getDefaultPrivateHttpPort();

        //! Get default maximum number of incoming requests per second per IP accepted by the server.
        static quint32 getDefaultRateLimitPerSecond();

        //! Get default maximum maximum body size accepted by the server.
        static qint64 getDefaultMaxBodySize();

        //! Get default maximum number of simultaneous connections accepted by the server.
        static quint32 getDefaultMaxConnections();

        //! Get default maximum number of simultaneous connections per host (IP) accepted by the server.
        static quint32 getDefaultMaxConnectionsPerHost();

        //! Get default IP filter mode ("blacklist" = block blacklisted addresses, "whitelist" = allow only whitelisted addresses).
        static QString getDefaultIpFilterMode();

        //! Get default private key file path.
        static QString getDefaultPrivateKeyPath(const QString &cloudDirectoryPath = Configuration::getDefaultCloudDirectoryPath());

        //! Get default public key file path.
        static QString getDefaultPublicKeyPath(const QString &cloudDirectoryPath = Configuration::getDefaultCloudDirectoryPath());

        //! Get default CA public key file path.
        static QString getDefaultCaPublicKeyPath(const QString &cloudDirectoryPath = Configuration::getDefaultCloudDirectoryPath());

        //! Get default sender email address.
        static QString getDefaultSenderEmailAddress();

        //! Get default AI agent type.
        static QString getDefaultAiType();

        //! Get default AI API endpoint URL.
        static QString getDefaultAiApiUrl();

        //! Get default AI API key.
        static QString getDefaultAiApiKey();

        //! Get default AI model name.
        static QString getDefaultAiModel();

        //! Get default AI maximum number of tokens to generate.
        static qint64 getDefaultAiMaxTokens();

        //! Get default AI maximum size of a file embedded into query context.
        static qint64 getDefaultAiMaxFileContextSize();

        //! Get default AI remote (Anthropic) file store capacity in bytes.
        static qint64 getDefaultAiRemoteFileStoreSize();

};

#endif // CONFIGURATION_H
