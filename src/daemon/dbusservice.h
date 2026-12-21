#pragma once

#include "keek_config.h"

#include <QDBusContext>
#include <QObject>
#include <QStringList>

class Controller;

class DBusService : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", KEEK_DBUS_INTERFACE)

public:
    explicit DBusService(Controller *controller, QObject *parent = nullptr);

    bool registerOnBus(QString *error);

public Q_SLOTS:
    void Show(const QStringList &paths, const QString &activationToken);
    void Toggle(const QStringList &paths, const QString &activationToken);
    void Hide();
    void Next();
    void Previous();
    void SetPinned(bool pinned);
    void TogglePinned();
    void SetSource(bool source);
    void ToggleSource();
    void ZoomIn();
    void ZoomOut();
    void SetZoom(int percent);
    void Search(const QString &text, bool matchCase);
    void NextMatch();
    void PreviousMatch();
    void CloseSearch();
    QString State();
    void Screenshot(const QString &file);
    void OpenWindow(const QString &activationToken);
    void ScreenshotWindow(const QString &file);
    void Quit();

private:
    bool rejectEmpty(const QStringList &paths);
    void move(bool forward);
    bool rejectHidden();
    void zoomBy(int steps);

    Controller *m_controller;
};
