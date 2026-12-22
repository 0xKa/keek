#include "rendererregistry.h"

#include <algorithm>

RendererRegistry::RendererRegistry()
{
    m_renderers.push_back(imageRenderer());
    m_renderers.push_back(pdfRenderer());
    m_renderers.push_back(markdownRenderer());
    m_renderers.push_back(tableRenderer());
    m_renderers.push_back(textRenderer());
    m_renderers.push_back(audioRenderer());
    m_renderers.push_back(videoRenderer());
    m_renderers.push_back(folderRenderer());
    m_renderers.push_back(archiveRenderer());
    m_renderers.push_back(fallbackRenderer());
}

RendererRegistry::Match RendererRegistry::select(const QString &path) const
{
    const QMimeType mimeType = m_mimeDatabase.mimeTypeForFile(path);
    const QString name = mimeType.name();
    if (const auto it = m_cache.constFind(name); it != m_cache.constEnd()) {
        return {it.value(), mimeType};
    }
    for (const Renderer &renderer : m_renderers) {
        if (renderer.accepts(mimeType)) {
            m_cache.insert(name, &renderer);
            return {&renderer, mimeType};
        }
    }
    const Renderer *chosen = &fallback();
    m_cache.insert(name, chosen);
    return {chosen, mimeType};
}

const Renderer &RendererRegistry::named(QStringView id) const
{
    const auto found = std::ranges::find(m_renderers, id, &Renderer::id);
    return found == m_renderers.cend() ? fallback() : *found;
}

const Renderer &RendererRegistry::fallback() const
{
    return m_renderers.back();
}
