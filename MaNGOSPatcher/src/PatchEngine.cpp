#include "PatchEngine.h"

namespace patcher {

const BuildDef *identifyBuild(qint64 fileSize, const QVector<BuildDef> &builds)
{
    for (const BuildDef &b : builds)
        if (b.exeLength == fileSize)
            return &b;
    return nullptr;
}

} // namespace patcher
