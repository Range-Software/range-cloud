#ifndef FILE_MANAGER_SETTINGS_H
#define FILE_MANAGER_SETTINGS_H

#include <QString>

#include "service_settings.h"

class FileManagerSettings : public ServiceSettings
{

    protected:

        //! Internal initialization function.
        void _init(const FileManagerSettings *pFileManagerSettings = nullptr);

    protected:

        //! Path to file store.
        QString fileStore;
        //! Max store size.
        qint64 maxStoreSize;
        //! Max file size.
        qint64 maxFileSize;
        //! Number of threads serving read requests (list, info, download) concurrently.
        int maxReadThreads;
        //! Record file operations in the audit log.
        bool auditEnabled;
        //! Directory holding audit log files.
        QString auditDirectory;
        //! Number of days to keep audit log files (<= 0 keeps them forever).
        int auditRetentionDays;
        //! Record requestor IP address in audit events.
        bool auditRecordRemoteAddress;
        //! Record also list-files and file-info requests.
        bool auditIncludeReads;

    public:

        //! Constructor.
        FileManagerSettings();

        //! Copy constructor.
        FileManagerSettings(const FileManagerSettings &fileManagerSettings);

        //! Destructor.
        ~FileManagerSettings() {}

        //! Assignment operator.
        FileManagerSettings &operator =(const FileManagerSettings &fileManagerSettings);

        //! Get const reference to file store.
        const QString &getFileStore() const;

        //! Set new file store.
        void setFileStore(const QString &fileStore);

        //! Return maximum store size.
        qint64 getMaxStoreSize() const;

        //! Set maximum store size.
        void setMaxStoreSize(qint64 maxStoreSize);

        //! Return maximum file size.
        qint64 getMaxFileSize() const;

        //! Set maximum file size.
        void setMaxFileSize(qint64 maxFileSize);

        //! Return number of threads serving read requests concurrently.
        int getMaxReadThreads() const;

        //! Set number of threads serving read requests concurrently (minimum 1).
        void setMaxReadThreads(int maxReadThreads);

        //! Return true if file operations are recorded in the audit log.
        bool getAuditEnabled() const;

        //! Set whether file operations are recorded in the audit log.
        void setAuditEnabled(bool auditEnabled);

        //! Get const reference to audit log directory.
        const QString &getAuditDirectory() const;

        //! Set audit log directory.
        void setAuditDirectory(const QString &auditDirectory);

        //! Return number of days audit log files are kept (<= 0 keeps them forever).
        int getAuditRetentionDays() const;

        //! Set number of days audit log files are kept (<= 0 keeps them forever).
        void setAuditRetentionDays(int auditRetentionDays);

        //! Return true if requestor IP address is recorded.
        bool getAuditRecordRemoteAddress() const;

        //! Set whether requestor IP address is recorded.
        void setAuditRecordRemoteAddress(bool auditRecordRemoteAddress);

        //! Return true if list-files and file-info requests are recorded.
        bool getAuditIncludeReads() const;

        //! Set whether list-files and file-info requests are recorded.
        void setAuditIncludeReads(bool auditIncludeReads);

};

#endif // FILE_MANAGER_SETTINGS_H
