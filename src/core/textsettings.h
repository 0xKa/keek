#pragma once

#include <QObject>
#include <QtQmlIntegration/qqmlintegration.h>

class QJSEngine;
class QQmlEngine;

class TextSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(LineNumbers lineNumbers READ lineNumbers WRITE setLineNumbers NOTIFY lineNumbersChanged FINAL)
    Q_PROPERTY(bool wrapLines READ wrapsLines WRITE setWrapLines NOTIFY wrapLinesChanged FINAL)
    Q_PROPERTY(MarkdownView markdownView READ markdownView WRITE setMarkdownView NOTIFY markdownViewChanged FINAL)

public:
    enum class LineNumbers {
        All,
        CodeOnly,
        Never,
    };
    Q_ENUM(LineNumbers)

    enum class MarkdownView {
        Formatted,
        Source,
    };
    Q_ENUM(MarkdownView)

    static constexpr LineNumbers defaultLineNumbers = LineNumbers::All;
    static constexpr bool defaultWrapLines = true;
    static constexpr MarkdownView defaultMarkdownView = MarkdownView::Formatted;

    static TextSettings *instance();
    static TextSettings *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    LineNumbers lineNumbers() const;
    void setLineNumbers(LineNumbers lineNumbers);
    bool wrapsLines() const;
    void setWrapLines(bool wrapLines);
    MarkdownView markdownView() const;
    void setMarkdownView(MarkdownView view);

Q_SIGNALS:
    void lineNumbersChanged();
    void wrapLinesChanged();
    void markdownViewChanged();
    void changed();

private:
    explicit TextSettings(QObject *parent = nullptr);
};
