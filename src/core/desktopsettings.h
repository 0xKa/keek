#pragma once

#include <KConfigWatcher>

#include <QColor>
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
    Q_PROPERTY(int wheelScrollLines READ wheelScrollLines NOTIFY wheelScrollLinesChanged FINAL)
    Q_PROPERTY(QColor matchColor READ matchColor NOTIFY matchColorChanged FINAL)

public:
    explicit DesktopSettings(QObject *parent = nullptr);

    double animationFactor() const;
    int doubleClickInterval() const;
    int dragDistance() const;
    int wheelScrollLines() const;
    QColor matchColor() const;

Q_SIGNALS:
    void animationFactorChanged();
    void doubleClickIntervalChanged();
    void dragDistanceChanged();
    void wheelScrollLinesChanged();
    void matchColorChanged();

private:
    void read();

    KSharedConfig::Ptr m_config;
    KConfigWatcher::Ptr m_watcher;
    double m_animationFactor = 1.0;
    QColor m_matchColor;
};
