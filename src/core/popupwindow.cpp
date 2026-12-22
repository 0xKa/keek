#include "popupwindow.h"

#include "logging.h"

#include <KWaylandExtras>
#include <KWindowShadow>
#include <KWindowSystem>

#include <QColor>
#include <QFuture>
#include <QIcon>
#include <QMetaMethod>

#include <QQmlError>
#include <QQuickItem>
#include <QQuickView>
#include <QScreen>
#include <QStandardPaths>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

using namespace Qt::StringLiterals;

namespace
{
constexpr QSize fallbackAvailableSize(1280, 800);
constexpr double screenShare = 0.85;
constexpr int maximumCorrections = 3;
constexpr std::chrono::milliseconds maximumSizeWait(150);
constexpr qsizetype rememberedOwnSizes = 64;
constexpr int shadowRadius = 28;
constexpr double shadowStrength = 0.45;

void ensureIconTheme()
{
    if (!QIcon::themeName().isEmpty()) {
        return;
    }
    QIcon::setThemeSearchPaths(QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"icons"_s, QStandardPaths::LocateDirectory));
    QIcon::setThemeName(u"breeze"_s);
}

QImage shadowImage()
{
    const int size = 2 * shadowRadius + 1;
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const double dx = std::max(0.0, std::abs(x - shadowRadius) - 0.5);
            const double dy = std::max(0.0, std::abs(y - shadowRadius) - 0.5);
            const double fade = 1.0 - std::min(std::hypot(dx, dy), double(shadowRadius)) / shadowRadius;
            image.setPixelColor(x, y, QColor(0, 0, 0, int(std::lround(255 * shadowStrength * fade * fade))));
        }
    }
    return image;
}

KWindowShadowTile::Ptr shadowTile(const QImage &image, int x, int y, int width, int height)
{
    auto tile = KWindowShadowTile::Ptr::create();
    tile->setImage(image.copy(x, y, width, height));
    return tile;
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
    m_resizeAnimation.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_resizeAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        setWindowSize(value.toSize());
    });
    connect(&m_resizeAnimation, &QVariantAnimation::finished, this, &PopupWindow::resizeAnimationFinished);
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

void PopupWindow::createShadow()
{
    const QImage image = shadowImage();
    const int r = shadowRadius;
    m_shadow = std::make_unique<KWindowShadow>();
    m_shadow->setTopLeftTile(shadowTile(image, 0, 0, r, r));
    m_shadow->setTopTile(shadowTile(image, r, 0, 1, r));
    m_shadow->setTopRightTile(shadowTile(image, r + 1, 0, r, r));
    m_shadow->setLeftTile(shadowTile(image, 0, r, r, 1));
    m_shadow->setRightTile(shadowTile(image, r + 1, r, r, 1));
    m_shadow->setBottomLeftTile(shadowTile(image, 0, r + 1, r, r));
    m_shadow->setBottomTile(shadowTile(image, r, r + 1, 1, r));
    m_shadow->setBottomRightTile(shadowTile(image, r + 1, r + 1, r, r));
    m_shadow->setPadding(QMargins(r, r, r, r));
    m_shadow->setWindow(m_view.get());
}

void PopupWindow::showShadow()
{
    if (!m_shadow) {
        createShadow();
    }
    m_shadow->destroy();
    m_shadow->create();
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
    stopResizeAnimation();
    m_sizedByUser = true;
}

bool PopupWindow::isSizedByUser() const
{
    return m_sizedByUser;
}

void PopupWindow::reassertSize()
{
    if (!m_view || !m_view->isVisible() || m_sizedByUser || m_resizeAnimation.state() == QAbstractAnimation::Running) {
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
    const QSize current = m_view->size();
    const bool animating = m_resizeAnimation.state() == QAbstractAnimation::Running;
    rememberOwnSize(current);
    if (preferred.isEmpty() || preferred == (animating ? m_resizeAnimation.endValue().toSize() : current)) {
        return;
    }
    rememberOwnSize(preferred);
    const int duration = root->property("resizeDuration").toInt();
    if (!m_view->isVisible() || duration <= 0) {
        stopResizeAnimation();
        setWindowSize(preferred);
        return;
    }
    m_resizeAnimation.stop();
    m_resizeAnimation.setDuration(duration);
    m_resizeAnimation.setStartValue(current);
    m_resizeAnimation.setEndValue(preferred);
    root->setProperty("resizeTarget", QSizeF(preferred));
    root->setProperty("resizing", true);
    m_resizeAnimation.start();
}

void PopupWindow::setWindowSize(QSize size)
{
    QQuickItem *root = rootItem();
    if (!root || size == m_view->size()) {
        return;
    }
    rememberOwnSize(size);
    m_view->resize(size);
    root->setSize(size);
}

void PopupWindow::stopResizeAnimation()
{
    m_resizeAnimation.stop();
    if (QQuickItem *root = rootItem()) {
        root->setProperty("resizing", false);
    }
}

void PopupWindow::resizeAnimationFinished()
{
    if (QQuickItem *root = rootItem()) {
        root->setProperty("resizing", false);
    }
    QMetaObject::invokeMethod(this, &PopupWindow::reassertSize, Qt::QueuedConnection);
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
    if (!wasVisible) {
        showShadow();
    }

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
    stopResizeAnimation();
    m_pendingToken.clear();
    m_focus = Focus::Take;
    if (m_shadow) {
        m_shadow->destroy();
    }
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

bool PopupWindow::isLocked() const
{
    const QQuickItem *root = rootItem();
    return root && root->property("locked").toBool();
}

int PopupWindow::zoomPercent() const
{
    const QQuickItem *root = rootItem();
    return root ? root->property("zoomPercent").toInt() : 0;
}

void PopupWindow::zoomBy(int steps)
{
    if (QQuickItem *root = rootItem()) {
        QMetaObject::invokeMethod(root, "zoomBy", Q_ARG(double, steps));
    }
}

void PopupWindow::zoomTo(int percent)
{
    if (QQuickItem *root = rootItem()) {
        QMetaObject::invokeMethod(root, "zoomTo", Q_ARG(double, percent / 100.0));
    }
}

QJsonObject PopupWindow::animationState() const
{
    const QQuickItem *root = rootItem();
    if (!root || !root->property("animated").toBool()) {
        return {};
    }
    return {
        {u"playing"_s, root->property("animationPlaying").toBool()},
        {u"frame"_s, root->property("animationFrame").toInt()},
    };
}

bool PopupWindow::isSearchable() const
{
    const QQuickItem *root = rootItem();
    return root && root->property("searchable").toBool();
}

bool PopupWindow::isSearching() const
{
    const QQuickItem *root = rootItem();
    return root && root->property("searchShown").toBool();
}

QJsonObject PopupWindow::searchState() const
{
    const QQuickItem *root = rootItem();
    if (!root || !isSearching()) {
        return {};
    }
    const int current = root->property("matchIndex").toInt();
    return {
        {u"text"_s, root->property("searchText").toString()},
        {u"matchCase"_s, root->property("searchMatchCase").toBool()},
        {u"count"_s, root->property("matchCount").toInt()},
        {u"current"_s, current >= 0 ? QJsonValue(current) : QJsonValue()},
        {u"running"_s, root->property("searchRunning").toBool()},
    };
}

void PopupWindow::searchFor(const QString &text, bool matchCase)
{
    if (QQuickItem *root = rootItem()) {
        QMetaObject::invokeMethod(root, "searchFor", Q_ARG(QString, text), Q_ARG(bool, matchCase));
    }
}

void PopupWindow::nextMatch()
{
    if (QQuickItem *root = rootItem()) {
        QMetaObject::invokeMethod(root, "nextMatch");
    }
}

void PopupWindow::previousMatch()
{
    if (QQuickItem *root = rootItem()) {
        QMetaObject::invokeMethod(root, "previousMatch");
    }
}

void PopupWindow::closeSearch()
{
    if (QQuickItem *root = rootItem()) {
        QMetaObject::invokeMethod(root, "closeSearch");
    }
}
