#include "file_manager_settings.h"

void FileManagerSettings::_init(const FileManagerSettings *pFileManagerSettings)
{
    this->ServiceSettings::_init(pFileManagerSettings);
    if (pFileManagerSettings)
    {
        this->fileStore = pFileManagerSettings->fileStore;
        this->maxStoreSize = pFileManagerSettings->maxStoreSize;
        this->maxFileSize = pFileManagerSettings->maxFileSize;
        this->maxReadThreads = pFileManagerSettings->maxReadThreads;
        this->auditEnabled = pFileManagerSettings->auditEnabled;
        this->auditDirectory = pFileManagerSettings->auditDirectory;
        this->auditRetentionDays = pFileManagerSettings->auditRetentionDays;
        this->auditRecordRemoteAddress = pFileManagerSettings->auditRecordRemoteAddress;
        this->auditIncludeReads = pFileManagerSettings->auditIncludeReads;
    }
}

FileManagerSettings::FileManagerSettings()
    : maxStoreSize(-1)
    , maxFileSize(-1)
    , maxReadThreads(4)
    , auditEnabled(true)
    , auditRetentionDays(90)
    , auditRecordRemoteAddress(true)
    , auditIncludeReads(false)
{
    this->_init();
    this->name = "FileService";
}

FileManagerSettings::FileManagerSettings(const FileManagerSettings &fileManagerSettings)
    : ServiceSettings(fileManagerSettings)
{
    this->_init(&fileManagerSettings);
}

FileManagerSettings &FileManagerSettings::operator =(const FileManagerSettings &fileManagerSettings)
{
    this->_init(&fileManagerSettings);
    return (*this);
}

const QString &FileManagerSettings::getFileStore() const
{
    return this->fileStore;
}

void FileManagerSettings::setFileStore(const QString &fileStore)
{
    this->fileStore = fileStore;
}

qint64 FileManagerSettings::getMaxStoreSize() const
{
    return this->maxStoreSize;
}

void FileManagerSettings::setMaxStoreSize(qint64 maxStoreSize)
{
    this->maxStoreSize = maxStoreSize;
}

qint64 FileManagerSettings::getMaxFileSize() const
{
    return this->maxFileSize;
}

void FileManagerSettings::setMaxFileSize(qint64 maxFileSize)
{
    this->maxFileSize = maxFileSize;
}

int FileManagerSettings::getMaxReadThreads() const
{
    return this->maxReadThreads;
}

void FileManagerSettings::setMaxReadThreads(int maxReadThreads)
{
    this->maxReadThreads = qMax(1,maxReadThreads);
}

bool FileManagerSettings::getAuditEnabled() const
{
    return this->auditEnabled;
}

void FileManagerSettings::setAuditEnabled(bool auditEnabled)
{
    this->auditEnabled = auditEnabled;
}

const QString &FileManagerSettings::getAuditDirectory() const
{
    return this->auditDirectory;
}

void FileManagerSettings::setAuditDirectory(const QString &auditDirectory)
{
    this->auditDirectory = auditDirectory;
}

int FileManagerSettings::getAuditRetentionDays() const
{
    return this->auditRetentionDays;
}

void FileManagerSettings::setAuditRetentionDays(int auditRetentionDays)
{
    this->auditRetentionDays = auditRetentionDays;
}

bool FileManagerSettings::getAuditRecordRemoteAddress() const
{
    return this->auditRecordRemoteAddress;
}

void FileManagerSettings::setAuditRecordRemoteAddress(bool auditRecordRemoteAddress)
{
    this->auditRecordRemoteAddress = auditRecordRemoteAddress;
}

bool FileManagerSettings::getAuditIncludeReads() const
{
    return this->auditIncludeReads;
}

void FileManagerSettings::setAuditIncludeReads(bool auditIncludeReads)
{
    this->auditIncludeReads = auditIncludeReads;
}
