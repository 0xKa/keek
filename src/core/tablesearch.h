#pragma once

#include "searchresults.h"
#include "tablefile.h"

#include <QPointer>

class TableSearch : public SearchResults
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(TableFile *tableFile READ tableFile WRITE setTableFile NOTIFY tableFileChanged FINAL)

public:
    explicit TableSearch(QObject *parent = nullptr);

    TableFile *tableFile() const;
    void setTableFile(TableFile *tableFile);

    Q_INVOKABLE bool matches(int record, int column) const;

Q_SIGNALS:
    void tableFileChanged();

protected:
    void findMatches() override;

private:
    QPointer<TableFile> m_file;
};
