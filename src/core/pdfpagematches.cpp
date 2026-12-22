#include "pdfpagematches.h"

#include "pdftext.h"

#include <QElapsedTimer>
#include <QPdfDocument>
#include <QPdfSelection>
#include <QPromise>
#include <QtConcurrentRun>

#include <utility>

namespace
{
constexpr qint64 reportIntervalMs = 50;

void measureMatches(QPromise<PdfPageMatches::MatchBoxes> &promise, const QString &path, const QString &password, int page, const QList<SearchMatch> &matches)
{
    if (promise.isCanceled()) {
        return;
    }
    QPdfDocument document;
    document.setPassword(password);
    if (document.load(path) != QPdfDocument::Error::None) {
        return;
    }
    PdfPageMatches::MatchBoxes found;
    QElapsedTimer sinceReport;
    sinceReport.start();
    for (const SearchMatch &match : matches) {
        if (promise.isCanceled()) {
            return;
        }
        found.append(joinedBoxes(document.getSelectionAtIndex(page, match.start, match.end - match.start)));
        if (sinceReport.elapsed() >= reportIntervalMs) {
            promise.addResult(std::exchange(found, {}));
            sinceReport.restart();
        }
    }
    promise.addResult(found);
}
}

PdfPageMatches::PdfPageMatches(QObject *parent)
    : QObject(parent)
{
}

PdfPageMatches::~PdfPageMatches()
{
    stopFinding();
}

PdfSearch *PdfPageMatches::search() const
{
    return m_search;
}

void PdfPageMatches::setSearch(PdfSearch *search)
{
    if (m_search == search) {
        return;
    }
    if (m_search) {
        m_search->disconnect(this);
    }
    m_search = search;
    if (m_search) {
        connect(m_search, &SearchResults::matchesChanged, this, &PdfPageMatches::refresh);
        connect(m_search, &SearchResults::currentChanged, this, &PdfPageMatches::refreshBoxes);
    }
    Q_EMIT searchChanged();
    refresh();
}

int PdfPageMatches::pageIndex() const
{
    return m_pageIndex;
}

void PdfPageMatches::setPageIndex(int index)
{
    if (m_pageIndex == index) {
        return;
    }
    m_pageIndex = index;
    Q_EMIT pageIndexChanged();
    refresh();
}

QList<QRectF> PdfPageMatches::boxes() const
{
    return m_boxes;
}

void PdfPageMatches::refresh()
{
    const QList<SearchMatch> matches = m_search && m_pageIndex >= 0 ? m_search->matchesIn(m_pageIndex) : QList<SearchMatch>();
    if (matches == m_matches) {
        return;
    }
    m_matches = matches;
    stopFinding();
    m_found.clear();
    refreshBoxes();
    if (!m_matches.isEmpty()) {
        findBoxes();
    }
}

void PdfPageMatches::findBoxes()
{
    m_finder = std::make_unique<QFutureWatcher<MatchBoxes>>();
    connect(m_finder.get(), &QFutureWatcherBase::resultsReadyAt, this, [this](int begin, int end) {
        for (int i = begin; i < end; ++i) {
            m_found.append(m_finder->resultAt(i));
        }
        refreshBoxes();
    });
    m_finder->setFuture(QtConcurrent::run(measureMatches, m_search->source().toLocalFile(), m_search->password(), m_pageIndex, m_matches));
}

void PdfPageMatches::stopFinding()
{
    if (m_finder) {
        m_finder->cancel();
        m_finder.reset();
    }
}

void PdfPageMatches::refreshBoxes()
{
    const SearchMatch current = m_search ? SearchMatch{m_search->currentPiece(), m_search->currentStart(), m_search->currentEnd()} : SearchMatch{-1};
    QList<QRectF> boxes;
    for (qsizetype i = 0; i < m_found.size(); ++i) {
        if (m_matches.at(i) != current) {
            boxes.append(m_found.at(i));
        }
    }
    if (boxes == m_boxes) {
        return;
    }
    m_boxes = boxes;
    Q_EMIT boxesChanged();
}
