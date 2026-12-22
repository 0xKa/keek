#pragma once

#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QSize>
#include <QTimer>
#include <QVariantAnimation>

#include <functional>
#include <memory>

class KWindowShadow;
class QQuickItem;
class QQuickView;
class QQuickWindow;

class PopupWindow : public QObject
{
    Q_OBJECT

public:
    enum class Focus {
        Take,
        Keep,
    };

    explicit PopupWindow(QObject *controller, QObject *parent = nullptr);
    ~PopupWindow() override;

    void load();
    bool isReady() const;
    QQuickWindow *quickWindow() const;

    void show(const QString &activationToken, Focus focus = Focus::Take);
    void hide();
    void requestActivationToken(std::function<void(const QString &)> callback);

    bool isVisible() const;
    bool isActive() const;
    bool isSizedByUser() const;
    QSize size() const;
    QImage grab();

    bool isContentReady() const;
    QString contentError() const;
    bool isLocked() const;
    int zoomPercent() const;
    void zoomBy(int steps);
    void zoomTo(int percent);
    QJsonObject animationState() const;
    bool isSearchable() const;
    bool isSearching() const;
    QJsonObject searchState() const;
    void searchFor(const QString &text, bool matchCase);
    void nextMatch();
    void previousMatch();
    void closeSearch();

Q_SIGNALS:
    void visibleChanged();
    void focusLost();

private Q_SLOTS:
    void contentSizeChanged();
    void startMove();
    void startResize(int edges);

private:
    void present();
    void activeChanged();
    void updateAvailableSize();
    void reassertSize();
    void applyPreferredSize();
    void rememberOwnSize(QSize size);
    void setWindowSize(QSize size);
    void stopResizeAnimation();
    void resizeAnimationFinished();
    QSize preferredSize() const;
    bool isContentSized() const;
    void polishContent();
    void createShadow();
    void showShadow();
    QQuickItem *rootItem() const;

    QObject *m_controller;
    std::unique_ptr<QQuickView> m_view;
    std::unique_ptr<KWindowShadow> m_shadow;
    QTimer m_sizeWait;
    QVariantAnimation m_resizeAnimation;
    QString m_pendingToken;
    bool m_showPending = false;
    Focus m_focus = Focus::Take;
    bool m_drawn = false;
    bool m_hadFocus = false;
    bool m_sizedByUser = false;
    QList<QSize> m_ownSizes;
    int m_corrections = 0;
};
