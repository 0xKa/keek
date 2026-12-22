#pragma once

#include "rendererregistry.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

#include <chrono>
#include <functional>
#include <memory>
#include <optional>

class MainWindow;
class PopupWindow;

class Controller : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Controller is created by the daemon")
    Q_PROPERTY(QString currentFile READ currentFile NOTIFY positionChanged FINAL)
    Q_PROPERTY(QString currentFileName READ currentFileName NOTIFY positionChanged FINAL)
    Q_PROPERTY(QString currentFileDisplayPath READ currentFileDisplayPath NOTIFY positionChanged FINAL)
    Q_PROPERTY(int index READ index NOTIFY positionChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY positionChanged FINAL)
    Q_PROPERTY(QUrl previewUrl READ previewUrl NOTIFY previewChanged FINAL)
    Q_PROPERTY(QString fileError READ fileError NOTIFY previewChanged FINAL)
    Q_PROPERTY(QString notice READ notice NOTIFY previewChanged FINAL)
    Q_PROPERTY(QString fragment READ fragment NOTIFY previewChanged FINAL)
    Q_PROPERTY(QString rendererComponent READ rendererComponent NOTIFY previewChanged FINAL)
    Q_PROPERTY(bool showing READ isShowing NOTIFY showingChanged FINAL)
    Q_PROPERTY(bool pinned READ isPinned WRITE setPinned NOTIFY pinnedChanged FINAL)
    Q_PROPERTY(bool canShowSource READ canShowSource NOTIFY previewChanged FINAL)
    Q_PROPERTY(bool showingSource READ isShowingSource WRITE setShowingSource NOTIFY showingSourceChanged FINAL)
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY historyChanged FINAL)
    Q_PROPERTY(bool canGoForward READ canGoForward NOTIFY historyChanged FINAL)

public:
    using FileOpener = std::function<void(const QString &file, const QString &activationToken)>;
    using UrlOpener = std::function<void(const QUrl &url, const QString &activationToken)>;
    using DolphinSelector = std::function<void(const QString &file)>;

    explicit Controller(QObject *parent = nullptr);
    ~Controller() override;

    bool isReady() const;
    PopupWindow *window() const;
    MainWindow *mainWindow() const;

    QString currentFile() const;
    QString currentFileName() const;
    QString currentFileDisplayPath() const;
    int index() const;
    int count() const;
    QUrl previewUrl() const;
    QString fileError() const;
    QString notice() const;
    QString fragment() const;
    QString rendererComponent() const;
    bool isShowing() const;
    bool isPinned() const;
    void setPinned(bool pinned);
    bool canShowSource() const;
    bool isShowingSource() const;
    void setShowingSource(bool source);
    bool canGoBack() const;
    bool canGoForward() const;

    void show(const QStringList &paths, const QString &activationToken = {});
    void toggle(const QStringList &paths, const QString &activationToken = {});
    Q_INVOKABLE void hide();
    Q_INVOKABLE bool next();
    Q_INVOKABLE bool previous();
    Q_INVOKABLE bool move(int step, bool held = false);
    Q_INVOKABLE void settle();
    Q_INVOKABLE void openCurrentFile();
    Q_INVOKABLE void openUrl(const QUrl &url);
    Q_INVOKABLE bool followMarkdownLink(const QString &path, const QString &fragment = {});
    Q_INVOKABLE bool goBack();
    Q_INVOKABLE bool goForward();
    Q_INVOKABLE void openTitleBarSettings();
    Q_INVOKABLE bool copy(const QString &text);
    Q_INVOKABLE QString keptPassword(const QUrl &file) const;
    Q_INVOKABLE void keepPassword(const QUrl &file, const QString &password);
    Q_INVOKABLE void useFallback(const QString &reason = {});
    void setFileOpener(FileOpener opener);
    void setUrlOpener(UrlOpener opener);
    void setDolphinSelector(DolphinSelector selector);
    bool zoomBy(int steps, QString *error = nullptr);
    bool zoomTo(int percent, QString *error = nullptr);
    bool setSource(bool source, QString *error = nullptr);
    bool toggleSource(QString *error = nullptr);
    bool search(const QString &text, bool matchCase = false, QString *error = nullptr);
    bool nextMatch(QString *error = nullptr);
    bool previousMatch(QString *error = nullptr);
    bool closeSearch(QString *error = nullptr);
    bool screenshot(const QString &file, QString *error = nullptr);
    bool openWindow(const QString &activationToken = {}, QString *error = nullptr);
    bool screenshotWindow(const QString &file, QString *error = nullptr);
    void setIdleInterval(std::chrono::milliseconds interval);
    QJsonObject state() const;

Q_SIGNALS:
    void positionChanged();
    void previewChanged();
    void showingChanged();
    void pinnedChanged();
    void showingSourceChanged();
    void historyChanged();
    void stopRequested();

private:
    struct HistoryEntry {
        QStringList files;
        qsizetype index = 0;
        QString fragment;
    };

    void clearHistory();
    QString status() const;
    bool saveScreenshot(const QImage &image, const QString &what, const QString &file, QString *error);
    bool canZoom(QString *error);
    bool isSearching(QString *error);
    bool fail(const QString &problem, QString *error);
    void mainWindowClosed();
    void updateIdleTimer();
    bool canStop() const;
    void idleTimeout();
    void setShowing(bool showing);
    void closePopup();
    void popupLostFocus(quint64 generation);
    bool movedAwayFromRequest() const;
    void selectCurrent();
    void previewMovedTo();
    bool prefersSource() const;
    void forgetSourceChoices();
    void applyMarkdownViewSetting();

    RendererRegistry m_registry;
    const Renderer *m_renderer;
    QMimeType m_mimeType;
    QStringList m_requested;
    QStringList m_files;
    qsizetype m_index = 0;
    QString m_previewFile;
    QTimer m_previewTimer;
    FileOpener m_opener;
    UrlOpener m_urlOpener;
    DolphinSelector m_selector;
    QString m_fileError;
    QString m_notice;
    QString m_fragment;
    QString m_lastError;
    QList<HistoryEntry> m_backHistory;
    QList<HistoryEntry> m_forwardHistory;
    bool m_hadActivationToken = false;
    bool m_showing = false;
    bool m_pinned = false;
    const Renderer *m_formatted = nullptr;
    QHash<QString, bool> m_sourceChoices;
    QHash<QUrl, QString> m_passwords;
    quint64 m_popupGeneration = 0;
    int m_openingFiles = 0;
    QTimer m_idleTimer;
    QTimer m_releaseTimer;
    std::optional<std::chrono::milliseconds> m_idleInterval;
    std::unique_ptr<MainWindow> m_mainWindow;
    std::unique_ptr<PopupWindow> m_window;
};
