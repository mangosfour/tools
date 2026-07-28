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

              // Outbound packet router (VA 0x799E4F). Forces the opcode flag word to 0 so
              // the classifier resolves every packet to connection slot 0. REQUIRED until
              // the server implements the second world connection -- see the note below.
              { 0x39924F, QByteArray::fromHex("8B45F4"),     QByteArray::fromHex("33C090") },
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

              // Outbound packet router sub_1405AE170 (VA 0x1405AE1DE).
              // `mov r8d,[rsp+50h]` -> `xor r8d,r8d`, forcing the opcode flag word to 0 so
              // the classifier resolves every packet to connection slot 0.
              //
              // LOAD-BEARING. Without it a large slice of ordinary gameplay is silently
              // discarded -- the client routes these to slot 1, which does not exist until
              // the server sends SMSG_CONNECT_TO, and they never leave the process:
              //     CMSG_CREATURE_QUERY 0x0842, CMSG_GAMEOBJECT_QUERY 0x1461,
              //     CMSG_QUEST_QUERY 0x02D5, CMSG_SET_SELECTION 0x0740,
              //     CMSG_MOVE_JUMP 0x1153, CMSG_AREATRIGGER 0x1C44,
              //     CMSG_MOVE_TELEPORT_ACK 0x0078
              // No crash, no error, no log entry -- the client stays healthy while dropping
              // targeting, movement, area triggers and every creature/gameobject/quest
              // lookup on the floor. The visible symptom is every unit rendering as
              // "Unknown" (CMSG_CREATURE_QUERY never reaches the server, so
              // SMSG_CREATURE_QUERY_RESPONSE never populates creaturecache.wdb).
              // CMSG_NAME_QUERY 0x0328 routes to slot 0, so *player* names keep working --
              // which makes the failure look narrower than it is.
              // EFLAGS is safe to clobber here: 0x1405AE1E3 is a `mov` and the next flag
              // consumer at 0x1405AE1F3 computes its own. There is no 5-byte flag-preserving
              // way to zero the register (`mov r8d,imm32` with REX is 6 bytes).
              { 0x5AD5DE, QByteArray::fromHex("448B442450"), QByteArray::fromHex("4531C09090") },
          } },
    };
    return builds;
}

// RETIRED 2026-07-28 -- deliberately NOT patched any more:
//
//   x86 0x398A94 / x64 0x5AC968   inbound dispatcher sub_1405AD020: dropped the
//                                 "connection index == 1" gate on incoming packets.
//
// This is not a grunt-login patch. It masked the inbound half of MoP's secondary world
// connection (the 4-slot array at +34384) because the server does not implement
// SMSG_CONNECT_TO / CMSG_AUTH_CONTINUED_SESSION. Retired so real inbound routing is
// observable while that server support is built.
//
// Retiring it is SAFE, and that is measured rather than assumed. The gate is not hardcoded:
// sub_1405AA720 classifies the opcode into one of six bit-index formulas and returns
// `(byte_140EDD120[v1>>3] >> (v1&7)) & 1`. A 0 return jumps straight to dispatch at
// 0x1405AD56F and never consults the slot at all; only a 1 enters the slot scan and the
// `v9 != 1` check. That bitmap is sparse -- in its first 64 bytes only indices 0, 12, 40,
// 44, 51 and 57 have any bits set -- so very few opcodes are gated. Checked explicitly:
//   SMSG_NAME_QUERY_RESPONSE 0x169B -> index 469 -> byte 58 bit 5 -> 0x00 -> NOT gated
//   SMSG_DB_REPLY            0x103B -> index 365 -> byte 45 bit 5 -> 0x00 -> NOT gated
//
// The OUTBOUND site above is a different matter and must stay. Retiring it made every unit
// in the world render as "Unknown". Confirmed by bisecting the two sites directly against
// the client on both x86 and x64: neither = broken, both = fixed, outbound alone = fixed.
// There is no tidier byte patch for the outbound side, because many mask branches converge
// on `v9 = 1`; zeroing the input flag word is the single cleanest intervention.
//
// The real fix for the outbound patch is to make slot 1 exist -- implement the second
// connection server-side, at which point the patch is deleted rather than made prettier.
// Do not restore the inbound gate to "fix" a routing fault without first proving end to end
// that the secondary connection is established AND authenticated before the client routes
// to it. Emitting SMSG_CONNECT_TO alone is not sufficient.

} // namespace patcher
