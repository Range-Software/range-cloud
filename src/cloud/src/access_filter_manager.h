#ifndef ACCESS_FILTER_MANAGER_H
#define ACCESS_FILTER_MANAGER_H

#include <QHostAddress>
#include <QJsonObject>
#include <QString>

#include <memory>

#include <rcl_http_access_filter.h>

#include "configuration.h"

//! Owns the IP access filter shared by all HTTP servers and keeps it in sync with the configuration file.
class AccessFilterManager
{

    protected:

        //! Cloud directory (to locate the configuration file).
        QString cloudDirectory;
        //! IP access filter shared by all HTTP servers.
        std::shared_ptr<RHttpAccessFilter> accessFilter;

    public:

        //! Constructor. Builds the filter from configuration. Throws RError if any setting is invalid.
        AccessFilterManager(const QString &cloudDirectory, const Configuration &configuration);

        //! Return IP access filter to be shared by HTTP servers.
        std::shared_ptr<const RHttpAccessFilter> getAccessFilter() const;

        //! Return current rules in Json form.
        QJsonObject toJson() const;

        //! Replace rules present in given Json ("mode", "whitelist", "blacklist"), store them in the configuration file
        //! and apply them to all HTTP servers. The update is refused if it would block the requesting address.
        //! Throws RError on failure; the filter and the configuration file are then left unchanged.
        //! Returns the new rules in Json form.
        QJsonObject update(const QJsonObject &json, const QHostAddress &requestorAddress, const QString &requestorName);

    protected:

        //! Log summary of given filter rules.
        static void logRules(const RHttpAccessFilter &accessFilter);

};

#endif // ACCESS_FILTER_MANAGER_H
