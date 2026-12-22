#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

struct SearchMatch {
    int piece = 0;
    int start = 0;
    int end = 0;

    bool operator==(const SearchMatch &other) const = default;
};

class SearchResults : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Use TextSearch, TableSearch or PdfSearch")
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged FINAL)
    Q_PROPERTY(bool matchCase READ isMatchCase WRITE setMatchCase NOTIFY matchCaseChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY matchesChanged FINAL)
    Q_PROPERTY(bool running READ isRunning NOTIFY runningChanged FINAL)
    Q_PROPERTY(int current READ current NOTIFY currentChanged FINAL)
    Q_PROPERTY(int currentPiece READ currentPiece NOTIFY currentChanged FINAL)
    Q_PROPERTY(int currentStart READ currentStart NOTIFY currentChanged FINAL)
    Q_PROPERTY(int currentEnd READ currentEnd NOTIFY currentChanged FINAL)

public:
    explicit SearchResults(QObject *parent = nullptr);

    QString query() const;
    void setQuery(const QString &query);

    bool isMatchCase() const;
    void setMatchCase(bool matchCase);

    int count() const;
    bool isRunning() const;
    int current() const;
    int currentPiece() const;
    int currentStart() const;
    int currentEnd() const;

    const QList<SearchMatch> &matches() const;
    QList<SearchMatch> matchesIn(int piece) const;
    qsizetype firstEndingAfter(int piece, int position) const;

    Q_INVOKABLE void startFrom(int piece, int position);
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();

Q_SIGNALS:
    void queryChanged();
    void matchCaseChanged();
    void matchesChanged();
    void runningChanged();
    void currentChanged();
    void matchChosen();
    void matchLost();

protected:
    virtual void findMatches() = 0;

    void restart();
    void add(const SearchMatch &match);
    void setRunning(bool running);
    void publish();

private:
    qsizetype firstStartingFrom(int piece, int position) const;
    void choose(qsizetype index);

    QString m_query;
    bool m_matchCase = false;
    bool m_running = false;
    bool m_waiting = false;
    QList<SearchMatch> m_matches;
    int m_current = -1;
    int m_originPiece = 0;
    int m_originPosition = 0;
};
