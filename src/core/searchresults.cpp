#include "searchresults.h"

#include <algorithm>
#include <utility>

SearchResults::SearchResults(QObject *parent)
    : QObject(parent)
{
}

QString SearchResults::query() const
{
    return m_query;
}

void SearchResults::setQuery(const QString &query)
{
    if (m_query == query) {
        return;
    }
    m_query = query;
    Q_EMIT queryChanged();
    restart();
}

bool SearchResults::isMatchCase() const
{
    return m_matchCase;
}

void SearchResults::setMatchCase(bool matchCase)
{
    if (m_matchCase == matchCase) {
        return;
    }
    m_matchCase = matchCase;
    Q_EMIT matchCaseChanged();
    restart();
}

int SearchResults::count() const
{
    return int(m_matches.size());
}

bool SearchResults::isRunning() const
{
    return m_running;
}

int SearchResults::current() const
{
    return m_current;
}

int SearchResults::currentPiece() const
{
    return m_current >= 0 ? m_matches.at(m_current).piece : -1;
}

int SearchResults::currentStart() const
{
    return m_current >= 0 ? m_matches.at(m_current).start : 0;
}

int SearchResults::currentEnd() const
{
    return m_current >= 0 ? m_matches.at(m_current).end : 0;
}

const QList<SearchMatch> &SearchResults::matches() const
{
    return m_matches;
}

QList<SearchMatch> SearchResults::matchesIn(int piece) const
{
    const qsizetype first = firstStartingFrom(piece, 0);
    return m_matches.sliced(first, firstStartingFrom(piece + 1, 0) - first);
}

qsizetype SearchResults::firstEndingAfter(int piece, int position) const
{
    const auto found = std::lower_bound(m_matches.cbegin(), m_matches.cend(), std::pair(piece, position), [](const SearchMatch &match, const auto &place) {
        return std::pair(match.piece, match.end) <= place;
    });
    return found - m_matches.cbegin();
}

qsizetype SearchResults::firstStartingFrom(int piece, int position) const
{
    const auto found = std::lower_bound(m_matches.cbegin(), m_matches.cend(), std::pair(piece, position), [](const SearchMatch &match, const auto &place) {
        return std::pair(match.piece, match.start) < place;
    });
    return found - m_matches.cbegin();
}

void SearchResults::startFrom(int piece, int position)
{
    m_originPiece = piece;
    m_originPosition = position;
    m_waiting = false;
    if (m_current >= 0) {
        m_current = -1;
        Q_EMIT currentChanged();
    }
}

void SearchResults::next()
{
    if (!m_matches.isEmpty()) {
        choose((m_current >= 0 ? m_current + 1 : firstStartingFrom(m_originPiece, m_originPosition)) % m_matches.size());
    }
}

void SearchResults::previous()
{
    if (!m_matches.isEmpty()) {
        const qsizetype from = m_current >= 0 ? m_current : firstStartingFrom(m_originPiece, m_originPosition);
        choose((from + m_matches.size() - 1) % m_matches.size());
    }
}

void SearchResults::choose(qsizetype index)
{
    m_waiting = false;
    m_current = int(index);
    m_originPiece = currentPiece();
    m_originPosition = currentStart();
    Q_EMIT currentChanged();
    Q_EMIT matchChosen();
}

void SearchResults::restart()
{
    m_matches.clear();
    m_current = -1;
    m_waiting = !m_query.isEmpty();
    if (m_waiting) {
        findMatches();
    }
    publish();
}

void SearchResults::add(const SearchMatch &match)
{
    m_matches.append(match);
}

void SearchResults::setRunning(bool running)
{
    if (m_running == running) {
        return;
    }
    m_running = running;
    Q_EMIT runningChanged();
}

void SearchResults::publish()
{
    bool chosen = false;
    bool lost = false;
    if (m_waiting) {
        const qsizetype index = firstStartingFrom(m_originPiece, m_originPosition);
        chosen = !m_matches.isEmpty() && (index < m_matches.size() || !m_running);
        lost = m_matches.isEmpty() && !m_running;
        if (chosen) {
            m_current = int(index % m_matches.size());
        }
        m_waiting = !chosen && !lost;
    }
    Q_EMIT matchesChanged();
    Q_EMIT currentChanged();
    if (chosen) {
        Q_EMIT matchChosen();
    } else if (lost) {
        Q_EMIT matchLost();
    }
}
