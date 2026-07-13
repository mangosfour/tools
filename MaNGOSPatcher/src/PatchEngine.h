#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>
#include "PatchTable.h"

namespace patcher {

enum class TargetState { Unpatched, Patched, Mixed, Mismatch };

const BuildDef *identifyBuild(qint64 fileSize,
                              const QVector<BuildDef> &builds = knownBuilds());

} // namespace patcher
