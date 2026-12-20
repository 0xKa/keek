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

public:
    enum class LineNumbers {
        All,
        CodeOnly,
        Never,
    };
    Q_ENUM(LineNumbers)

    static constexpr LineNumbers defaultLineNumbers = LineNumbers::All;
    static constexpr bool defaultWrapLines = true;

    static TextSettings *instance();
    static TextSettings *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    LineNumbers lineNumbers() const;
    void setLineNumbers(LineNumbers lineNumbers);
    bool wrapsLines() const;
    void setWrapLines(bool wrapLines);

Q_SIGNALS:
    void lineNumbersChanged();
    void wrapLinesChanged();
    void changed();

private:
    explicit TextSettings(QObject *parent = nullptr);
};
