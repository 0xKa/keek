#include "settingsdraft.h"

#include <algorithm>

SettingsDraft::SettingsDraft(QObject *parent)
    : QObject(parent)
{
    GeneralSettings *general = GeneralSettings::instance();
    MediaSettings *media = MediaSettings::instance();
    TextSettings *text = TextSettings::instance();
    TitleBarSettings *titleBar = TitleBarSettings::instance();

    addEntry(Group::General,
             general,
             &GeneralSettings::whenClosed,
             &GeneralSettings::setWhenClosed,
             &GeneralSettings::whenClosedChanged,
             GeneralSettings::defaultWhenClosed,
             &SettingsDraft::m_whenClosed,
             &SettingsDraft::whenClosedChanged);
    addEntry(Group::General,
             general,
             &GeneralSettings::stopAfter,
             &GeneralSettings::setStopAfter,
             &GeneralSettings::stopAfterChanged,
             GeneralSettings::defaultStopAfter,
             &SettingsDraft::m_stopAfter,
             &SettingsDraft::stopAfterChanged);
    addEntry(Group::General,
             general,
             &GeneralSettings::stopAfterUnit,
             &GeneralSettings::setStopAfterUnit,
             &GeneralSettings::stopAfterUnitChanged,
             GeneralSettings::defaultStopAfterUnit,
             &SettingsDraft::m_stopAfterUnit,
             &SettingsDraft::stopAfterUnitChanged);
    addEntry(Group::General,
             general,
             &GeneralSettings::selectsInDolphin,
             &GeneralSettings::setSelectInDolphin,
             &GeneralSettings::selectInDolphinChanged,
             GeneralSettings::defaultSelectInDolphin,
             &SettingsDraft::m_selectInDolphin,
             &SettingsDraft::selectInDolphinChanged);
    addEntry(Group::TitleBar,
             titleBar,
             &TitleBarSettings::buttonOrder,
             &TitleBarSettings::setButtonOrder,
             &TitleBarSettings::buttonOrderChanged,
             TitleBarSettings::defaultButtonOrder(),
             &SettingsDraft::m_buttonOrder,
             &SettingsDraft::buttonOrderChanged);
    addEntry(Group::TitleBar,
             titleBar,
             &TitleBarSettings::hiddenButtons,
             &TitleBarSettings::setHiddenButtons,
             &TitleBarSettings::hiddenButtonsChanged,
             QStringList(),
             &SettingsDraft::m_hiddenButtons,
             &SettingsDraft::hiddenButtonsChanged);
    addEntry(Group::TitleBar,
             titleBar,
             &TitleBarSettings::showsPosition,
             &TitleBarSettings::setShowPosition,
             &TitleBarSettings::showPositionChanged,
             TitleBarSettings::defaultShowPosition,
             &SettingsDraft::m_showPosition,
             &SettingsDraft::showPositionChanged);
    addEntry(Group::Text,
             text,
             &TextSettings::lineNumbers,
             &TextSettings::setLineNumbers,
             &TextSettings::lineNumbersChanged,
             TextSettings::defaultLineNumbers,
             &SettingsDraft::m_lineNumbers,
             &SettingsDraft::lineNumbersChanged);
    addEntry(Group::Text,
             text,
             &TextSettings::wrapsLines,
             &TextSettings::setWrapLines,
             &TextSettings::wrapLinesChanged,
             TextSettings::defaultWrapLines,
             &SettingsDraft::m_wrapLines,
             &SettingsDraft::wrapLinesChanged);
    addEntry(Group::Text,
             text,
             &TextSettings::markdownView,
             &TextSettings::setMarkdownView,
             &TextSettings::markdownViewChanged,
             TextSettings::defaultMarkdownView,
             &SettingsDraft::m_markdownView,
             &SettingsDraft::markdownViewChanged);
    addEntry(Group::Media,
             media,
             &MediaSettings::isAudioMuted,
             &MediaSettings::setAudioMuted,
             &MediaSettings::audioMutedChanged,
             MediaSettings::defaultAudioMuted,
             &SettingsDraft::m_audioMuted,
             &SettingsDraft::audioMutedChanged);
    addEntry(Group::Media,
             media,
             &MediaSettings::isVideoMuted,
             &MediaSettings::setVideoMuted,
             &MediaSettings::videoMutedChanged,
             MediaSettings::defaultVideoMuted,
             &SettingsDraft::m_videoMuted,
             &SettingsDraft::videoMutedChanged);
    updateState();
}

SettingsDraft::Group SettingsDraft::group() const
{
    return m_group;
}

void SettingsDraft::setGroup(Group group)
{
    if (m_group == group) {
        return;
    }
    m_group = group;
    Q_EMIT groupChanged();
    updateState();
}

GeneralSettings::WhenClosed SettingsDraft::whenClosed() const
{
    return m_whenClosed;
}

void SettingsDraft::setWhenClosed(GeneralSettings::WhenClosed whenClosed)
{
    setField(&SettingsDraft::m_whenClosed, whenClosed, &SettingsDraft::whenClosedChanged);
}

int SettingsDraft::stopAfter() const
{
    return m_stopAfter;
}

void SettingsDraft::setStopAfter(int count)
{
    count = std::clamp(count, 0, GeneralSettings::instance()->maximumStopAfter());
    setField(&SettingsDraft::m_stopAfter, count, &SettingsDraft::stopAfterChanged);
}

GeneralSettings::Unit SettingsDraft::stopAfterUnit() const
{
    return m_stopAfterUnit;
}

void SettingsDraft::setStopAfterUnit(GeneralSettings::Unit unit)
{
    setField(&SettingsDraft::m_stopAfterUnit, unit, &SettingsDraft::stopAfterUnitChanged);
}

bool SettingsDraft::selectsInDolphin() const
{
    return m_selectInDolphin;
}

void SettingsDraft::setSelectInDolphin(bool select)
{
    setField(&SettingsDraft::m_selectInDolphin, select, &SettingsDraft::selectInDolphinChanged);
}

QStringList SettingsDraft::buttonOrder() const
{
    return m_buttonOrder;
}

void SettingsDraft::setButtonOrder(const QStringList &names)
{
    setField(&SettingsDraft::m_buttonOrder, TitleBarSettings::completeOrder(names), &SettingsDraft::buttonOrderChanged);
}

QStringList SettingsDraft::hiddenButtons() const
{
    return m_hiddenButtons;
}

void SettingsDraft::setHiddenButtons(const QStringList &names)
{
    setField(&SettingsDraft::m_hiddenButtons, TitleBarSettings::knownButtons(names), &SettingsDraft::hiddenButtonsChanged);
}

void SettingsDraft::setButtonShown(const QString &name, bool shown)
{
    setHiddenButtons(TitleBarSettings::withButton(m_hiddenButtons, name, shown));
}

bool SettingsDraft::showsPosition() const
{
    return m_showPosition;
}

void SettingsDraft::setShowPosition(bool show)
{
    setField(&SettingsDraft::m_showPosition, show, &SettingsDraft::showPositionChanged);
}

TextSettings::LineNumbers SettingsDraft::lineNumbers() const
{
    return m_lineNumbers;
}

void SettingsDraft::setLineNumbers(TextSettings::LineNumbers lineNumbers)
{
    setField(&SettingsDraft::m_lineNumbers, lineNumbers, &SettingsDraft::lineNumbersChanged);
}

bool SettingsDraft::wrapsLines() const
{
    return m_wrapLines;
}

void SettingsDraft::setWrapLines(bool wrapLines)
{
    setField(&SettingsDraft::m_wrapLines, wrapLines, &SettingsDraft::wrapLinesChanged);
}

TextSettings::MarkdownView SettingsDraft::markdownView() const
{
    return m_markdownView;
}

void SettingsDraft::setMarkdownView(TextSettings::MarkdownView view)
{
    setField(&SettingsDraft::m_markdownView, view, &SettingsDraft::markdownViewChanged);
}

bool SettingsDraft::isAudioMuted() const
{
    return m_audioMuted;
}

void SettingsDraft::setAudioMuted(bool muted)
{
    setField(&SettingsDraft::m_audioMuted, muted, &SettingsDraft::audioMutedChanged);
}

bool SettingsDraft::isVideoMuted() const
{
    return m_videoMuted;
}

void SettingsDraft::setVideoMuted(bool muted)
{
    setField(&SettingsDraft::m_videoMuted, muted, &SettingsDraft::videoMutedChanged);
}

bool SettingsDraft::hasUnapplied() const
{
    return m_unapplied;
}

bool SettingsDraft::isAtDefaults() const
{
    return m_atDefaults;
}

void SettingsDraft::apply()
{
    for (const Entry &entry : m_entries) {
        entry.apply();
    }
    updateState();
}

void SettingsDraft::restoreDefaults()
{
    for (const Entry &entry : m_entries) {
        if (entry.group == m_group) {
            entry.restoreDefault();
        }
    }
}

template<typename Value>
void SettingsDraft::setField(Value SettingsDraft::*field, Value value, void (SettingsDraft::*signal)())
{
    if (this->*field == value) {
        return;
    }
    this->*field = value;
    Q_EMIT(this->*signal)();
    updateState();
}

template<typename Owner, typename Value, typename Argument>
void SettingsDraft::addEntry(Group group,
                             Owner *owner,
                             Value (Owner::*getter)() const,
                             void (Owner::*setter)(Argument),
                             void (Owner::*ownerSignal)(),
                             Value defaultValue,
                             Value SettingsDraft::*field,
                             void (SettingsDraft::*draftSignal)())
{
    this->*field = (owner->*getter)();
    connect(owner, ownerSignal, this, [this, owner, getter, field, draftSignal] {
        setField(field, (owner->*getter)(), draftSignal);
        updateState();
    });
    m_entries.push_back({
        group,
        [this, owner, getter, field] {
            return this->*field != (owner->*getter)();
        },
        [this, defaultValue, field] {
            return this->*field == defaultValue;
        },
        [this, owner, setter, field] {
            (owner->*setter)(this->*field);
        },
        [this, defaultValue, field, draftSignal] {
            setField(field, defaultValue, draftSignal);
        },
    });
}

void SettingsDraft::updateState()
{
    const bool unapplied = std::ranges::any_of(m_entries, [](const Entry &entry) {
        return entry.isUnapplied();
    });
    const bool atDefaults = std::ranges::all_of(m_entries, [this](const Entry &entry) {
        return entry.group != m_group || entry.isDefault();
    });
    if (unapplied != m_unapplied) {
        m_unapplied = unapplied;
        Q_EMIT unappliedChanged();
    }
    if (atDefaults != m_atDefaults) {
        m_atDefaults = atDefaults;
        Q_EMIT atDefaultsChanged();
    }
}
