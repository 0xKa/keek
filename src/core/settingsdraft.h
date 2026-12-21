#pragma once

#include "generalsettings.h"
#include "mediasettings.h"
#include "textsettings.h"
#include "titlebarsettings.h"

#include <QObject>
#include <QStringList>
#include <QtQmlIntegration/qqmlintegration.h>

#include <functional>
#include <vector>

class SettingsDraft : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Group group READ group WRITE setGroup NOTIFY groupChanged FINAL)
    Q_PROPERTY(GeneralSettings::WhenClosed whenClosed READ whenClosed WRITE setWhenClosed NOTIFY whenClosedChanged FINAL)
    Q_PROPERTY(int stopAfter READ stopAfter WRITE setStopAfter NOTIFY stopAfterChanged FINAL)
    Q_PROPERTY(GeneralSettings::Unit stopAfterUnit READ stopAfterUnit WRITE setStopAfterUnit NOTIFY stopAfterUnitChanged FINAL)
    Q_PROPERTY(bool selectInDolphin READ selectsInDolphin WRITE setSelectInDolphin NOTIFY selectInDolphinChanged FINAL)
    Q_PROPERTY(QStringList buttonOrder READ buttonOrder WRITE setButtonOrder NOTIFY buttonOrderChanged FINAL)
    Q_PROPERTY(QStringList hiddenButtons READ hiddenButtons WRITE setHiddenButtons NOTIFY hiddenButtonsChanged FINAL)
    Q_PROPERTY(bool showPosition READ showsPosition WRITE setShowPosition NOTIFY showPositionChanged FINAL)
    Q_PROPERTY(TextSettings::LineNumbers lineNumbers READ lineNumbers WRITE setLineNumbers NOTIFY lineNumbersChanged FINAL)
    Q_PROPERTY(bool wrapLines READ wrapsLines WRITE setWrapLines NOTIFY wrapLinesChanged FINAL)
    Q_PROPERTY(TextSettings::MarkdownView markdownView READ markdownView WRITE setMarkdownView NOTIFY markdownViewChanged FINAL)
    Q_PROPERTY(bool audioMuted READ isAudioMuted WRITE setAudioMuted NOTIFY audioMutedChanged FINAL)
    Q_PROPERTY(bool videoMuted READ isVideoMuted WRITE setVideoMuted NOTIFY videoMutedChanged FINAL)
    Q_PROPERTY(bool unapplied READ hasUnapplied NOTIFY unappliedChanged FINAL)
    Q_PROPERTY(bool atDefaults READ isAtDefaults NOTIFY atDefaultsChanged FINAL)

public:
    enum class Group {
        None,
        General,
        TitleBar,
        Text,
        Media
    };
    Q_ENUM(Group)

    explicit SettingsDraft(QObject *parent = nullptr);

    Group group() const;
    void setGroup(Group group);
    GeneralSettings::WhenClosed whenClosed() const;
    void setWhenClosed(GeneralSettings::WhenClosed whenClosed);
    int stopAfter() const;
    void setStopAfter(int count);
    GeneralSettings::Unit stopAfterUnit() const;
    void setStopAfterUnit(GeneralSettings::Unit unit);
    bool selectsInDolphin() const;
    void setSelectInDolphin(bool select);
    QStringList buttonOrder() const;
    void setButtonOrder(const QStringList &names);
    QStringList hiddenButtons() const;
    void setHiddenButtons(const QStringList &names);
    Q_INVOKABLE void setButtonShown(const QString &name, bool shown);
    bool showsPosition() const;
    void setShowPosition(bool show);
    TextSettings::LineNumbers lineNumbers() const;
    void setLineNumbers(TextSettings::LineNumbers lineNumbers);
    bool wrapsLines() const;
    void setWrapLines(bool wrapLines);
    TextSettings::MarkdownView markdownView() const;
    void setMarkdownView(TextSettings::MarkdownView view);
    bool isAudioMuted() const;
    void setAudioMuted(bool muted);
    bool isVideoMuted() const;
    void setVideoMuted(bool muted);

    bool hasUnapplied() const;
    bool isAtDefaults() const;

    Q_INVOKABLE void apply();
    Q_INVOKABLE void restoreDefaults();

Q_SIGNALS:
    void groupChanged();
    void whenClosedChanged();
    void stopAfterChanged();
    void stopAfterUnitChanged();
    void selectInDolphinChanged();
    void buttonOrderChanged();
    void hiddenButtonsChanged();
    void showPositionChanged();
    void lineNumbersChanged();
    void wrapLinesChanged();
    void markdownViewChanged();
    void audioMutedChanged();
    void videoMutedChanged();
    void unappliedChanged();
    void atDefaultsChanged();

private:
    struct Entry {
        Group group;
        std::function<bool()> isUnapplied;
        std::function<bool()> isDefault;
        std::function<void()> apply;
        std::function<void()> restoreDefault;
    };

    template<typename Value>
    void setField(Value SettingsDraft::*field, Value value, void (SettingsDraft::*signal)());

    template<typename Owner, typename Value, typename Argument>
    void addEntry(Group group,
                  Owner *owner,
                  Value (Owner::*getter)() const,
                  void (Owner::*setter)(Argument),
                  void (Owner::*ownerSignal)(),
                  Value defaultValue,
                  Value SettingsDraft::*field,
                  void (SettingsDraft::*draftSignal)());

    void updateState();

    Group m_group = Group::None;
    GeneralSettings::WhenClosed m_whenClosed = GeneralSettings::defaultWhenClosed;
    int m_stopAfter = GeneralSettings::defaultStopAfter;
    GeneralSettings::Unit m_stopAfterUnit = GeneralSettings::defaultStopAfterUnit;
    bool m_selectInDolphin = GeneralSettings::defaultSelectInDolphin;
    QStringList m_buttonOrder = TitleBarSettings::defaultButtonOrder();
    QStringList m_hiddenButtons;
    bool m_showPosition = TitleBarSettings::defaultShowPosition;
    TextSettings::LineNumbers m_lineNumbers = TextSettings::defaultLineNumbers;
    bool m_wrapLines = TextSettings::defaultWrapLines;
    TextSettings::MarkdownView m_markdownView = TextSettings::defaultMarkdownView;
    bool m_audioMuted = MediaSettings::defaultAudioMuted;
    bool m_videoMuted = MediaSettings::defaultVideoMuted;
    bool m_unapplied = false;
    bool m_atDefaults = true;
    std::vector<Entry> m_entries;
};
