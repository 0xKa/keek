#include "renderer.h"

using namespace Qt::StringLiterals;

Renderer tableRenderer()
{
    return {
        u"table"_s,
        u"TableFileView"_s,
        [](const QMimeType &type) {
            return type.inherits(u"text/csv"_s) || type.inherits(u"text/tab-separated-values"_s);
        },
    };
}
