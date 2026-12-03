#pragma once

#include <QObject>
#include <QtQmlIntegration/qqmlintegration.h>

class QJSEngine;
class QQmlEngine;

class MediaSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool videoMuted READ isVideoMuted WRITE setVideoMuted NOTIFY videoMutedChanged FINAL)
    Q_PROPERTY(bool audioMuted READ isAudioMuted WRITE setAudioMuted NOTIFY audioMutedChanged FINAL)
    Q_PROPERTY(bool autoplay READ autoplay CONSTANT FINAL)

public:
    static constexpr bool defaultVideoMuted = true;
    static constexpr bool defaultAudioMuted = false;

    static MediaSettings *instance();
    static MediaSettings *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    bool isVideoMuted() const;
    void setVideoMuted(bool muted);
    bool isAudioMuted() const;
    void setAudioMuted(bool muted);
    bool autoplay() const;
    void reset();

Q_SIGNALS:
    void videoMutedChanged();
    void audioMutedChanged();
    void changed();

private:
    explicit MediaSettings(QObject *parent = nullptr);

    void write(const char *key, bool value);
};
