#include <rbl_statistics.h>

#include "service_statistics.h"
#include <QJsonArray>

const qsizetype ServiceStatistics::maxDataSetSize = 10000;

void ServiceStatistics::_init(const ServiceStatistics *pServiceStatistics)
{
    if (pServiceStatistics)
    {
        this->name = pServiceStatistics->name;
        this->dataCounter = pServiceStatistics->dataCounter;
        this->dataSetMap = pServiceStatistics->dataSetMap;
        this->dataSetNext = pServiceStatistics->dataSetNext;
    }
}

ServiceStatistics::ServiceStatistics()
{
    this->_init();
}

ServiceStatistics::ServiceStatistics(const ServiceStatistics &serviceStatistics)
{
    this->_init(&serviceStatistics);
}

ServiceStatistics &ServiceStatistics::operator =(const ServiceStatistics &serviceStatistics)
{
    this->_init(&serviceStatistics);
    return (*this);
}

const QString &ServiceStatistics::getName() const
{
    return this->name;
}

void ServiceStatistics::setName(const QString &name)
{
    this->name = name;
}

void ServiceStatistics::clear()
{
    this->dataCounter.clear();
    this->dataSetMap.clear();
    this->dataSetNext.clear();
}

void ServiceStatistics::recordCounter(const QString &key, qsizetype counter)
{
    this->dataCounter[key] += counter;
}

void ServiceStatistics::recordValue(const QString &key, double value)
{
    // Keep only the most recent samples so memory stays bounded for the
    // lifetime of the server. Order is irrelevant for the computed statistics.
    RRVector &values = this->dataSetMap[key];
    if (qsizetype(values.size()) < ServiceStatistics::maxDataSetSize)
    {
        values.push_back(value);
        return;
    }
    qsizetype &next = this->dataSetNext[key];
    values[next] = value;
    next = (next + 1) % ServiceStatistics::maxDataSetSize;
}

void ServiceStatistics::setValues(const QString &key, const RRVector &values)
{
    this->dataSetMap[key] = values;
    this->dataSetNext.remove(key);
}

QJsonObject ServiceStatistics::toJson() const
{
    QJsonObject jObject;

    jObject["name"] = this->name;
    for (auto iter = this->dataCounter.cbegin(); iter != this->dataCounter.cend(); ++iter)
    {
        jObject[iter.key()] = iter.value();
    }
    for (auto iter = this->dataSetMap.cbegin(); iter != this->dataSetMap.cend(); ++iter)
    {
        jObject[iter.key()] = RStatistics(iter.value()).toJson();
    }

    return jObject;
}
