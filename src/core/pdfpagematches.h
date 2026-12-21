#pragma once

#include "pdfsearch.h"

#include <QFutureWatcher>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QRectF>
#include <QtQmlIntegration/qqmlintegration.h>

#include <memory>

class PdfPageMatches : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(PdfSearch *search READ search WRITE setSearch NOTIFY searchChanged FINAL)
    Q_PROPERTY(int pageIndex READ pageIndex WRITE setPageIndex NOTIFY pageIndexChanged FINAL)
    Q_PROPERTY(QList<QRectF> boxes READ boxes NOTIFY boxesChanged FINAL)

public:
    using MatchBoxes = QList<QList<QRectF>>;

    explicit PdfPageMatches(QObject *parent = nullptr);
    ~PdfPageMatches() override;

    PdfSearch *search() const;
    void setSearch(PdfSearch *search);

    int pageIndex() const;
    void setPageIndex(int index);

    QList<QRectF> boxes() const;

Q_SIGNALS:
    void searchChanged();
    void pageIndexChanged();
    void boxesChanged();

private:
    void refresh();
    void findBoxes();
    void stopFinding();
    void refreshBoxes();

    QPointer<PdfSearch> m_search;
    int m_pageIndex = -1;
    QList<SearchMatch> m_matches;
    MatchBoxes m_found;
    QList<QRectF> m_boxes;
    std::unique_ptr<QFutureWatcher<MatchBoxes>> m_finder;
};
