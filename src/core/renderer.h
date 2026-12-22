#pragma once

#include <QMimeType>
#include <QString>

#include <functional>

struct Renderer {
    QString id;
    QString component;
    std::function<bool(const QMimeType &)> accepts;
};

Renderer imageRenderer();
Renderer pdfRenderer();
Renderer markdownRenderer();
Renderer textRenderer();
Renderer tableRenderer();
Renderer audioRenderer();
Renderer videoRenderer();
Renderer folderRenderer();
Renderer archiveRenderer();
Renderer fallbackRenderer();
