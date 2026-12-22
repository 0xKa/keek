#include "tablesearch.h"

#include <QStringMatcher>

TableSearch::TableSearch(QObject *parent)
    : SearchResults(parent)
{
}

TableFile *TableSearch::tableFile() const
{
    return m_file;
}

void TableSearch::setTableFile(TableFile *tableFile)
{
    if (m_file == tableFile) {
        return;
    }
    if (m_file) {
        m_file->disconnect(this);
    }
    m_file = tableFile;
    if (m_file) {
        connect(m_file, &TableFile::contentChanged, this, &TableSearch::restart);
    }
    Q_EMIT tableFileChanged();
    restart();
}

bool TableSearch::matches(int record, int column) const
{
    const qsizetype index = firstEndingAfter(record, column);
    const QList<SearchMatch> &found = SearchResults::matches();
    return index < found.size() && found.at(index).piece == record && found.at(index).start == column;
}

void TableSearch::findMatches()
{
    if (!m_file) {
        return;
    }
    const QStringMatcher matcher(query(), isMatchCase() ? Qt::CaseSensitive : Qt::CaseInsensitive);
    const QList<QStringList> &records = m_file->records();
    for (int record = 0; record < records.size(); ++record) {
        const QStringList &cells = records.at(record);
        for (int column = 0; column < cells.size(); ++column) {
            if (matcher.indexIn(cells.at(column)) >= 0) {
                add({record, column, column + 1});
            }
        }
    }
}
