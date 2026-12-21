#include "textsearch.h"

#include <QStringMatcher>

TextSearch::TextSearch(QObject *parent)
    : SearchResults(parent)
{
}

TextFile *TextSearch::textFile() const
{
    return m_file;
}

void TextSearch::setTextFile(TextFile *textFile)
{
    if (m_file == textFile) {
        return;
    }
    if (m_file) {
        m_file->disconnect(this);
    }
    m_file = textFile;
    if (m_file) {
        connect(m_file, &TextFile::contentChanged, this, &TextSearch::restart);
    }
    Q_EMIT textFileChanged();
    restart();
}

void TextSearch::findMatches()
{
    if (!m_file) {
        return;
    }
    const QStringMatcher matcher(query(), isMatchCase() ? Qt::CaseSensitive : Qt::CaseInsensitive);
    const int length = int(query().size());
    for (int piece = 0; piece < m_file->pieceCount(); ++piece) {
        const QStringView text = m_file->pieceView(piece);
        qsizetype counted = 0;
        int lineEnds = 0;
        for (qsizetype found = matcher.indexIn(text); found >= 0; found = matcher.indexIn(text, found + length)) {
            lineEnds += int(text.sliced(counted, found - counted).count(u"\r\n"));
            counted = found;
            const int start = int(found) - lineEnds;
            add({piece, start, start + length});
        }
    }
}
