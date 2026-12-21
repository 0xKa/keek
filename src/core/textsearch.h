#pragma once

#include "searchresults.h"
#include "textfile.h"

#include <QPointer>

class TextSearch : public SearchResults
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(TextFile *textFile READ textFile WRITE setTextFile NOTIFY textFileChanged FINAL)

public:
    explicit TextSearch(QObject *parent = nullptr);

    TextFile *textFile() const;
    void setTextFile(TextFile *textFile);

Q_SIGNALS:
    void textFileChanged();

protected:
    void findMatches() override;

private:
    QPointer<TextFile> m_file;
};
