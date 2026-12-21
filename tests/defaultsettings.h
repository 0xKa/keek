#pragma once

#include "generalsettings.h"
#include "mediasettings.h"
#include "textsettings.h"
#include "titlebarsettings.h"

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
    TextSettings *text = TextSettings::instance();
    text->setLineNumbers(TextSettings::defaultLineNumbers);
    text->setWrapLines(TextSettings::defaultWrapLines);
    text->setMarkdownView(TextSettings::defaultMarkdownView);
    TitleBarSettings *titleBar = TitleBarSettings::instance();
    titleBar->setButtonOrder(TitleBarSettings::defaultButtonOrder());
    titleBar->setHiddenButtons({});
    titleBar->setShowPosition(TitleBarSettings::defaultShowPosition);
}
