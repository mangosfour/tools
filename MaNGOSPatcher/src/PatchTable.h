#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>

namespace patcher {

struct PatchSite
{
    qint64 offset;
    QByteArray unpatched;
    QByteArray patched;
};

struct BuildDef
{
    QString name;
    QString fileName;
    qint64 exeLength;
    QVector<PatchSite> sites;
};

// Verified 2026-07-13 against E:/Mangos/Clients/MoP_Four/WoW-5.4.8-18414-all
// (capstone disasm, orig vs patched). See spec section 2.
inline const QVector<BuildDef> &knownBuilds()
{
    static const QVector<BuildDef> builds = {
        { "MoP 5.4.8.18414 (x86)", "Wow.exe", 13154864,
          {
              { 0x39924F, QByteArray::fromHex("8B45F4"),     QByteArray::fromHex("33C090") },
              { 0x66588C, QByteArray::fromHex("85C074"),     QByteArray::fromHex("9090EB") },
              { 0x2471D7, QByteArray::fromHex("40"),         QByteArray::fromHex("00") },
              { 0x6657B6, QByteArray::fromHex("E80AFAFFFF"), QByteArray::fromHex("9090909090") },
              { 0x398A94, QByteArray::fromHex("010F85"),     QByteArray::fromHex("FF0F84") },
          } },
        { "MoP 5.4.8.18414 (x64)", "Wow-64.exe", 20915760,
          {
              { 0x5AD5DE, QByteArray::fromHex("448B442450"), QByteArray::fromHex("4531C09090") },
              { 0xA8401D, QByteArray::fromHex("74"),         QByteArray::fromHex("EB") },
              { 0x3A3C60, QByteArray::fromHex("40"),         QByteArray::fromHex("00") },
              { 0xA83E39, QByteArray::fromHex("E892F3FFFF"), QByteArray::fromHex("9090909090") },
              { 0x5AC968, QByteArray::fromHex("010F85"),     QByteArray::fromHex("FF0F84") },
          } },
    };
    return builds;
}

} // namespace patcher
