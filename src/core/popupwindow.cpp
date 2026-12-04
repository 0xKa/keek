#include "popupwindow.h"

#include "logging.h"

#include <KWaylandExtras>
#include <KWindowSystem>

#include <QFuture>
#include <QIcon>
#include <QMetaMethod>

#include <QQmlError>
#include <QQuickItem>
#include <QQuickView>
#include <QScreen>
#include <QStandardPaths>

#include <chrono>
#include <utility>

using namespace Qt::StringLiterals;

namespace
{
constexpr QSize fallbackAvailableSize(1280, 800);
constexpr double screenShare = 0.85;
constexpr int maximumCorrections = 3;
constexpr std::chrono::milliseconds maximumSizeWait(150);
constexpr qsizetype rememberedOwnSizes = 8;

void ensureIconTheme()
{
    if (!QIcon::themeName().isEmpty()) {
        return;
    }
    QIcon::setThemeSearchPaths(QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"icons"_s, QStandardPaths::LocateDirectory));
    QIcon::setThemeName(u"breeze"_s);
}

void polishTree(QQuickItem *item)
{
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children) {
        polishTree(child);
    }
    item->ensurePolished();
}
}

PopupWindow::PopupWindow(QObject *controller, QObject *parent)
    : QObject(parent)
    , m_controller(controller)
{
    ensureIconTheme();
    m_sizeWait.setSingleShot(true);
    m_sizeWait.setInterval(maximumSizeWait);
    connect(&m_sizeWait, &QTimer::timeout, this, &PopupWindow::present);
}

PopupWindow::~PopupWindow() = default;

void PopupWindow::load()
{
    if (m_view) {
        return;
    }
    m_drawn = false;
    m_view = std::make_unique<QQuickView>();
    m_view->setTitle(u"Keek"_s);
    m_view->setFlags(Qt::Window | Qt::FramelessWindowHint);
    m_view->setResizeMode(QQuickView::SizeRootObjectToView);
    m_view->setPersistentSceneGraph(false);
    m_view->setPersistentGraphics(false);
    m_view->setInitialProperties({{u"controller"_s, QVariant::fromValue(m_controller)}});
    connect(m_view.get(), &QWindow::visibleChanged, this, &PopupWindow::visibleChanged);
    connect(m_view.get(), &QWindow::activeChanged, this, &PopupWindow::activeChanged);
    connect(m_view.get(), &QWindow::screenChanged, this, &PopupWindow::updateAvailableSize);
    connect(m_view.get(), &QQuickWindow::frameSwapped, this, [this] {
        if (!m_drawn) {
            m_drawn = true;
            QMetaObject::invokeMethod(this, &PopupWindow::contentSizeChanged, Qt::QueuedConnection);
        }
    });
    connect(m_view.get(), &QWindow::widthChanged, this, &PopupWindow::reassertSize, Qt::QueuedConnection);
    connect(m_view.get(), &QWindow::heightChanged, this, &PopupWindow::reassertSize, Qt::QueuedConnection);

    m_view->loadFromModule("Keek", "Popup");

    const QList<QQmlError> errors = m_view->errors();
    for (const QQmlError &error : errors) {
        qCCritical(lcKeek).noquote() << error.toString();
    }

    QQuickItem *root = m_view->rootObject();
    if (!root) {
        return;
    }
    const QMetaObject *meta = root->metaObject();
    const QMetaMethod changed = metaObject()->method(metaObject()->indexOfSlot("contentSizeChanged()"));
    for (const char *name : {"preferredSize", "sized"}) {
        connect(root, meta->property(meta->indexOfProperty(name)).notifySignal(), this, changed, Qt::QueuedConnection);
    }
    connect(root, SIGNAL(moveRequested()), this, SLOT(startMove()));
    connect(root, SIGNAL(resizeRequested(int)), this, SLOT(startResize(int)));
    m_view->setMinimumSize(root->property("minimumSize").toSizeF().toSize());
    updateAvailableSize();
}

void PopupWindow::updateAvailableSize()
{
    QQuickItem *root = m_view ? m_view->rootObject() : nullptr;
    if (!root) {
        return;
    }
    const QScreen *screen = m_view->screen();
    const QSize available = screen ? screen->availableSize() * screenShare : fallbackAvailableSize;
    root->setProperty("availableSize", QSizeF(available));
    contentSizeChanged();
}

QSize PopupWindow::preferredSize() const
{
    const QQuickItem *root = rootItem();
    return root ? root->property("preferredSize").toSizeF().toSize().expandedTo(m_view->minimumSize()) : QSize();
}

bool PopupWindow::isContentSized() const
{
    const QQuickItem *root = rootItem();
    return root && root->property("sized").toBool();
}

void PopupWindow::polishContent()
{
    if (QQuickItem *root = rootItem()) {
        polishTree(root);
    }
}

void PopupWindow::contentSizeChanged()
{
    if (m_showPending) {
        if (isContentSized()) {
            present();
        }
        return;
    }
    m_corrections = 0;
    applyPreferredSize();
}

void PopupWindow::startMove()
{
    if (m_view && !m_view->startSystemMove()) {
        qCInfo(lcKeek) << "the window system did not start a move";
    }
}

void PopupWindow::startResize(int edges)
{
    if (!m_view) {
        return;
    }
    if (!m_view->startSystemResize(Qt::Edges(edges))) {
        qCInfo(lcKeek) << "the window system did not start a resize";
        return;
    }
    m_sizedByUser = true;
}

bool PopupWindow::isSizedByUser() const
{
    return m_sizedByUser;
}

void PopupWindow::reassertSize()
{
    if (!m_view || !m_view->isVisible() || m_sizedByUser) {
        return;
    }
    const QSize size = m_view->size();
    if (m_drawn && !m_ownSizes.isEmpty() && !m_ownSizes.contains(size) && size != preferredSize()) {
        m_sizedByUser = true;
        qCInfo(lcKeek) << "the window system resized the popup to" << size;
        return;
    }
    if (m_corrections >= maximumCorrections || preferredSize() == size) {
        return;
    }
    ++m_corrections;
    applyPreferredSize();
}

void PopupWindow::applyPreferredSize()
{
    QQuickItem *root = rootItem();
    if (!root || m_sizedByUser || (m_view->isVisible() && !m_drawn)) {
        return;
    }
    const QSize preferred = preferredSize();
    rememberOwnSize(m_view->size());
    if (preferred.isEmpty() || preferred == m_view->size()) {
        return;
    }
    rememberOwnSize(preferred);
    m_view->resize(preferred);
    root->setSize(preferred);
}

void PopupWindow::rememberOwnSize(QSize size)
{
    m_ownSizes.removeAll(size);
    m_ownSizes.append(size);
    while (m_ownSizes.size() > rememberedOwnSizes) {
        m_ownSizes.removeFirst();
    }
}

bool PopupWindow::isReady() const
{
    return m_view && m_view->status() == QQuickView::Ready;
}

QQuickWindow *PopupWindow::quickWindow() const
{
    return m_view.get();
}

QQuickItem *PopupWindow::rootItem() const
{
    return m_view ? m_view->rootObject() : nullptr;
}

void PopupWindow::show(const QString &activationToken, Focus focus)
{
    if (!m_view) {
        return;
    }
    m_pendingToken = activationToken;
    m_focus = focus;
    if (m_view->isVisible() || isContentSized()) {
        present();
        return;
    }
    m_showPending = true;
    m_sizeWait.start();
}

void PopupWindow::present()
{
    if (!m_view) {
        return;
    }
    const bool wasVisible = m_view->isVisible();
    m_showPending = false;
    m_sizeWait.stop();
    m_corrections = 0;
    if (!wasVisible) {
        polishContent();
        m_drawn = false;
        m_sizedByUser = false;
        m_hadFocus = false;
        m_ownSizes.clear();
    }
    applyPreferredSize();
    m_view->show();

    const QString token = std::exchange(m_pendingToken, QString());
    if (std::exchange(m_focus, Focus::Take) == Focus::Keep) {
        return;
    }
    if (token.isEmpty()) {
        m_view->requestActivate();
        return;
    }
    KWindowSystem::setCurrentXdgActivationToken(token);
    KWindowSystem::activateWindow(m_view.get());
}

void PopupWindow::activeChanged()
{
    if (m_view->isActive()) {
        m_hadFocus = m_view->isVisible();
        return;
    }
    if (std::exchange(m_hadFocus, false) && m_view->isVisible()) {
        Q_EMIT focusLost();
    }
}

void PopupWindow::hide()
{
    m_showPending = false;
    m_hadFocus = false;
    m_sizedByUser = false;
    m_ownSizes.clear();
    m_sizeWait.stop();
    m_pendingToken.clear();
    m_focus = Focus::Take;
    if (m_view) {
        m_view->hide();
    }
}

void PopupWindow::requestActivationToken(std::function<void(const QString &)> callback)
{
    if (!m_view || !KWindowSystem::isPlatformWayland()) {
        callback({});
        return;
    }
    KWaylandExtras::xdgActivationToken(m_view.get(), QString()).then(this, std::move(callback));
}

bool PopupWindow::isVisible() const
{
    return m_showPending || (m_view && m_view->isVisible());
}

bool PopupWindow::isActive() const
{
    return m_view && m_view->isActive();
}

QSize PopupWindow::size() const
{
    return m_view ? m_view->size() : QSize();
}

QImage PopupWindow::grab()
{
    return m_view ? m_view->grabWindow() : QImage();
}

bool PopupWindow::isContentReady() const
{
    const QQuickItem *root = rootItem();
    return root && root->property("contentReady").toBool();
}

QString PopupWindow::contentError() const
{
    const QQuickItem *root = rootItem();
    return root ? root->property("contentError").toString() : QString();
}
