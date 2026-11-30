#include <rbl_error.h>
#include <rbl_logger.h>

#include "access_filter_manager.h"

AccessFilterManager::AccessFilterManager(const QString &cloudDirectory, const Configuration &configuration)
    : cloudDirectory{cloudDirectory}
    , accessFilter{std::make_shared<RHttpAccessFilter>()}
{
    R_LOG_TRACE_IN;
    // Invalid entries abort the start-up rather than being skipped, so a mistyped entry can never let
    // a blocked address through.
    RHttpAccessFilter newFilter;
    newFilter.setMode(RHttpAccessFilter::modeFromString(configuration.getIpFilterMode()));
    newFilter.setWhitelist(configuration.getIpWhitelist());
    newFilter.setBlacklist(configuration.getIpBlacklist());
    (*this->accessFilter) = newFilter;
    AccessFilterManager::logRules(*this->accessFilter);
    R_LOG_TRACE_OUT;
}

std::shared_ptr<const RHttpAccessFilter> AccessFilterManager::getAccessFilter() const
{
    return this->accessFilter;
}

QJsonObject AccessFilterManager::toJson() const
{
    return this->accessFilter->toJson();
}

QJsonObject AccessFilterManager::update(const QJsonObject &json, const QHostAddress &requestorAddress, const QString &requestorName)
{
    R_LOG_TRACE_IN;

    RHttpAccessFilter newFilter(this->accessFilter->updated(json));

    if (!newFilter.isAllowed(requestorAddress))
    {
        R_LOG_TRACE_OUT;
        throw RError(RError::InvalidInput,R_ERROR_REF,
                     "IP filter update refused: it would block the address \"%s\" this request came from.",
                     RHttpAccessFilter::normalizeAddress(requestorAddress).toString().toUtf8().constData());
    }

    // Store first, so the running filter never differs from what the next start-up will load.
    Configuration configuration(this->cloudDirectory);
    configuration.setIpFilterMode(RHttpAccessFilter::modeToString(newFilter.getMode()));
    configuration.setIpWhitelist(newFilter.getWhitelist());
    configuration.setIpBlacklist(newFilter.getBlacklist());
    configuration.sync();

    (*this->accessFilter) = newFilter;

    RLogger::info("[AccessFilterManager] IP filter updated by \"%s\".\n",requestorName.toUtf8().constData());
    AccessFilterManager::logRules(*this->accessFilter);

    R_LOG_TRACE_RETURN(this->accessFilter->toJson());
}

void AccessFilterManager::logRules(const RHttpAccessFilter &accessFilter)
{
    const QStringList whitelist = accessFilter.getWhitelist();
    const QStringList blacklist = accessFilter.getBlacklist();
    RLogger::info("[AccessFilterManager] IP filter mode: %s (whitelist: %d entries, blacklist: %d entries)\n",
                  RHttpAccessFilter::modeToString(accessFilter.getMode()).toUtf8().constData(),
                  int(whitelist.size()),
                  int(blacklist.size()));
    if (accessFilter.getMode() == RHttpAccessFilter::AllowWhitelistedOnly && whitelist.isEmpty())
    {
        RLogger::warning("[AccessFilterManager] IP filter mode is \"whitelist\" but the whitelist is empty. All connections will be refused.\n");
    }
}
