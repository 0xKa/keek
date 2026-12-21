#include "renderer.h"

using namespace Qt::StringLiterals;

Renderer markdownRenderer()
{
    return {
        u"markdown"_s,
        u"MarkdownView"_s,
        [](const QMimeType &type) {
            return type.inherits(u"text/markdown"_s);
        },
    };
}
