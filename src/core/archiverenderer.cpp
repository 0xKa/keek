#include "renderer.h"

#include "archiveinfo.h"

using namespace Qt::StringLiterals;

Renderer archiveRenderer()
{
    return {
        u"archive"_s,
        u"ArchiveView"_s,
        isListableArchive,
    };
}
