#ifndef PROCESS_MANAGER_SETTINGS_H
#define PROCESS_MANAGER_SETTINGS_H

#include <QString>

#include "service_settings.h"

class ProcessManagerSettings : public ServiceSettings
{

    protected:

        //! Internal initialization function.
        void _init(const ProcessManagerSettings *pProcessManagerSettings = nullptr);

    protected:

        //! Path to log directory.
        QString logDirectory;
        //! Path to working directory.
        QString workingDirectory;
        //! Path to processes directory.
        QString processesDirectory;
        //! Processes file name.
        QString processesFileName;
        //! Path to Range CA directory.
        QString rangeCaDirectory;
        //! Maximum process run time in milliseconds (0 = unlimited).
        qint64 processTimeoutMs;
        //! Maximum number of concurrently running processes (0 = unlimited).
        qsizetype maxRunningProcesses;

    public:

        //! Default maximum process run time in milliseconds.
        static const qint64 defaultProcessTimeoutMs;
        //! Default maximum number of concurrently running processes.
        static const qsizetype defaultMaxRunningProcesses;

        //! Constructor.
        ProcessManagerSettings();

        //! Copy constructor.
        ProcessManagerSettings(const ProcessManagerSettings &processManagerSettings);

        //! Destructor.
        ~ProcessManagerSettings() {}

        //! Assignment operator.
        ProcessManagerSettings &operator =(const ProcessManagerSettings &processManagerSettings);

        //! Get const reference to log directory path.
        const QString &getLogDirectory() const;

        //! Set new log directory path.
        void setLogDirectory(const QString &logDirectory);

        //! Get const reference to working directory path.
        const QString &getWorkingDirectory() const;

        //! Set new working directory path.
        void setWorkingDirectory(const QString &workingDirectory);

        //! Get const reference to processes directory path.
        const QString &getProcessesDirectory() const;

        //! Set new processes directory path.
        void setProcessesDirectory(const QString &processesDirectory);

        //! Get const reference to processes file name.
        const QString &getProcessesFileName() const;

        //! Set new processes file name.
        void setProcessesFileName(const QString &processesFileName);

        //! Get const reference to Range CA directory path.
        const QString &getRangeCaDirectory() const;

        //! Set new Range CA directory path.
        void setRangeCaDirectory(const QString &rangeCaDirectory);

        //! Get maximum process run time in milliseconds (0 = unlimited).
        qint64 getProcessTimeoutMs() const;

        //! Set maximum process run time in milliseconds (0 = unlimited).
        void setProcessTimeoutMs(qint64 processTimeoutMs);

        //! Get maximum number of concurrently running processes (0 = unlimited).
        qsizetype getMaxRunningProcesses() const;

        //! Set maximum number of concurrently running processes (0 = unlimited).
        void setMaxRunningProcesses(qsizetype maxRunningProcesses);

};

#endif // PROCESS_MANAGER_SETTINGS_H
