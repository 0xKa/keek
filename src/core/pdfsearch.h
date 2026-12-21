#pragma once

#include "searchresults.h"

#include <QFutureWatcher>
#include <QRegularExpression>
#include <QStringList>
#include <QUrl>

#include <memory>

class PdfSearch : public SearchResults
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)

public:
    explicit PdfSearch(QObject *parent = nullptr);
    ~PdfSearch() override;

    QUrl source() const;
    void setSource(const QUrl &source);

Q_SIGNALS:
    void sourceChanged();

protected:
    void findMatches() override;

private:
    void readPages();
    void stopReading();
    void searchPage(int page);
    void pagesRead(int begin, int end);

    QUrl m_source;
    QStringList m_pages;
    QRegularExpression m_expression;
    QRegularExpression m_letterExpression;
    std::unique_ptr<QFutureWatcher<QString>> m_reader;
};
