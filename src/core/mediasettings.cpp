#include "mediasettings.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QJSEngine>

using namespace Qt::StringLiterals;

namespace
{
KConfigGroup mediaGroup()
{
    return KSharedConfig::openConfig(u"keekrc"_s, KConfig::SimpleConfig)->group(u"Media"_s);
}
}

MediaSettings::MediaSettings(QObject *parent)
    : QObject(parent)
{
}

MediaSettings *MediaSettings::instance()
{
    static MediaSettings settings;
    return &settings;
}

MediaSettings *MediaSettings::create(QQmlEngine *, QJSEngine *)
{
    MediaSettings *settings = instance();
    QJSEngine::setObjectOwnership(settings, QJSEngine::CppOwnership);
    return settings;
}

bool MediaSettings::isVideoMuted() const
{
    return mediaGroup().readEntry("VideoMuted", defaultVideoMuted);
}

void MediaSettings::setVideoMuted(bool muted)
{
    if (muted != isVideoMuted()) {
        write("VideoMuted", muted);
        Q_EMIT videoMutedChanged();
        Q_EMIT changed();
    }
}

bool MediaSettings::isAudioMuted() const
{
    return mediaGroup().readEntry("AudioMuted", defaultAudioMuted);
}

void MediaSettings::setAudioMuted(bool muted)
{
    if (muted != isAudioMuted()) {
        write("AudioMuted", muted);
        Q_EMIT audioMutedChanged();
        Q_EMIT changed();
    }
}

bool MediaSettings::autoplay() const
{
    return qEnvironmentVariable("KEEK_AUTOPLAY") != "0"_L1;
}

void MediaSettings::reset()
{
    setVideoMuted(defaultVideoMuted);
    setAudioMuted(defaultAudioMuted);
}

void MediaSettings::write(const char *key, bool value)
{
    KConfigGroup group = mediaGroup();
    group.writeEntry(key, value);
    group.sync();
}
