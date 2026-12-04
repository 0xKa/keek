#pragma once

#include "generalsettings.h"
#include "mediasettings.h"

inline void restoreDefaultSettings()
{
    GeneralSettings *general = GeneralSettings::instance();
    general->setWhenClosed(GeneralSettings::defaultWhenClosed);
    general->setStopAfter(GeneralSettings::defaultStopAfter);
    general->setStopAfterUnit(GeneralSettings::defaultStopAfterUnit);
    general->setSelectInDolphin(GeneralSettings::defaultSelectInDolphin);
    MediaSettings *media = MediaSettings::instance();
    media->setAudioMuted(MediaSettings::defaultAudioMuted);
    media->setVideoMuted(MediaSettings::defaultVideoMuted);
}
