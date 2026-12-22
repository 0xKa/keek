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
    Q_PROPERTY(QString password READ password WRITE setPassword NOTIFY passwordChanged FINAL)

public:
    explicit PdfSearch(QObject *parent = nullptr);
    ~PdfSearch() override;

    QUrl source() const;
    void setSource(const QUrl &source);

    QString password() const;
    void setPassword(const QString &password);

Q_SIGNALS:
    void sourceChanged();
    void passwordChanged();

protected:
    void findMatches() override;

private:
    void readPages();
    void stopReading();
    void forgetPages();
    void searchPage(int page);
    void pagesRead(int begin, int end);

    QUrl m_source;
    QString m_password;
    QStringList m_pages;
    QRegularExpression m_expression;
    QRegularExpression m_letterExpression;
    std::unique_ptr<QFutureWatcher<QString>> m_reader;
};
