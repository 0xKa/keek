#pragma once

#include "renderer.h"

#include <QHash>
#include <QMimeDatabase>

#include <vector>

class RendererRegistry
{
public:
    struct Match {
        const Renderer *renderer;
        QMimeType mimeType;
    };

    RendererRegistry();

    Match select(const QString &path) const;
    const Renderer &fallback() const;
    const Renderer &named(QStringView id) const;

private:
    std::vector<Renderer> m_renderers;
    QMimeDatabase m_mimeDatabase;
    mutable QHash<QString, const Renderer *> m_cache;
};
