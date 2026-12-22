#include "controller.h"

#include "dolphinselection.h"
#include "folderlisting.h"
#include "generalsettings.h"
#include "logging.h"
#include "mainwindow.h"
#include "markdowndocument.h"
#include "memory.h"
#include "popupwindow.h"
#include "textsettings.h"

#include <KIO/OpenUrlJob>

#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
constexpr std::chrono::seconds releaseDelay(2);
constexpr std::chrono::seconds startupGrace(5);
constexpr std::chrono::milliseconds heldPreviewDelay(150);

bool isTooLargeToFormat(const Renderer &renderer, const QFileInfo &file)
{
    return renderer.id == "markdown"_L1 && file.size() > MarkdownDocument::maxBytes;
}

bool isAllowedExternalUrl(const QUrl &url)
{
    if (!url.isValid()) {
        return false;
    }
    const QString scheme = url.scheme().toLower();
    return scheme == "http"_L1 || scheme == "https"_L1 || scheme == "mailto"_L1;
}

void openUrlWithDefaultApplication(const QUrl &url, const QString &activationToken, QObject *context, std::function<void()> finished)
{
    auto *job = new KIO::OpenUrlJob(url);
    job->setStartupId(activationToken.toUtf8());
    job->setRunExecutables(false);
    QObject::connect(job, &KJob::result, job, [job, url] {
        if (job->error()) {
            qCWarning(lcKeek).noquote() << "could not open" << url.toString() << ":" << job->errorString();
        }
    });
    QObject::connect(job, &KJob::finished, context, std::move(finished));
    job->start();
}

void openWithDefaultApplication(const QString &file, const QString &activationToken, QObject *context, std::function<void()> finished)
{
    openUrlWithDefaultApplication(QUrl::fromLocalFile(file), activationToken, context, std::move(finished));
}
}

Controller::Controller(QObject *parent)
    : QObject(parent)
    , m_renderer(&m_registry.fallback())
    , m_opener([this](const QString &file, const QString &activationToken) {
        ++m_openingFiles;
        openWithDefaultApplication(file, activationToken, this, [this] {
            --m_openingFiles;
            updateIdleTimer();
        });
    })
    , m_urlOpener([this](const QUrl &url, const QString &activationToken) {
        ++m_openingFiles;
        openUrlWithDefaultApplication(url, activationToken, this, [this] {
            --m_openingFiles;
            updateIdleTimer();
        });
    })
    , m_selector([this](const QString &file) {
        DolphinSelection::select(file, this);
    })
    , m_window(std::make_unique<PopupWindow>(this))
{
    m_idleTimer.setSingleShot(true);
    connect(&m_idleTimer, &QTimer::timeout, this, &Controller::idleTimeout);
    connect(GeneralSettings::instance(), &GeneralSettings::changed, this, &Controller::updateIdleTimer);
    connect(TextSettings::instance(), &TextSettings::markdownViewChanged, this, &Controller::applyMarkdownViewSetting);
    m_previewTimer.setSingleShot(true);
    m_previewTimer.setInterval(heldPreviewDelay);
    connect(&m_previewTimer, &QTimer::timeout, this, &Controller::previewMovedTo);
    m_releaseTimer.setSingleShot(true);
    m_releaseTimer.setInterval(releaseDelay);
    connect(&m_releaseTimer, &QTimer::timeout, this, &releaseFreedMemory);
    connect(m_window.get(), &PopupWindow::visibleChanged, this, [this] {
        if (m_window->isVisible()) {
            m_releaseTimer.stop();
        } else {
            setShowing(false);
            setPinned(false);
            m_passwords.clear();
            forgetSourceChoices();
            clearHistory();
            m_releaseTimer.start();
        }
        updateIdleTimer();
    });
    connect(m_window.get(), &PopupWindow::focusLost, this, [this] {
        QMetaObject::invokeMethod(
            this,
            [this, generation = m_popupGeneration] {
                popupLostFocus(generation);
            },
            Qt::QueuedConnection);
    });
    m_window->load();
    updateIdleTimer();
    if (m_idleTimer.isActive() && m_idleTimer.intervalAsDuration() < startupGrace) {
        m_idleTimer.start(startupGrace);
    }
}

Controller::~Controller() = default;

bool Controller::isReady() const
{
    return m_window->isReady();
}

PopupWindow *Controller::window() const
{
    return m_window.get();
}

MainWindow *Controller::mainWindow() const
{
    return m_mainWindow.get();
}

QString Controller::currentFile() const
{
    return m_files.value(m_index);
}

QString Controller::currentFileName() const
{
    return QFileInfo(currentFile()).fileName();
}

QString Controller::currentFileDisplayPath() const
{
    const QString file = currentFile();
    const QString home = QDir::homePath();
    if (file.startsWith(home + u'/')) {
        return u'~' + file.mid(home.size());
    }
    return file;
}

int Controller::index() const
{
    return m_files.isEmpty() ? -1 : int(m_index);
}

int Controller::count() const
{
    return int(m_files.size());
}

QUrl Controller::previewUrl() const
{
    return m_previewFile.isEmpty() ? QUrl() : QUrl::fromLocalFile(m_previewFile);
}

QString Controller::fileError() const
{
    return m_fileError;
}

QString Controller::notice() const
{
    return m_notice;
}

QString Controller::fragment() const
{
    return m_fragment;
}

QString Controller::rendererComponent() const
{
    return m_renderer->component;
}

bool Controller::isShowing() const
{
    return m_showing;
}

bool Controller::isPinned() const
{
    return m_pinned;
}

void Controller::setPinned(bool pinned)
{
    if (m_pinned == pinned || (pinned && !m_window->isVisible())) {
        return;
    }
    m_pinned = pinned;
    qCInfo(lcKeek) << (pinned ? "pin" : "unpin");
    Q_EMIT pinnedChanged();
}

bool Controller::prefersSource() const
{
    if (!m_formatted) {
        return false;
    }
    const bool usual = m_formatted->id == "markdown"_L1 && TextSettings::instance()->markdownView() == TextSettings::MarkdownView::Source;
    return m_sourceChoices.value(m_formatted->id, usual);
}

void Controller::forgetSourceChoices()
{
    const bool wasShowingSource = isShowingSource();
    m_sourceChoices.clear();
    if (isShowingSource() != wasShowingSource) {
        Q_EMIT showingSourceChanged();
    }
}

void Controller::applyMarkdownViewSetting()
{
    if (!m_window->isVisible() || !m_formatted || m_formatted->id != "markdown"_L1 || m_sourceChoices.contains(m_formatted->id)) {
        return;
    }
    const bool source = prefersSource();
    const Renderer &wanted = source ? m_registry.named(u"text") : *m_formatted;
    if (m_renderer == &wanted) {
        return;
    }
    m_notice.clear();
    m_renderer = &wanted;
    Q_EMIT showingSourceChanged();
    Q_EMIT previewChanged();
}

bool Controller::canShowSource() const
{
    return m_formatted != nullptr;
}

bool Controller::isShowingSource() const
{
    return prefersSource();
}

void Controller::setShowingSource(bool source)
{
    if (!m_window->isVisible() || !m_formatted) {
        return;
    }
    setSource(source);
}

bool Controller::setSource(bool source, QString *error)
{
    if (!m_window->isVisible()) {
        return fail(u"The popup is not visible"_s, error);
    }
    if (!m_formatted) {
        return fail(u"This preview has no source view"_s, error);
    }
    if (prefersSource() == source) {
        m_sourceChoices.insert(m_formatted->id, source);
        return true;
    }
    m_sourceChoices.insert(m_formatted->id, source);
    m_notice.clear();
    m_renderer = source ? &m_registry.named(u"text") : m_formatted;
    qCInfo(lcKeek).noquote() << (source ? "source" : "formatted") << currentFile();
    Q_EMIT showingSourceChanged();
    Q_EMIT previewChanged();
    return true;
}

bool Controller::toggleSource(QString *error)
{
    return setSource(!prefersSource(), error);
}

bool Controller::canGoBack() const
{
    return !m_backHistory.isEmpty();
}

bool Controller::canGoForward() const
{
    return !m_forwardHistory.isEmpty();
}

void Controller::clearHistory()
{
    const bool hadHistory = !m_backHistory.isEmpty() || !m_forwardHistory.isEmpty();
    m_backHistory.clear();
    m_forwardHistory.clear();
    m_fragment.clear();
    if (hadHistory) {
        Q_EMIT historyChanged();
    }
}

void Controller::setShowing(bool showing)
{
    if (m_showing == showing) {
        return;
    }
    m_showing = showing;
    Q_EMIT showingChanged();
}

void Controller::show(const QStringList &paths, const QString &activationToken)
{
    if (paths.isEmpty()) {
        return;
    }

    const bool follow = m_pinned && m_window->isVisible();
    ++m_popupGeneration;
    clearHistory();
    m_requested = paths;
    m_files = paths.size() == 1 ? browsableSiblings(paths.constFirst()) : paths;
    m_index = std::max<qsizetype>(0, m_files.indexOf(paths.constFirst()));
    m_hadActivationToken = !activationToken.isEmpty();
    m_lastError.clear();
    Q_EMIT positionChanged();
    selectCurrent();
    setShowing(true);

    m_releaseTimer.stop();
    m_window->show(activationToken, follow ? PopupWindow::Focus::Keep : PopupWindow::Focus::Take);
    qCInfo(lcKeek).noquote() << (follow ? "follow" : "show") << currentFile() << "renderer" << m_renderer->id;
}

void Controller::selectCurrent()
{
    const bool wasShowingSource = isShowingSource();
    m_previewTimer.stop();
    m_previewFile = currentFile();
    m_fileError.clear();
    m_notice.clear();
    m_formatted = nullptr;
    const QFileInfo info(m_previewFile);
    if (!info.exists()) {
        m_renderer = &m_registry.fallback();
        m_mimeType = QMimeType();
        m_fileError = tr("This file does not exist. It may have been moved or deleted.");
    } else {
        const RendererRegistry::Match match = m_registry.select(m_previewFile);
        m_mimeType = match.mimeType;
        if (info.isReadable()) {
            if (match.renderer->id == "markdown"_L1 || match.renderer->id == "table"_L1) {
                if (isTooLargeToFormat(*match.renderer, info)) {
                    m_renderer = &m_registry.named(u"text");
                } else {
                    m_formatted = match.renderer;
                    m_renderer = prefersSource() ? &m_registry.named(u"text") : match.renderer;
                }
            } else {
                m_renderer = match.renderer;
            }
        } else {
            m_renderer = &m_registry.fallback();
            m_fileError = info.isDir() ? tr("You do not have permission to open this folder.") : tr("You do not have permission to read this file.");
        }
    }
    if (isShowingSource() != wasShowingSource) {
        Q_EMIT showingSourceChanged();
    }
    Q_EMIT previewChanged();
}

bool Controller::next()
{
    return move(1);
}

bool Controller::previous()
{
    return move(-1);
}

bool Controller::move(int step, bool held)
{
    const qsizetype target = m_index + step;
    if (!m_window->isVisible() || target < 0 || target >= m_files.size()) {
        return false;
    }
    m_index = target;
    m_fragment.clear();
    m_lastError.clear();
    Q_EMIT positionChanged();
    if (held) {
        m_previewTimer.start();
        return true;
    }
    previewMovedTo();
    return true;
}

void Controller::settle()
{
    if (m_previewTimer.isActive()) {
        previewMovedTo();
    }
}

void Controller::previewMovedTo()
{
    selectCurrent();
    qCInfo(lcKeek).noquote() << "move to" << currentFile() << "renderer" << m_renderer->id;
}

void Controller::openCurrentFile()
{
    if (!m_window->isVisible() || m_files.isEmpty()) {
        return;
    }
    const QString file = currentFile();
    m_window->requestActivationToken([this, file](const QString &token) {
        qCInfo(lcKeek).noquote() << "open" << file;
        m_opener(file, token);
        closePopup();
    });
}

void Controller::openUrl(const QUrl &url)
{
    if (!m_window->isVisible() || !isAllowedExternalUrl(url)) {
        return;
    }
    m_window->requestActivationToken([this, url](const QString &token) {
        qCInfo(lcKeek).noquote() << "open" << url.toString();
        m_urlOpener(url, token);
        if (!m_pinned) {
            closePopup();
        }
    });
}

bool Controller::followMarkdownLink(const QString &path, const QString &fragment)
{
    if (!m_window->isVisible() || path.isEmpty()) {
        return false;
    }
    const QString clean = QDir::cleanPath(path);
    const QFileInfo info(clean);
    if (!info.isFile() || m_registry.select(clean).renderer->id != "markdown"_L1) {
        return false;
    }
    m_backHistory.append({m_files, m_index, m_fragment});
    m_forwardHistory.clear();
    m_fragment = fragment;
    m_lastError.clear();
    const qsizetype existing = m_files.indexOf(clean);
    if (existing >= 0) {
        m_index = existing;
    } else {
        m_files = browsableSiblings(clean);
        m_index = std::max<qsizetype>(0, m_files.indexOf(clean));
    }
    Q_EMIT positionChanged();
    Q_EMIT historyChanged();
    selectCurrent();
    qCInfo(lcKeek).noquote() << "follow link" << currentFile() << "renderer" << m_renderer->id;
    return true;
}

bool Controller::goBack()
{
    if (!m_window->isVisible() || m_backHistory.isEmpty()) {
        return false;
    }
    m_forwardHistory.append({m_files, m_index, m_fragment});
    const HistoryEntry entry = m_backHistory.takeLast();
    m_files = entry.files;
    m_index = entry.index;
    m_fragment = entry.fragment;
    m_lastError.clear();
    Q_EMIT positionChanged();
    Q_EMIT historyChanged();
    selectCurrent();
    qCInfo(lcKeek).noquote() << "back" << currentFile() << "renderer" << m_renderer->id;
    return true;
}

bool Controller::goForward()
{
    if (!m_window->isVisible() || m_forwardHistory.isEmpty()) {
        return false;
    }
    m_backHistory.append({m_files, m_index, m_fragment});
    const HistoryEntry entry = m_forwardHistory.takeLast();
    m_files = entry.files;
    m_index = entry.index;
    m_fragment = entry.fragment;
    m_lastError.clear();
    Q_EMIT positionChanged();
    Q_EMIT historyChanged();
    selectCurrent();
    qCInfo(lcKeek).noquote() << "forward" << currentFile() << "renderer" << m_renderer->id;
    return true;
}

bool Controller::copy(const QString &text)
{
    if (!m_window->isVisible() || text.isEmpty()) {
        return false;
    }
    QGuiApplication::clipboard()->setText(text);
    qCInfo(lcKeek) << "copy" << text.size() << "characters";
    return true;
}

void Controller::useFallback(const QString &reason)
{
    if (m_renderer == &m_registry.fallback()) {
        return;
    }
    qCInfo(lcKeek).noquote() << "renderer" << m_renderer->id << "could not show" << m_previewFile << "- using" << m_registry.fallback().id;
    m_renderer = &m_registry.fallback();
    m_notice = reason;
    Q_EMIT previewChanged();
}

void Controller::setFileOpener(FileOpener opener)
{
    m_opener = std::move(opener);
}

void Controller::setUrlOpener(UrlOpener opener)
{
    m_urlOpener = std::move(opener);
}

void Controller::setDolphinSelector(DolphinSelector selector)
{
    m_selector = std::move(selector);
}

void Controller::toggle(const QStringList &paths, const QString &activationToken)
{
    if (m_window->isVisible() && !paths.isEmpty() && QDir::cleanPath(paths.first()) == QDir::cleanPath(currentFile())) {
        hide();
        return;
    }
    show(paths, activationToken);
}

void Controller::hide()
{
    if (!m_window->isVisible()) {
        return;
    }
    const bool select = movedAwayFromRequest() && GeneralSettings::instance()->selectsInDolphin();
    closePopup();
    if (select) {
        m_selector(currentFile());
    }
}

bool Controller::movedAwayFromRequest() const
{
    return m_requested.size() == 1 && !m_files.isEmpty() && QDir::cleanPath(currentFile()) != QDir::cleanPath(m_requested.constFirst());
}

QString Controller::keptPassword(const QUrl &file) const
{
    return m_passwords.value(file);
}

void Controller::keepPassword(const QUrl &file, const QString &password)
{
    m_passwords.insert(file, password);
}

void Controller::closePopup()
{
    if (!m_window->isVisible()) {
        return;
    }
    ++m_popupGeneration;
    m_previewTimer.stop();
    m_window->hide();
    setShowing(false);
    setPinned(false);
    forgetSourceChoices();
    clearHistory();
    qCInfo(lcKeek) << "hide";
}

void Controller::popupLostFocus(quint64 generation)
{
    if (generation != m_popupGeneration || !m_window->isVisible() || m_window->isActive() || m_pinned) {
        return;
    }
    qCInfo(lcKeek) << "lost focus";
    closePopup();
}

bool Controller::canZoom(QString *error)
{
    if (!m_window->isVisible()) {
        return fail(u"The popup is not visible"_s, error);
    }
    if (m_window->zoomPercent() == 0) {
        return fail(u"This preview cannot be zoomed"_s, error);
    }
    return true;
}

bool Controller::zoomBy(int steps, QString *error)
{
    if (!canZoom(error)) {
        return false;
    }
    m_window->zoomBy(steps);
    return true;
}

bool Controller::zoomTo(int percent, QString *error)
{
    if (!canZoom(error)) {
        return false;
    }
    m_window->zoomTo(percent);
    return true;
}

bool Controller::search(const QString &text, bool matchCase, QString *error)
{
    if (!m_window->isVisible()) {
        return fail(u"The popup is not visible"_s, error);
    }
    if (!m_window->isSearchable()) {
        return fail(u"This preview cannot be searched"_s, error);
    }
    m_window->searchFor(text, matchCase);
    return true;
}

bool Controller::isSearching(QString *error)
{
    if (!m_window->isVisible()) {
        return fail(u"The popup is not visible"_s, error);
    }
    if (!m_window->isSearching()) {
        return fail(u"No search is open"_s, error);
    }
    return true;
}

bool Controller::nextMatch(QString *error)
{
    if (!isSearching(error)) {
        return false;
    }
    m_window->nextMatch();
    return true;
}

bool Controller::previousMatch(QString *error)
{
    if (!isSearching(error)) {
        return false;
    }
    m_window->previousMatch();
    return true;
}

bool Controller::closeSearch(QString *error)
{
    if (!isSearching(error)) {
        return false;
    }
    m_window->closeSearch();
    return true;
}

bool Controller::screenshot(const QString &file, QString *error)
{
    if (!m_window->isVisible()) {
        return fail(u"The popup is not visible"_s, error);
    }
    return saveScreenshot(m_window->grab(), u"popup"_s, file, error);
}

bool Controller::screenshotWindow(const QString &file, QString *error)
{
    if (!m_mainWindow || !m_mainWindow->isVisible()) {
        return fail(u"The Keek window is not open"_s, error);
    }
    return saveScreenshot(m_mainWindow->grab(), u"window"_s, file, error);
}

bool Controller::saveScreenshot(const QImage &image, const QString &what, const QString &file, QString *error)
{
    if (image.isNull()) {
        return fail(u"Could not grab the %1"_s.arg(what), error);
    }
    if (!image.save(file)) {
        return fail(u"Could not write %1"_s.arg(file), error);
    }
    return true;
}

bool Controller::fail(const QString &problem, QString *error)
{
    m_lastError = problem;
    if (error) {
        *error = problem;
    }
    qCWarning(lcKeek).noquote() << problem;
    return false;
}

void Controller::openTitleBarSettings()
{
    m_window->requestActivationToken([this](const QString &token) {
        if (openWindow(token)) {
            m_mainWindow->showTitleBarSettings();
        }
    });
}

bool Controller::openWindow(const QString &activationToken, QString *error)
{
    if (!m_mainWindow) {
        auto window = std::make_unique<MainWindow>();
        if (!window->load()) {
            return fail(u"The Keek window could not be loaded"_s, error);
        }
        connect(window.get(), &MainWindow::closed, this, [this] {
            QMetaObject::invokeMethod(this, &Controller::mainWindowClosed, Qt::QueuedConnection);
        });
        m_mainWindow = std::move(window);
    }
    m_lastError.clear();
    m_mainWindow->show(activationToken);
    updateIdleTimer();
    qCInfo(lcKeek) << "open window";
    return true;
}

void Controller::mainWindowClosed()
{
    if (!m_mainWindow || m_mainWindow->isVisible()) {
        return;
    }
    m_mainWindow.reset();
    releaseFreedMemory();
    qCInfo(lcKeek) << "close window";
    updateIdleTimer();
}

void Controller::setIdleInterval(std::chrono::milliseconds interval)
{
    m_idleInterval = interval;
    m_releaseTimer.setInterval(interval);
    updateIdleTimer();
}

void Controller::updateIdleTimer()
{
    m_idleTimer.stop();
    if (!canStop()) {
        return;
    }
    if (m_idleInterval) {
        m_idleTimer.setInterval(*m_idleInterval);
    } else {
        m_idleTimer.setInterval(GeneralSettings::instance()->stopDelay());
    }
    m_idleTimer.start();
}

bool Controller::canStop() const
{
    return GeneralSettings::instance()->whenClosed() == GeneralSettings::WhenClosed::Stop && !m_window->isVisible() && !m_mainWindow && m_openingFiles == 0;
}

void Controller::idleTimeout()
{
    if (!canStop()) {
        return;
    }
    qCInfo(lcKeek) << "stopping after being idle";
    Q_EMIT stopRequested();
}

QString Controller::status() const
{
    if (!m_window->isVisible()) {
        return u"hidden"_s;
    }
    if (m_previewTimer.isActive()) {
        return u"loading"_s;
    }
    if (!m_fileError.isEmpty() || !m_window->contentError().isEmpty()) {
        return u"error"_s;
    }
    return m_window->isContentReady() ? u"ready"_s : u"loading"_s;
}

QJsonObject Controller::state() const
{
    const QSize size = m_window->size();
    const bool hasFile = !m_files.isEmpty();
    const int zoom = m_window->isVisible() ? m_window->zoomPercent() : 0;

    const QJsonObject animation = m_window->isVisible() ? m_window->animationState() : QJsonObject();
    const QJsonObject search = m_window->isVisible() ? m_window->searchState() : QJsonObject();

    QString error = m_lastError;
    if (error.isEmpty() && m_window->isVisible()) {
        error = m_fileError.isEmpty() ? m_window->contentError() : m_fileError;
    }

    return {
        {u"visible"_s, m_window->isVisible()},
        {u"active"_s, m_window->isActive()},
        {u"pinned"_s, m_pinned},
        {u"resized"_s, m_window->isSizedByUser()},
        {u"status"_s, status()},
        {u"locked"_s, m_window->isVisible() && m_window->isLocked()},
        {u"file"_s, hasFile ? QJsonValue(currentFile()) : QJsonValue()},
        {u"files"_s, QJsonArray::fromStringList(m_requested)},
        {u"index"_s, hasFile ? QJsonValue(m_index) : QJsonValue()},
        {u"count"_s, m_files.size()},
        {u"renderer"_s, hasFile ? QJsonValue(m_renderer->id) : QJsonValue()},
        {u"mimeType"_s, m_mimeType.isValid() ? QJsonValue(m_mimeType.name()) : QJsonValue()},
        {u"notice"_s, m_notice.isEmpty() ? QJsonValue() : QJsonValue(m_notice)},
        {u"source"_s, m_window->isVisible() && m_formatted ? QJsonValue(prefersSource()) : QJsonValue()},
        {u"zoom"_s, zoom > 0 ? QJsonValue(zoom) : QJsonValue()},
        {u"animation"_s, animation.isEmpty() ? QJsonValue() : QJsonValue(animation)},
        {u"search"_s, search.isEmpty() ? QJsonValue() : QJsonValue(search)},
        {u"width"_s, size.width()},
        {u"height"_s, size.height()},
        {u"activationToken"_s, m_hadActivationToken},
        {u"window"_s, m_mainWindow != nullptr && m_mainWindow->isVisible()},
        {u"lastError"_s, error.isEmpty() ? QJsonValue() : QJsonValue(error)},
    };
}
