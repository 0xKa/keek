#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

class DolphinSelection : public QObject
{
    Q_OBJECT

public:
    static DolphinSelection *select(const QString &file, QObject *parent);

Q_SIGNALS:
    void finished(bool selected);

private:
    DolphinSelection(const QString &file, QObject *parent);

    void start();
    void askNext();
    void finish(bool selected);

    QUrl m_url;
    QStringList m_services;
    qsizetype m_next = 0;
};
