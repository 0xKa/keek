#include "pdfsearch.h"

#include <QPdfDocument>
#include <QPdfSelection>
#include <QPromise>
#include <QtConcurrentRun>

using namespace Qt::StringLiterals;

namespace
{
void readText(QPromise<QString> &promise, const QString &path, const QString &password)
{
    QPdfDocument document;
    document.setPassword(password);
    if (document.load(path) != QPdfDocument::Error::None) {
        return;
    }
    for (int page = 0; page < document.pageCount() && !promise.isCanceled(); ++page) {
        promise.addResult(document.getAllText(page).text());
    }
}

bool hasLettersOnTheirOwnLines(const QString &text)
{
    const qsizetype lineEnds = text.count(u"\r\n"_s);
    return lineEnds > 0 && text.size() - lineEnds * 2 < lineEnds * 2;
}

QRegularExpression expressionFor(const QString &query, bool matchCase, bool acrossLetters)
{
    QString pattern;
    bool inSpace = false;
    for (const QChar character : query) {
        if (!character.isSpace()) {
            if (acrossLetters && !pattern.isEmpty() && !inSpace && !character.isLowSurrogate()) {
                pattern += u"\\s*"_s;
            }
            pattern += QRegularExpression::escape(QString(character));
        } else if (!inSpace) {
            pattern += u"\\s+"_s;
        }
        inSpace = character.isSpace();
    }
    QRegularExpression::PatternOptions options = QRegularExpression::UseUnicodePropertiesOption;
    options.setFlag(QRegularExpression::CaseInsensitiveOption, !matchCase);
    return QRegularExpression(pattern, options);
}
}

PdfSearch::PdfSearch(QObject *parent)
    : SearchResults(parent)
{
}

PdfSearch::~PdfSearch()
{
    stopReading();
}

QUrl PdfSearch::source() const
{
    return m_source;
}

void PdfSearch::setSource(const QUrl &source)
{
    if (m_source == source) {
        return;
    }
    m_source = source;
    forgetPages();
    Q_EMIT sourceChanged();
    restart();
}

QString PdfSearch::password() const
{
    return m_password;
}

void PdfSearch::setPassword(const QString &password)
{
    if (m_password == password) {
        return;
    }
    m_password = password;
    forgetPages();
    Q_EMIT passwordChanged();
    restart();
}

void PdfSearch::forgetPages()
{
    stopReading();
    m_pages.clear();
    setRunning(false);
}

void PdfSearch::findMatches()
{
    m_expression = expressionFor(query(), isMatchCase(), false);
    m_letterExpression = expressionFor(query(), isMatchCase(), true);
    readPages();
    for (int page = 0; page < m_pages.size(); ++page) {
        searchPage(page);
    }
}

void PdfSearch::readPages()
{
    if (m_reader || !m_source.isLocalFile()) {
        return;
    }
    m_reader = std::make_unique<QFutureWatcher<QString>>();
    connect(m_reader.get(), &QFutureWatcherBase::resultsReadyAt, this, &PdfSearch::pagesRead);
    connect(m_reader.get(), &QFutureWatcherBase::finished, this, [this] {
        setRunning(false);
        publish();
    });
    setRunning(true);
    m_reader->setFuture(QtConcurrent::run(readText, m_source.toLocalFile(), m_password));
}

void PdfSearch::stopReading()
{
    if (m_reader) {
        m_reader->cancel();
        m_reader.reset();
    }
}

void PdfSearch::searchPage(int page)
{
    const QString &text = m_pages.at(page);
    QRegularExpressionMatchIterator found = (hasLettersOnTheirOwnLines(text) ? m_letterExpression : m_expression).globalMatch(text);
    while (found.hasNext()) {
        const QRegularExpressionMatch match = found.next();
        add({page, int(match.capturedStart()), int(match.capturedEnd())});
    }
}

void PdfSearch::pagesRead(int begin, int end)
{
    for (int page = begin; page < end; ++page) {
        m_pages.append(m_reader->resultAt(page));
        if (!query().isEmpty()) {
            searchPage(page);
        }
    }
    publish();
}
