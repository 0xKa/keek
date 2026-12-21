#pragma once

#include <QObject>
#include <QStringList>
#include <QtQmlIntegration/qqmlintegration.h>

class QJSEngine;
class QQmlEngine;

class TitleBarSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QStringList buttonOrder READ buttonOrder WRITE setButtonOrder NOTIFY buttonOrderChanged FINAL)
    Q_PROPERTY(QStringList hiddenButtons READ hiddenButtons WRITE setHiddenButtons NOTIFY hiddenButtonsChanged FINAL)
    Q_PROPERTY(bool showPosition READ showsPosition WRITE setShowPosition NOTIFY showPositionChanged FINAL)

public:
    static constexpr bool defaultShowPosition = true;

    static QStringList defaultButtonOrder();
    static QStringList completeOrder(const QStringList &names);
    static QStringList knownButtons(const QStringList &names);
    static QStringList withButton(QStringList hidden, const QString &name, bool shown);

    static TitleBarSettings *instance();
    static TitleBarSettings *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    QStringList buttonOrder() const;
    void setButtonOrder(const QStringList &names);
    QStringList hiddenButtons() const;
    void setHiddenButtons(const QStringList &names);
    Q_INVOKABLE void setButtonShown(const QString &name, bool shown);
    bool showsPosition() const;
    void setShowPosition(bool show);

Q_SIGNALS:
    void buttonOrderChanged();
    void hiddenButtonsChanged();
    void showPositionChanged();
    void changed();

private:
    explicit TitleBarSettings(QObject *parent = nullptr);
};
