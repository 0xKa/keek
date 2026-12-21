#include "textsettings.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QJSEngine>

#include <array>
#include <utility>

using namespace Qt::StringLiterals;

namespace
{
constexpr std::array lineNumbersNames = {
    std::pair{TextSettings::LineNumbers::All, "all"},
    std::pair{TextSettings::LineNumbers::CodeOnly, "code"},
    std::pair{TextSettings::LineNumbers::Never, "never"},
};

constexpr std::array markdownViewNames = {
    std::pair{TextSettings::MarkdownView::Formatted, "formatted"},
    std::pair{TextSettings::MarkdownView::Source, "source"},
};

KConfigGroup textGroup()
{
    static const KSharedConfig::Ptr config = KSharedConfig::openConfig(u"keekrc"_s, KConfig::SimpleConfig);
    return config->group(u"Text"_s);
}

void write(const char *key, const QVariant &value)
{
    KConfigGroup group = textGroup();
    group.writeEntry(key, value);
    group.sync();
}

template<typename Names, typename Value>
Value readName(const Names &names, const char *key, Value fallback)
{
    const QString name = textGroup().readEntry(key, QString());
    for (const auto &[value, text] : names) {
        if (name == QLatin1StringView(text)) {
            return value;
        }
    }
    return fallback;
}

template<typename Names, typename Value>
void writeName(const Names &names, const char *key, Value wanted)
{
    for (const auto &[value, text] : names) {
        if (value == wanted) {
            write(key, QString::fromLatin1(text));
        }
    }
}
}

TextSettings::TextSettings(QObject *parent)
    : QObject(parent)
{
}

TextSettings *TextSettings::instance()
{
    static TextSettings settings;
    return &settings;
}

TextSettings *TextSettings::create(QQmlEngine *, QJSEngine *)
{
    TextSettings *settings = instance();
    QJSEngine::setObjectOwnership(settings, QJSEngine::CppOwnership);
    return settings;
}

TextSettings::LineNumbers TextSettings::lineNumbers() const
{
    return readName(lineNumbersNames, "LineNumbers", defaultLineNumbers);
}

void TextSettings::setLineNumbers(LineNumbers lineNumbers)
{
    if (lineNumbers == this->lineNumbers()) {
        return;
    }
    writeName(lineNumbersNames, "LineNumbers", lineNumbers);
    Q_EMIT lineNumbersChanged();
    Q_EMIT changed();
}

bool TextSettings::wrapsLines() const
{
    return textGroup().readEntry("WrapLines", defaultWrapLines);
}

void TextSettings::setWrapLines(bool wrapLines)
{
    if (wrapLines == wrapsLines()) {
        return;
    }
    write("WrapLines", wrapLines);
    Q_EMIT wrapLinesChanged();
    Q_EMIT changed();
}

TextSettings::MarkdownView TextSettings::markdownView() const
{
    return readName(markdownViewNames, "MarkdownView", defaultMarkdownView);
}

void TextSettings::setMarkdownView(MarkdownView view)
{
    if (view == markdownView()) {
        return;
    }
    writeName(markdownViewNames, "MarkdownView", view);
    Q_EMIT markdownViewChanged();
    Q_EMIT changed();
}
