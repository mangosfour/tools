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

              // Inbound dispatcher (VA 0x799694). `cmp reg,1 / jnz` -> `cmp reg,-1 / jz`:
              // the register holds 0..3 so the compare is never equal, the jump is never
              // taken, and control falls through to the dispatch. Removes the "only handle
              // this if it arrived on connection index 1" gate. See the note below.
              { 0x398A94, QByteArray::fromHex("010F85"),     QByteArray::fromHex("FF0F84") },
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

              // Inbound dispatcher sub_1405AD020 (VA 0x1405AD568).
              // `cmp ecx,1 / jnz` -> `cmp ecx,-1 / jz` at LABEL_62. ecx is the arrival slot
              // index, 0..3, so the compare is never equal, the jump is never taken, and
              // control falls through to the dispatch at 0x1405AD56F. See the note below.
              { 0x5AC968, QByteArray::fromHex("010F85"),     QByteArray::fromHex("FF0F84") },
          } },
    };
    return builds;
}

// WHY BOTH CONNECTION-ROUTING SITES ARE PATCHED
//
// They are not grunt-login patches. Together they collapse MoP's secondary world
// connection (the 4-slot array at netclient+34384 = 2 live x (live, pending)) because the
// server does not implement SMSG_CONNECT_TO / CMSG_AUTH_CONTINUED_SESSION, so slot 1 never
// exists. Both were briefly retired on 2026-07-28 to expose the real routing; both had to
// come back. What that exercise established is recorded here so nobody repeats it.
//
// OUTBOUND (sub_1405AE170). Retiring it broke a large slice of ordinary gameplay -- see
// the site comment above for the opcode list. Bisected on both architectures: neither
// site = broken, both = fixed, outbound alone = fixed.
//
// It is NOT a silent discard. Initialisation writes 0x0100 to netclient+34504, so slot 0's
// "still connecting, queue it" flag is 0 and slot 1's is 1. Slot-1 traffic therefore goes
// into sub_1405AE060 and is allocated as a HELDMESSAGE rather than hitting
// sub_1405AB790(null, ...) and faulting. No eviction or bound exists on that path, so
// without this patch queued packets accumulate for a connection that never arrives.
//
// There is no safe narrower encoding. A post-classification override does exist
// (x64 0x1405AE2CC `movsxd rdi,ebp`, x86 0x799F29 `mov eax,edi`) and would cover every
// consumer, but that join is also reached by explicit routing when a3 != 2 -- there is a
// caller passing channel 1 deliberately -- so patching there would reroute traffic the
// current patch leaves alone. Zeroing the opcode flag word affects only the a3 == 2
// classifier path and is the correct intervention.
//
// INBOUND (sub_1405AD020). The gate is a sparse bitmap lookup, not hardcoded logic:
// sub_1405AA720 returns `(byte_140EDD120[v1>>3] >> (v1&7)) & 1`; a 0 jumps straight to
// dispatch at 0x1405AD56F and never consults the slot, and only a 1 reaches the
// `v9 != 1` check. Retiring it looked harmless -- SMSG_NAME_QUERY_RESPONSE 0x169B (idx
// 469) and SMSG_DB_REPLY 0x103B (idx 365) are both clear -- but it is not:
//   SMSG_ATTACKSTART        0x1A9E -> idx 534 -> GATED
//   SMSG_ATTACKSTOP         0x12AF -> idx 411 -> GATED
//   SMSG_QUERY_TIME_RESPONSE 0x100F -> idx 355 -> GATED
// All three are sent in normal play (27 ATTACKSTART and 27 ATTACKSTOP in a single
// observed session), so retiring the gate silently drops auto-attack state.
//
// Worse, the gate cannot be cleared even in principle. The six classifier branches map to
// contiguous bit ranges 0-63, 64-95, 96-607, 608-735, 736-767, 768-1023, so the code reads
// 128 bytes from 0x140EDD120 -- but only the first 88 bytes are bitmap. Bits 704-1023 read
// the pointer array at 0x140EDD178, whose entries carry DIR64 relocations in a
// DYNAMIC_BASE image. Those bytes therefore change with ASLR, and the gating decision for
// roughly 320 opcode values is not stable across runs. Reachable examples: 0x1C40 -> bit
// 704, 0x0444 -> bit 736, 0x0A40 -> bit 768.
//
// The real fix for both is to make slot 1 exist -- implement the second connection
// server-side, at which point both patches are deleted rather than made prettier. Do not
// retire either one again without first proving end to end that the secondary connection
// is established AND authenticated before the client routes to it, and that inbound
// packets arrive on the slot the client expects. Emitting SMSG_CONNECT_TO is not enough.

} // namespace patcher
