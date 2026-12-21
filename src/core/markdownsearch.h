#pragma once

#include "markdowndocument.h"
#include "searchresults.h"

#include <QPointer>

class MarkdownSearch : public SearchResults
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(MarkdownDocument *content READ content WRITE setContent NOTIFY contentChanged FINAL)

public:
    explicit MarkdownSearch(QObject *parent = nullptr);

    MarkdownDocument *content() const;
    void setContent(MarkdownDocument *content);

Q_SIGNALS:
    void contentChanged();

protected:
    void findMatches() override;

private:
    QPointer<MarkdownDocument> m_content;
};
