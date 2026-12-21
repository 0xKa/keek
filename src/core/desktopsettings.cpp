#include "desktopsettings.h"

#include <KConfigGroup>

#include <QGuiApplication>
#include <QStyleHints>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
constexpr auto colorGroup = "Colors:View"_L1;
constexpr QColor breezeNeutral(246, 116, 0);
}

DesktopSettings::DesktopSettings(QObject *parent)
    : QObject(parent)
    , m_config(KSharedConfig::openConfig(u"kdeglobals"_s, KConfig::NoGlobals))
    , m_watcher(KConfigWatcher::create(m_config))
{
    connect(m_watcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == "KDE"_L1 || group.name() == colorGroup) {
            read();
        }
    });
    connect(QGuiApplication::styleHints(), &QStyleHints::mouseDoubleClickIntervalChanged, this, &DesktopSettings::doubleClickIntervalChanged);
    connect(QGuiApplication::styleHints(), &QStyleHints::startDragDistanceChanged, this, &DesktopSettings::dragDistanceChanged);
    connect(QGuiApplication::styleHints(), &QStyleHints::wheelScrollLinesChanged, this, &DesktopSettings::wheelScrollLinesChanged);
    read();
}

double DesktopSettings::animationFactor() const
{
    return m_animationFactor;
}

int DesktopSettings::doubleClickInterval() const
{
    return QGuiApplication::styleHints()->mouseDoubleClickInterval();
}

int DesktopSettings::dragDistance() const
{
    return QGuiApplication::styleHints()->startDragDistance();
}

int DesktopSettings::wheelScrollLines() const
{
    return std::max(1, QGuiApplication::styleHints()->wheelScrollLines());
}

QColor DesktopSettings::matchColor() const
{
    return m_matchColor;
}

void DesktopSettings::read()
{
    m_config->reparseConfiguration();
    const QColor color = m_config->group(colorGroup).readEntry("ForegroundNeutral", breezeNeutral);
    if (color != m_matchColor) {
        m_matchColor = color;
        Q_EMIT matchColorChanged();
    }
    const double factor = std::max(0.0, m_config->group(u"KDE"_s).readEntry("AnimationDurationFactor", 1.0));
    if (qFuzzyCompare(factor + 1.0, m_animationFactor + 1.0)) {
        return;
    }
    m_animationFactor = factor;
    Q_EMIT animationFactorChanged();
}
