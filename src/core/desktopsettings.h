#pragma once

#include <KConfigWatcher>

#include <QObject>
#include <QtQmlIntegration/qqmlintegration.h>

class DesktopSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(double animationFactor READ animationFactor NOTIFY animationFactorChanged FINAL)
    Q_PROPERTY(int doubleClickInterval READ doubleClickInterval NOTIFY doubleClickIntervalChanged FINAL)
    Q_PROPERTY(int dragDistance READ dragDistance NOTIFY dragDistanceChanged FINAL)

public:
    explicit DesktopSettings(QObject *parent = nullptr);

    double animationFactor() const;
    int doubleClickInterval() const;
    int dragDistance() const;

Q_SIGNALS:
    void animationFactorChanged();
    void doubleClickIntervalChanged();
    void dragDistanceChanged();

private:
    void read();

    KSharedConfig::Ptr m_config;
    KConfigWatcher::Ptr m_watcher;
    double m_animationFactor = 1.0;
};
