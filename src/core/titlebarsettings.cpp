#include "titlebarsettings.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QJSEngine>

using namespace Qt::StringLiterals;

namespace
{
KConfigGroup titleBarGroup()
{
    static const KSharedConfig::Ptr config = KSharedConfig::openConfig(u"keekrc"_s, KConfig::SimpleConfig);
    return config->group(u"TitleBar"_s);
}

void write(const char *key, const QVariant &value)
{
    KConfigGroup group = titleBarGroup();
    group.writeEntry(key, value);
    group.sync();
}
}

TitleBarSettings::TitleBarSettings(QObject *parent)
    : QObject(parent)
{
}

QStringList TitleBarSettings::defaultButtonOrder()
{
    return {u"search"_s, u"source"_s, u"copy"_s, u"pin"_s, u"close"_s};
}

QStringList TitleBarSettings::completeOrder(const QStringList &names)
{
    const QStringList known = defaultButtonOrder();
    QStringList order;
    for (const QString &name : names) {
        if (known.contains(name) && !order.contains(name)) {
            order.append(name);
        }
    }
    qsizetype next = 0;
    for (const QString &name : known) {
        if (!order.contains(name)) {
            order.insert(next, name);
        }
        next = order.indexOf(name) + 1;
    }
    return order;
}

QStringList TitleBarSettings::knownButtons(const QStringList &names)
{
    QStringList known = defaultButtonOrder();
    known.removeIf([&names](const QString &name) {
        return !names.contains(name);
    });
    return known;
}

QStringList TitleBarSettings::withButton(QStringList hidden, const QString &name, bool shown)
{
    hidden.removeAll(name);
    if (!shown) {
        hidden.append(name);
    }
    return hidden;
}

TitleBarSettings *TitleBarSettings::instance()
{
    static TitleBarSettings settings;
    return &settings;
}

TitleBarSettings *TitleBarSettings::create(QQmlEngine *, QJSEngine *)
{
    TitleBarSettings *settings = instance();
    QJSEngine::setObjectOwnership(settings, QJSEngine::CppOwnership);
    return settings;
}

QStringList TitleBarSettings::buttonOrder() const
{
    return completeOrder(titleBarGroup().readEntry("Order", QStringList()));
}

void TitleBarSettings::setButtonOrder(const QStringList &names)
{
    const QStringList order = completeOrder(names);
    if (order == buttonOrder()) {
        return;
    }
    write("Order", order);
    Q_EMIT buttonOrderChanged();
    Q_EMIT changed();
}

QStringList TitleBarSettings::hiddenButtons() const
{
    return knownButtons(titleBarGroup().readEntry("Hidden", QStringList()));
}

void TitleBarSettings::setHiddenButtons(const QStringList &names)
{
    const QStringList hidden = knownButtons(names);
    if (hidden == hiddenButtons()) {
        return;
    }
    write("Hidden", hidden);
    Q_EMIT hiddenButtonsChanged();
    Q_EMIT changed();
}

void TitleBarSettings::setButtonShown(const QString &name, bool shown)
{
    setHiddenButtons(withButton(hiddenButtons(), name, shown));
}

bool TitleBarSettings::showsPosition() const
{
    return titleBarGroup().readEntry("ShowPosition", defaultShowPosition);
}

void TitleBarSettings::setShowPosition(bool show)
{
    if (show == showsPosition()) {
        return;
    }
    write("ShowPosition", show);
    Q_EMIT showPositionChanged();
    Q_EMIT changed();
}
