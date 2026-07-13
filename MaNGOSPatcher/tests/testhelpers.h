#pragma once

#include <QByteArray>
#include <QFile>
#include <QVector>
#include "PatchTable.h"

namespace patcher {
namespace test {

// A tiny synthetic build so core tests never touch a 13 MB exe.
// exeLength 16; site0 at 4 (2 bytes), site1 at 10 (1 byte).
inline QVector<BuildDef> fakeBuilds()
{
    return {
        { "Fake", "Fake.exe", 16,
          {
              { 4,  QByteArray::fromHex("AABB"), QByteArray::fromHex("9090") },
              { 10, QByteArray::fromHex("CC"),   QByteArray::fromHex("00") },
          } },
    };
}

// 16-byte buffer filled with 0x11, unpatched bytes seeded at the two sites.
inline QByteArray unpatchedBuf()
{
    QByteArray b(16, '\x11');
    b[4] = '\xAA';
    b[5] = '\xBB';
    b[10] = '\xCC';
    return b;
}

inline void writeFile(const QString &path, const QByteArray &data)
{
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write(data);
    f.close();
}

inline QByteArray readFile(const QString &path)
{
    QFile f(path);
    f.open(QIODevice::ReadOnly);
    QByteArray d = f.readAll();
    f.close();
    return d;
}

} // namespace test
} // namespace patcher
