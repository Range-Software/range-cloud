#ifndef FILE_INDEX_H
#define FILE_INDEX_H

#include <QHash>
#include <QMap>
#include <QUuid>

#include <rcl_file_info.h>

class FileIndex
{

    protected:

        //! Internal initialization function.
        void _init(const FileIndex *pFileIndex = nullptr);

    protected:

        //! File info.
        QMap<QUuid,RFileInfo> index;

        //! Aggregated size and number of files.
        struct StoreTotals
        {
            qint64 size = 0;
            qint64 count = 0;
        };
        //! Totals over all files.
        StoreTotals totals;
        //! Totals per owner user, kept in sync with index so quota checks
        //! do not have to scan the whole index.
        QHash<QString,StoreTotals> userTotals;

        //! Add file to the totals.
        void addToTotals(const RFileInfo &fileInfo);

        //! Remove file from the totals.
        void removeFromTotals(const RFileInfo &fileInfo);

    public:

        //! Constructor.
        FileIndex();

        //! Copy constructor.
        FileIndex(const FileIndex &fileIndex);

        //! Destructor.
        ~FileIndex();

        //! Assignment operator.
        FileIndex &operator =(const FileIndex &fileIndex);

        //! Read index from file.
        void readFromFile(const QString &fileName);

        //! Read index to file.
        void writeToFile(const QString &fileName) const;

        //! List files for given user.
        template<typename AccessHandler> QList<RFileInfo> listUserObjects(AccessHandler &&accessHandler) const
        {
            QList<RFileInfo> fileList;

            for (auto iter = this->index.cbegin(); iter != this->index.cend(); ++iter)
            {
                const RFileInfo &fileInfo = iter.value();
                if (accessHandler(fileInfo))
                {
                    fileList.append(fileInfo);
                }
            }

            return fileList;
        }

        //! Register file.
        void registerObject(const RFileInfo &fileInfo);

        //! Unregister file.
        RFileInfo unregisterObject(const QUuid &id);

        //! Find object.
        bool objectExists(QUuid objectId) const;

        //! Get object info.
        RFileInfo getObjectInfo(const QUuid &id) const;

        //! Return size of the index (number of entries).
        qsizetype getSize() const;

        //! Find store size (total file size), optionally for files owned by given user.
        qint64 findStoreSize(const QString &user = QString()) const;

        //! Find store count (total file count), optionally for files owned by given user.
        qint64 findStoreCount(const QString &user = QString()) const;

        //! Get statistics output in Json form.
        QJsonObject getStatisticsJson() const;

};

#endif // FILE_INDEX_H
