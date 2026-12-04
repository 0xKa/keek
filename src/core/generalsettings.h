#pragma once

#include <QObject>
#include <QtQmlIntegration/qqmlintegration.h>

#include <chrono>

class QJSEngine;
class QQmlEngine;

class GeneralSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(WhenClosed whenClosed READ whenClosed WRITE setWhenClosed NOTIFY whenClosedChanged FINAL)
    Q_PROPERTY(int stopAfter READ stopAfter WRITE setStopAfter NOTIFY stopAfterChanged FINAL)
    Q_PROPERTY(Unit stopAfterUnit READ stopAfterUnit WRITE setStopAfterUnit NOTIFY stopAfterUnitChanged FINAL)
    Q_PROPERTY(int maximumStopAfter READ maximumStopAfter CONSTANT FINAL)
    Q_PROPERTY(bool selectInDolphin READ selectsInDolphin WRITE setSelectInDolphin NOTIFY selectInDolphinChanged FINAL)

public:
    enum class WhenClosed {
        KeepReady,
        Stop,
    };
    Q_ENUM(WhenClosed)

    enum class Unit {
        Seconds,
        Minutes,
    };
    Q_ENUM(Unit)

    static constexpr WhenClosed defaultWhenClosed = WhenClosed::KeepReady;
    static constexpr int defaultStopAfter = 10;
    static constexpr Unit defaultStopAfterUnit = Unit::Minutes;
    static constexpr bool defaultSelectInDolphin = true;

    static GeneralSettings *instance();
    static GeneralSettings *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    WhenClosed whenClosed() const;
    void setWhenClosed(WhenClosed whenClosed);
    int stopAfter() const;
    void setStopAfter(int count);
    Unit stopAfterUnit() const;
    void setStopAfterUnit(Unit unit);
    int maximumStopAfter() const;
    std::chrono::seconds stopDelay() const;
    bool selectsInDolphin() const;
    void setSelectInDolphin(bool select);

Q_SIGNALS:
    void whenClosedChanged();
    void stopAfterChanged();
    void stopAfterUnitChanged();
    void selectInDolphinChanged();
    void changed();

private:
    explicit GeneralSettings(QObject *parent = nullptr);
};
