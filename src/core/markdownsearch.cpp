#include "markdownsearch.h"

#include <QStringMatcher>

MarkdownSearch::MarkdownSearch(QObject *parent)
    : SearchResults(parent)
{
}

MarkdownDocument *MarkdownSearch::content() const
{
    return m_content;
}

void MarkdownSearch::setContent(MarkdownDocument *content)
{
    if (m_content == content) {
        return;
    }
    if (m_content) {
        m_content->disconnect(this);
    }
    m_content = content;
    if (m_content) {
        connect(m_content, &MarkdownDocument::textChanged, this, &MarkdownSearch::restart);
    }
    Q_EMIT contentChanged();
    restart();
}

void MarkdownSearch::findMatches()
{
    if (!m_content) {
        return;
    }
    const QString text = m_content->text();
    const QStringMatcher matcher(query(), isMatchCase() ? Qt::CaseSensitive : Qt::CaseInsensitive);
    const int length = int(query().size());
    for (qsizetype found = matcher.indexIn(text); found >= 0; found = matcher.indexIn(text, found + length)) {
        add({0, int(found), int(found) + length});
    }
}
