#pragma once

#include "tableparser.h"

#include <QFont>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

class TableFile : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    Q_PROPERTY(bool ready READ isReady NOTIFY contentChanged FINAL)
    Q_PROPERTY(bool truncated READ isTruncated NOTIFY contentChanged FINAL)
    Q_PROPERTY(bool tooLargeToCopy READ isTooLargeToCopy NOTIFY contentChanged FINAL)
    Q_PROPERTY(int copyLimitMebibytes READ copyLimitMebibytes CONSTANT FINAL)
    Q_PROPERTY(QString error READ error NOTIFY contentChanged FINAL)
    Q_PROPERTY(int recordCount READ recordCount NOTIFY contentChanged FINAL)
    Q_PROPERTY(int rows READ rows NOTIFY contentChanged FINAL)
    Q_PROPERTY(int columns READ columns NOTIFY contentChanged FINAL)
    Q_PROPERTY(int firstRow READ firstRow NOTIFY contentChanged FINAL)
    Q_PROPERTY(QFont font READ font WRITE setFont NOTIFY fontChanged FINAL)
    Q_PROPERTY(qreal scale READ scale WRITE setScale NOTIFY scaleChanged FINAL)
    Q_PROPERTY(qreal padding READ padding WRITE setPadding NOTIFY paddingChanged FINAL)
    Q_PROPERTY(qreal maximumCellWidth READ maximumCellWidth WRITE setMaximumCellWidth NOTIFY maximumCellWidthChanged FINAL)
    Q_PROPERTY(qreal totalWidth READ totalWidth NOTIFY widthsChanged FINAL)

public:
    static constexpr qint64 maxBytes = 4 * 1024 * 1024;

    explicit TableFile(QObject *parent = nullptr);

    QUrl source() const;
    void setSource(const QUrl &source);

    bool isReady() const;
    bool isTruncated() const;
    bool isTooLargeToCopy() const;
    int copyLimitMebibytes() const;
    QString error() const;
    int recordCount() const;
    int rows() const;
    int columns() const;
    int firstRow() const;

    QFont font() const;
    void setFont(const QFont &font);
    qreal scale() const;
    void setScale(qreal scale);
    qreal padding() const;
    void setPadding(qreal padding);
    qreal maximumCellWidth() const;
    void setMaximumCellWidth(qreal width);
    qreal totalWidth() const;

    const QList<QStringList> &records() const;

    Q_INVOKABLE qreal columnWidth(int column) const;
    Q_INVOKABLE qreal columnStart(int column) const;
    Q_INVOKABLE int columnAt(qreal x) const;
    Q_INVOKABLE int columnsWithin(qreal width) const;
    Q_INVOKABLE QString cellText(int record, int column) const;
    Q_INVOKABLE bool isRightAligned(int record, int column) const;
    Q_INVOKABLE QString textBetween(int firstRecord, int firstColumn, int lastRecord, int lastColumn) const;
    Q_INVOKABLE QString wholeText() const;

Q_SIGNALS:
    void sourceChanged();
    void contentChanged();
    void fontChanged();
    void scaleChanged();
    void paddingChanged();
    void maximumCellWidthChanged();
    void widthsChanged();

private:
    void load();
    void findNumberColumns();
    void measure();
    void placeColumns();

    QUrl m_source;
    QList<QStringList> m_records;
    QString m_error;
    bool m_ready = false;
    bool m_truncated = false;
    bool m_tooLargeToCopy = false;
    bool m_hasHeader = false;
    int m_columns = 0;
    QList<bool> m_numberColumns;
    QFont m_font;
    qreal m_scale = 1;
    qreal m_padding = 0;
    qreal m_maximumCellWidth = 400;
    QList<qreal> m_textWidths;
    QList<qreal> m_columnStarts{0};
};
