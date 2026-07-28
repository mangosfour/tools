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

// Verified 2026-07-28 in IDA against E:/Mangos/Clients/MoP_Four/WoW-5.4.8-18414-all.
//
// Offsets below are .text FILE offsets. To get the VA for a given build:
//     VA = imagebase + fileOffset + 0xC00      (x86 base 0x400000, x64 base 0x140000000)
// The 0xC00 is this build's .text RVA/raw delta. It is NOT a whole-file rule -- other
// sections have different deltas, so do not reuse it outside .text.
//
// Every patch preserves instruction boundaries and length. Both binaries were swept for
// control transfers landing inside a patched range; there are none. The only address any
// branch targets is x64 0x140A84C1F (from 0x140A84C04), and the patch below deliberately
// touches only the immediate byte at 0x140A84C20 so that target stays intact.
//
// Encoding rules used here, in preference order:
//   1. rewrite an immediate  (1 byte, no EFLAGS effect, no control-flow change)
//   2. flip jcc -> jmp       (1 byte)
//   3. replace a whole call with `mov eax, 0` (B8 00000000 -- exactly 5 bytes, no NOPs,
//      EFLAGS-neutral, and fully defines EAX so a following `test al,al` is deterministic)
// Never NOP out a call whose return value is tested: it leaves AL holding whatever the
// previous call left there, and sub_140079490 genuinely returns an uninitialised char.

inline const QVector<BuildDef> &knownBuilds()
{
    static const QVector<BuildDef> builds = {
        { "MoP 5.4.8.18414 (x86)", "Wow.exe", 13154864,
          {
              // Glue login button (VA 0x647DD7). strchr(account, '@') immediate 0x40 -> 0,
              // so the search never returns NULL and LOGIN_CONVERSION_REQUIRED is bypassed;
              // plain (non-email) account names are accepted.
              { 0x2471D7, QByteArray::fromHex("40"),         QByteArray::fromHex("00") },

              // ClientServices::Logon (VA 0xA66492), the join point both branches reach.
              // `xor esi,esi / inc esi` -> `xor esi,esi / nop`, so the "use Battle.net" flag
              // is 0 on every path, including the empty-account-name branch from 0xA6647A.
              // Selects GruntLogin instead of the Battle.net login object.
              { 0x665892, QByteArray::fromHex("46"),         QByteArray::fromHex("90") },

              // VA 0xA663B6: call BattlenetAPI_IsRecruitAFriendDataPresent -> mov eax, 0.
              // That API dispatches through a Battle.net object that does not exist on a
              // grunt session. Runs on LOGIN_STATE_AUTHENTICATED (state 4).
              { 0x6657B6, QByteArray::fromHex("E80AFAFFFF"), QByteArray::fromHex("B800000000") },

              // VA 0x646611, inside sub_6465F7 and AFTER its `dword_1095E30 = 1` store.
              // Suppresses FrameScript event 879 (LAUNCHER_LOGIN_STATUS_CHANGED), a
              // Battle.net-launcher one-shot fired on the first LOGIN_STATE_FAILED /
              // _DISCONNECTED. Its GlueXML handler crashes in luaV_concat when the launcher
              // subsystem was never initialised -- i.e. every time realmd is not running.
              // Patch the branch, NOT the call site at 0x64A09D: nopping that call would
              // also skip the flag store that sub_6465A8 reads, and would miss 3 of the
              // 4 callers. LOGIN_STOPPED (881) still fires, so the glue re-enables its UI.
              { 0x245A11, QByteArray::fromHex("740E"),       QByteArray::fromHex("EB0E") },
          } },
        { "MoP 5.4.8.18414 (x64)", "Wow-64.exe", 20915760,
          {
              // Glue login button (VA 0x1403A4860) -- see x86 note above.
              { 0x3A3C60, QByteArray::fromHex("40"),         QByteArray::fromHex("00") },

              // ClientServices::Logon (VA 0x140A84C20): immediate of `mov ebx, 1` -> 0,
              // giving `mov ebx, 0`. Covers both the strchr('@') path and the
              // empty-account-name jump from 0x140A84C04. Selects GruntLogin
              // (ctor 0x140E01380, "GruntLogin.cpp") over the Battle.net object.
              { 0xA84020, QByteArray::fromHex("01"),         QByteArray::fromHex("00") },

              // VA 0x140A84A39: call sub_140A83DD0
              // (BattlenetAPI_IsRecruitAFriendDataPresent) -> mov eax, 0.
              { 0xA83E39, QByteArray::fromHex("E892F3FFFF"), QByteArray::fromHex("B800000000") },

              // Event 879 (LAUNCHER_LOGIN_STATUS_CHANGED) has THREE emitters on x64 -- MSVC
              // inlined two of the three copies that x86 keeps outlined in sub_6465F7. All
              // three gate on dword_141366DE8 and all three must be patched; each branch
              // below sits after its own flag store, so the one-shot semantics survive.
              { 0x3A7155, QByteArray::fromHex("740C"),       QByteArray::fromHex("EB0C") },  // sub_1403A7D00 (login-state handler; the one on the crash path)
              { 0x3A5EDC, QByteArray::fromHex("740C"),       QByteArray::fromHex("EB0C") },  // sub_1403A6AB0
              { 0x3A1E5E, QByteArray::fromHex("740C"),       QByteArray::fromHex("EB0C") },  // sub_1403A2A40
          } },
    };
    return builds;
}

// RETIRED 2026-07-28 -- deliberately NOT patched any more:
//
//   x86 0x39924F / x64 0x5AD5DE   outbound router sub_1405AE170: forced the opcode flag
//                                 word to 0 so every packet went out on connection slot 0.
//   x86 0x398A94 / x64 0x5AC968   inbound dispatcher sub_1405AD020: dropped the
//                                 "connection index == 1" gate on incoming packets.
//
// Neither is a grunt-login patch. Together they masked MoP's secondary world connection
// (the 4-slot array at +34384) because the server does not implement SMSG_CONNECT_TO /
// CMSG_AUTH_CONTINUED_SESSION. They are retired so that real routing behaviour is
// observable while that server support is built.
//
// EXPECTED CONSEQUENCE until the server implements it: the first outbound opcode that
// classifies to slot 1 hits `sub_1405AB790(<null connection>, ...)` and faults. The
// "still connecting, queue it" byte at +34504 is only meaningful once a connect has been
// initiated for that slot (sub_1405AEC30 clears it on completion), so an uninitiated slot
// gives a null dereference rather than graceful queueing.
//
// Do not restore these to "fix" that crash without first proving end to end that the
// secondary connection is established AND authenticated before the client routes to it,
// and that inbound packets arrive on the slot the client expects. Emitting SMSG_CONNECT_TO
// alone is not sufficient.

} // namespace patcher
