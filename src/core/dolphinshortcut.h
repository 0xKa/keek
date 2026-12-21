#pragma once

#include <QObject>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

#include <functional>

class DolphinShortcut : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool known READ isKnown NOTIFY changed FINAL)
    Q_PROPERTY(bool bound READ isBound NOTIFY changed FINAL)
    Q_PROPERTY(bool busy READ isBusy NOTIFY changed FINAL)
    Q_PROPERTY(Notice notice READ notice NOTIFY changed FINAL)

public:
    enum class Notice {
        None,
        Offer,
        DolphinOpen,
        Ready,
        Failed,
    };
    Q_ENUM(Notice)

    explicit DolphinShortcut(QObject *parent = nullptr);

    bool isKnown() const;
    bool isBound() const;
    bool isBusy() const;
    Notice notice() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void bind();
    Q_INVOKABLE void unbind();
    Q_INVOKABLE void retry();
    Q_INVOKABLE void dismiss();

Q_SIGNALS:
    void changed();

private:
    void run(const QString &command, const std::function<void(int exitCode, const QString &output)> &finished);
    void change(const QString &command);
    void readStatus();

    QString m_script;
    QString m_lastChange;
    Notice m_notice = Notice::None;
    bool m_known = false;
    bool m_bound = false;
    bool m_busy = false;
};
