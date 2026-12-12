#include "renderer.h"

#include <QImageReader>
#include <QSet>

using namespace Qt::StringLiterals;

namespace
{
const QSet<QString> &readableImageTypes()
{
    static const QSet<QString> types = [] {
        QSet<QString> supportedTypes;
        const QList<QByteArray> supported = QImageReader::supportedMimeTypes();
        supportedTypes.reserve(supported.size());
        for (const QByteArray &type : supported) {
            supportedTypes.insert(QString::fromLatin1(type));
        }
        supportedTypes.remove(u"application/pdf"_s);
        return supportedTypes;
    }();
    return types;
}
}

Renderer imageRenderer()
{
    return {
        u"image"_s,
        u"ImageView"_s,
        [](const QMimeType &type) {
            const QSet<QString> &types = readableImageTypes();
            if (types.contains(type.name())) {
                return true;
            }
            const QStringList ancestors = type.allAncestors();
            for (const QString &ancestor : ancestors) {
                if (ancestor.startsWith("image/"_L1) && types.contains(ancestor)) {
                    return true;
                }
            }
            return false;
        },
    };
}
