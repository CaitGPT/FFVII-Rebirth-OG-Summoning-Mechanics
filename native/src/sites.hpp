// OG Summoning Mechanics: where the game's summon code is, found by byte patterns when the game starts.
//
// Every summon (Ifrit, Chocobo & Moogle, Magic Pot ...) is driven by an AI controller of class
// AEndBattleAISummonBaseController or one of its 16 native subclasses. Its state machine is native and unreflected:
//
//   state byte (+0xBD0 on Steam/Epic 1.005), previous state (+0xBD1), remaining time (float, +0xC30)
//     7 fighting: the "time up" virtual counts the time down; at 0 it starts the ultimate:
//         cut-scene ultimate  -> state 1 (start) -> 2 (cut-scene playing) -> 5 (remove the summon) -> 6 (gone)
//         on-field ultimate   -> state 8 (wait, the Blueprint performs it) -> RequestReturn -> 3 -> 4 -> 5 -> 6
//     RequestReturn (what UEndBattleAPI::RequestReturnSummon calls): state 3 -> departure -> 4 -> 5 -> 6
//
// The summon gauge (how soon a summon can be called) is described with its patterns further down.
//
// The patterns below find, in .text, each function the mod uses; each must match exactly once. Offsets inside the
// functions (the state, time and flag fields) are read out of the matched instructions, not assumed, and checked
// against each other. tools/check_patterns.py runs the same checks offline against game executables.
#pragma once

#include <Windows.h>
#include <cstdint>
#include <cstdio>
#include <string>

#include "scan.hpp"

namespace OGSM::Sites
{
    struct Site { const char* name; const char* pattern; };

    // The patterns (?? = any byte). check_patterns.py reads this table.
    constexpr Site Patterns[] = {
        // The summon controller's "time up" virtual (base implementation): counts the time down in state 7 and starts
        // the ultimate at 0. Prologue up to "if (Spec) Type = Spec->BattleSummonType".
        {"TimeUp", "48 8B C4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8D A8 ?? ?? ?? ?? B8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 2B E0 C5 F8 29 B4 24 ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 ?? ?? ?? ?? 48 8B 81 ?? ?? 00 00 45 33 E4 44 89 A1 ?? ?? 00 00 4C 8B F9 44 88 A1 ?? ?? 00 00 44 88 A1 ?? ?? 00 00 C6 44 24 41 1F C5 F8 28 F1 48 85 C0 74 ?? 8A 80 ?? ?? 00 00"},
        // The summon controller's Tick (base): runs the state machine (dispatcher) once per frame.
        {"Tick", "48 89 5C 24 08 57 B8 30 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 C5 F8 29 74 24 20 C5 F8 28 F1 48 8B D9 E8 ?? ?? ?? ?? 48 8B 03 48 8B CB FF 90 ?? ?? 00 00 84 C0 0F 84 ?? ?? 00 00 40 32 FF 48 83 BB ?? ?? 00 00 00 74 ?? 48 8B 8B ?? ?? 00 00 48 8D 15"},
        // RequestReturn: "prev = state; state = 3; SetBattleBehavior(this, eDoNothing)" (a tail jump).
        {"RequestReturn", "B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 8A 81 ?? ?? 00 00 B2 07 88 81 ?? ?? 00 00 C6 81 ?? ?? 00 00 03 48 83 C4 28 E9"},
        // Appear finished (the virtual SetBattleBehavior calls when leaving eAppear): clears a timer, sets "appeared"
        // and clears "ultimate begun".
        {"AppearFinished", "40 53 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B D9 48 81 C1 ?? ?? 00 00 E8 ?? ?? ?? ?? C6 83 ?? ?? 00 00 01 C6 83 ?? ?? 00 00 00 48 83 C4 20 5B C3"},
        // Remove the summon now (the virtual after RequestReturn; a summon's own Blueprint can call it at the end of an
        // on-field ultimate): "prev = state; state = 5; ...; SetBattleBehavior(this, eDoNothing); if (!Frozen) ...;
        // remove the character; state = 6".
        {"RemoveNow", "48 89 5C 24 08 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 8A 81 ?? ?? 00 00 48 8B D9 88 81 ?? ?? 00 00 C6 81 ?? ?? 00 00 05 48 81 C1 ?? ?? 00 00 E8 ?? ?? ?? ?? B2 07 48 8B CB E8 ?? ?? ?? ?? 80 BB ?? ?? 00 00 00"},
        // A summon's action has ended: "if (no cut-scene && character) { show it; if (remove after this) RemoveNow (a
        // virtual); else SetBattleBehavior(this, 4) }". An on-field ultimate sets "remove after this".
        {"ActionEnded", "40 53 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B D9 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 75 ?? 48 83 BB ?? ?? 00 00 00 74 ?? B2 01 E8 ?? ?? ?? ?? 80 BB ?? ?? 00 00 00 0F 85 ?? ?? ?? ?? B2 04 48 8B CB E8 ?? ?? ?? ??"},
    };
    enum Index { TimeUp, Tick, RequestReturn, AppearFinished, RemoveNow, ActionEnded, SiteCount };
    static_assert(std::size(Patterns) == SiteCount);

    // Looked for inside a found function (first match in the given span), not across .text.
    // TimeUp: "dil = Frozen; bl = SummonerDown(); al = PartyDown(); if (bl && !dil && !al) Time = 0".
    constexpr const char* TimeUpConds = "40 8A B9 ?? ?? 00 00 E8 ?? ?? ?? ?? 8A D8 E8 ?? ?? ?? ?? 84 DB 74 ?? 40 84 FF 75 ?? 84 C0 75 ?? 45 89 A7 ?? ?? 00 00";
    // TimeUp: "Time -= dt; if (0 < Time) return".
    constexpr const char* TimeUpCount = "C4 C1 7A 10 87 ?? ?? 00 00 C5 FA 5C CE C4 C1 7A 11 8F ?? ?? 00 00 C5 F8 57 C0 C4 C1 78 2F 87 ?? ?? 00 00 0F 82";
    // Tick: "if (behavior != eAppear) Dispatch(this, dt)".
    constexpr const char* TickDispatch = "40 8A F8 84 C0 74 ?? C5 F8 28 CE 48 8B CB E8";
    // Dispatcher: "switch (state) { ... case 7: this->TimeUp(dt) }".
    constexpr const char* DispatchSwitch = "0F B6 93 ?? ?? 00 00 83 EA 01 74 ?? 83 EA 01 74 ?? 83 EA 01 74 ?? 83 EA 01 74 ?? 83 EA 01 74 ?? 83 EA 01 74 ?? 83 EA 01 75 ?? 48 8B 03 48 8B CB C5 F8 28 CE FF 90 ?? ?? 00 00";
    // SetBattleBehavior's prologue (reached from RequestReturn's tail jump).
    constexpr const char* SetBehaviorStart = "48 89 5C 24 08 48 89 74 24 10 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B B9 ?? ?? 00 00 40 8A F2 48 8B D9";

    // What the mod uses, once found.
    struct Found
    {
        uintptr_t removeNow = 0, allowOrders = 0;   // 0: not found
        uint32_t offRemoveAfter = 0;                // set together with allowOrders
        uintptr_t timeUp = 0, tick = 0, requestReturn = 0, setBehavior = 0, summonerDown = 0, partyDown = 0;
        uintptr_t dispatcher = 0, appearFinished = 0;
        uint32_t offState = 0, offPrev = 0, offTime = 0, offFrozen = 0, offReason = 0, offSpec = 0, offSpecType = 0;
        uint32_t offUltBegun = 0, offAppeared = 0;   // from AppearFinished (optional)
        uint32_t timeUpSlot = 0;                     // vtable offset the dispatcher calls (for the log)
        int counts[SiteCount]{};
    };

    inline int32_t I32(uintptr_t at) { return *reinterpret_cast<const int32_t*>(at); }
    inline uint32_t U32(uintptr_t at) { return *reinterpret_cast<const uint32_t*>(at); }
    inline uintptr_t Rel32(uintptr_t insn, size_t disp_at, size_t len) { return insn + len + uintptr_t(intptr_t(I32(insn + disp_at))); }

    inline uintptr_t FindGuarded(uintptr_t base, const char* pattern, int* count)
    {
        __try { return Scan::UniqueInText(base, pattern, count); } __except (1) { *count = -1; return 0; }
    }

    // Fills `f`; returns "" when everything the mod needs was found and checked, or why not.
    inline std::string Resolve(uintptr_t base, Found& f)
    {
        uintptr_t at[SiteCount]{};
        for (int i = 0; i < SiteCount; ++i) at[i] = FindGuarded(base, Patterns[i].pattern, &f.counts[i]);
        std::string missing;
        for (int i = 0; i < SiteCount; ++i)
            if (!at[i] && i != AppearFinished && i != RemoveNow && i != ActionEnded) {
                char b[96];
                std::snprintf(b, sizeof(b), "%s%s (%d matches)", missing.empty() ? "" : ", ", Patterns[i].name, f.counts[i]);
                missing += b;
            }
        if (!missing.empty()) return "pattern " + missing;

        // TimeUp: its fields and the two "summoner is down" checks it calls.
        f.timeUp = at[TimeUp];
        f.offSpec = U32(f.timeUp + 73);
        f.offReason = U32(f.timeUp + 83);
        f.offSpecType = U32(f.timeUp + 120);
        const uintptr_t conds = Scan::FirstIn(f.timeUp, 0x100, TimeUpConds);
        if (!conds) return "TimeUp: the summoner checks are not where expected";
        f.offFrozen = U32(conds + 3);
        f.summonerDown = Rel32(conds + 7, 1, 5);
        f.partyDown = Rel32(conds + 14, 1, 5);
        f.offTime = U32(conds + 35);
        const uintptr_t count = Scan::FirstIn(f.timeUp, 0x180, TimeUpCount);
        if (!count) return "TimeUp: the countdown is not where expected";
        if (U32(count + 5) != f.offTime || U32(count + 18) != f.offTime || U32(count + 31) != f.offTime)
            return "TimeUp: the countdown uses another field than the time";

        // RequestReturn: the state fields and SetBattleBehavior.
        f.requestReturn = at[RequestReturn];
        f.offState = U32(f.requestReturn + 15);
        f.offPrev = U32(f.requestReturn + 23);
        if (U32(f.requestReturn + 29) != f.offState || f.offPrev != f.offState + 1)
            return "RequestReturn: the state fields do not agree";
        f.setBehavior = Rel32(f.requestReturn + 38, 1, 5);
        if (!Scan::At(f.setBehavior, SetBehaviorStart)) return "RequestReturn: the jump does not reach SetBattleBehavior";

        // Tick: it must call the dispatcher, which must switch on the same state field and call TimeUp's slot.
        f.tick = at[Tick];
        const uintptr_t call = Scan::FirstIn(f.tick, 0xC0, TickDispatch);
        if (!call) return "Tick: the dispatcher call is not where expected";
        f.dispatcher = Rel32(call + 14, 1, 5);
        const uintptr_t sw = Scan::FirstIn(f.dispatcher, 0xC0, DispatchSwitch);
        if (!sw) return "Tick: the dispatcher does not switch on a state";
        if (U32(sw + 3) != f.offState) return "Tick: the dispatcher switches on another field";
        f.timeUpSlot = U32(sw + 54);

        if (f.offTime < 0x400 || f.offTime > 0x2000 || f.offState < 0x400 || f.offState > 0x2000 ||
            f.offFrozen < 0x400 || f.offFrozen > 0x2000 || f.offReason < 0x400 || f.offReason > 0x2000)
            return "field offsets out of range";

        // Optional: the "ultimate begun" flag (cleared when a summon finishes appearing).
        if (at[AppearFinished]) {
            f.appearFinished = at[AppearFinished];
            f.offAppeared = U32(f.appearFinished + 0x20);
            f.offUltBegun = U32(f.appearFinished + 0x27);
        }
        // Optional: without it, a summon whose ultimate ends with its own removal leaves after it.
        if (const uintptr_t r = at[RemoveNow];
            r && U32(r + 0x15) == f.offState && U32(r + 0x1E) == f.offPrev && U32(r + 0x24) == f.offState &&
            Rel32(r + 0x3A, 1, 5) == f.setBehavior && U32(r + 0x41) == f.offFrozen)
            f.removeNow = r;
        // In RemoveNow: "AllowOrders(true)", which sets a byte on every party member. While it is 0 the Commands menu keeps
        // Summon Abilities closed. An ultimate clears it, and the game sets it again after a cut-scene, or here.
        if (const uintptr_t r = f.removeNow; r && Scan::At(r + 0x70, "B2 01 E8"))
            f.allowOrders = Rel32(r + 0x72, 1, 5);
        if (f.allowOrders && !Scan::At(f.allowOrders, "48 89 5C 24 08 48 89 6C 24 10 56 B8 30 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8D 4C 24 20 40 8A EA E8"))
            f.allowOrders = 0;
        if (const uintptr_t r = at[ActionEnded]; r && Rel32(r + 0x45, 1, 5) == f.setBehavior) f.offRemoveAfter = U32(r + 0x35);
        // Orders without the flag cleared would send the summon away after the first one.
        if (f.offRemoveAfter < 0x400 || f.offRemoveAfter > 0x2000) f.allowOrders = f.offRemoveAfter = 0;
        return "";
    }

    // ---- The summon's body after a cut-scene ultimate (optional: without it the summon attacks but cannot walk). ----
    //
    // When the cut-scene ends, the game puts the summon away: PutAway(character, away, no collision) hides it, switches its
    // collision off and asks its movement for mode "none" (reason 7). PutAway(character, false, false) is the exact
    // reverse. The start of the ultimate asks for the mode "flying" (reason 0) and for one more setting, and nothing takes
    // those back, since the summon is about to leave. Each request has a function that takes it back.
    constexpr Site BodyPatterns[] = {
        {"PutAway", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8D 99 ?? ?? 00 00 41 8A F8 48 8B 03 40 8A EA 48 8B F1 44 8A C2 B2 08 48 8B CB FF 50 ?? 48 8B 03 44 8A C7 B2 08 48 8B CB FF 50 ?? 48 81 C6 ?? ?? 00 00 48 8B CE 48 8B 06 FF 90 ?? ?? 00 00 B2 07 48 8B C8 40 84 ED 0F 84"},
        // In the ultimate's start: "mover = character->Mover(); mover->Request(0, flying, 0); mover->Set(0, 0)".
        {"UltimateMove", "48 8D 88 ?? ?? 00 00 48 8B 01 FF 90 ?? ?? 00 00 45 33 C9 41 B0 02 48 8B C8 33 D2 48 8B D8 E8 ?? ?? ?? ?? 45 33 C0 33 D2 48 8B CB E8"},
    };
    enum BodyIndex { PutAway, UltimateMove, BodyCount };
    static_assert(std::size(BodyPatterns) == BodyCount);
    // Unset(mover, reason) takes back what Set asked for. Two functions have this shape; the field (%s) tells them apart.
    constexpr const char* UnsetShape = "B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 44 8A 89 %s 4C 8B D1 0F B6 C2 48 81 C1 ?? ?? 00 00 BA 01 00 00 00 C4 E2 79 F7 D2 F7 D2 21 11 E8";
    // PutAway(false): "mover->Release(7, 0); ...".
    constexpr const char* PutBackShape = "45 33 C0 E8 ?? ?? ?? ?? 48 8B 06 48 8B CE FF 90 ?? ?? 00 00 48 8B C8 B2 07 E8";

    struct BodyFound
    {
        uintptr_t putAway = 0, release = 0, unset = 0;
        uint32_t offMover = 0, slotMover = 0;   // the part of a character with the virtual that gives its mover
        int counts[BodyCount]{};
    };

    inline std::string ResolveBody(uintptr_t base, BodyFound& f)
    {
        uintptr_t at[BodyCount]{};
        for (int i = 0; i < BodyCount; ++i) at[i] = FindGuarded(base, BodyPatterns[i].pattern, &f.counts[i]);
        for (int i = 0; i < BodyCount; ++i)
            if (!at[i]) return std::string("pattern ") + BodyPatterns[i].name + " (" + std::to_string(f.counts[i]) + " matches)";
        const uintptr_t a = at[PutAway], u = at[UltimateMove];
        const uintptr_t back = Rel32(a + 100, 2, 6);
        if (!Scan::At(back, PutBackShape)) return "PutAway(false) is not as expected";
        f.offMover = U32(u + 3);
        f.slotMover = U32(u + 12);
        if (U32(a + 76) != f.offMover || U32(a + 88) != f.slotMover || U32(back + 16) != f.slotMover) return "the mover is reached in two ways";
        // Set (the second call of the ultimate's start) and Unset work on the same field.
        const uintptr_t set = Rel32(u + 43, 1, 5);
        if (!Scan::At(set + 13, "44 8A 89")) return "Set is not as expected";
        const uint32_t field = U32(set + 16);
        char bytes[16], shape[256];
        std::snprintf(bytes, sizeof(bytes), "%02X %02X %02X %02X", field & 0xFF, field >> 8 & 0xFF, field >> 16 & 0xFF, field >> 24);
        std::snprintf(shape, sizeof(shape), UnsetShape, bytes);
        int n = 0;
        const uintptr_t unset = FindGuarded(base, shape, &n);
        if (!unset) return "Unset (" + std::to_string(n) + " matches)";
        f.putAway = a;
        f.release = Rel32(back + 3, 1, 5);
        f.unset = unset;
        return "";
    }

    inline std::string DescribeBody(uintptr_t base, const BodyFound& f)
    {
        char b[160];
        std::snprintf(b, sizeof(b), "PutAway +0x%llx, Release +0x%llx, Unset +0x%llx; mover +0x%x slot +0x%x", (unsigned long long)(f.putAway - base),
                      (unsigned long long)(f.release - base), (unsigned long long)(f.unset - base), f.offMover, f.slotMover);
        return b;
    }

    // ---- The summon gauge (optional: without it the gauge fills at the game's pace and the rest works). ----
    //
    // The battle's summon points live in an object the game reaches through a global pointer: points (int, +0xA0 on
    // Steam/Epic 1.005), the maximum a summon needs (int, +0xA4), points a second from time (float, +0xA8, 1 unless
    // a table sets SummonPointToIncreaseOneSecond) and the time count (float, +0xAC). While a gauge fills, the game
    // runs GaugeFill once a frame,
    //     count += rate * dt;  points = (int)count + the sum of each party member's points (a virtual on each)
    // and its only caller then switches the gauge to "ready" once points >= max. The hook runs after GaugeFill, so
    // the caller's check sees the result.
    constexpr Site GaugePatterns[] = {
        // GaugeFill, whole (its fields are read out of the last three instructions).
        {"GaugeFill", "48 89 5C 24 08 48 89 6C 24 10 48 89 7C 24 18 41 56 B8 40 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 3D ?? ?? ?? ?? 48 8D 4C 24 20 C5 F8 29 74 24 30 33 ED C5 F8 28 F1 E8 ?? ?? ?? ?? 48 63 44 24 28 48 8B 5C 24 20 4C 8D 34 C3 49 3B DE 74 ?? 48 8B 0B E8 ?? ?? ?? ?? 48 85 C0 74 ?? 48 8B 08 48 8B 91 ?? ?? 00 00 48 8B C8 FF D2 03 E8 48 83 C3 08 EB ?? C5 FA 10 87 ?? ?? 00 00 C4 E2 49 A9 87 ?? ?? 00 00 C5 FA 2C C0 03 C5 48 83 7C 24 20 00 C5 FA 11 87 ?? ?? 00 00 89 87 ?? ?? 00 00"},
        // Its caller, from the call on: "GaugeFill(dt); if (points >= max) this->SetState(2)".
        {"GaugeFull", "C5 F8 28 CE E8 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 8B 81 ?? ?? 00 00 39 81 ?? ?? 00 00 7C ?? 48 8B 03 B2 02 48 8B CB FF 50 20"},
    };
    enum GaugeIndex { GaugeFill, GaugeFull, GaugeCount };
    static_assert(std::size(GaugePatterns) == GaugeCount);

    struct GaugeFound
    {
        uintptr_t fill = 0, global = 0;   // GaugeFill; the global that points to the summon points object
        uint32_t offPoints = 0, offMax = 0, offRate = 0, offCount = 0;
        int counts[GaugeCount]{};
    };

    // Fills `f`; returns "" when the gauge was found and checked, or why not.
    inline std::string ResolveGauge(uintptr_t base, GaugeFound& f)
    {
        uintptr_t at[GaugeCount]{};
        for (int i = 0; i < GaugeCount; ++i) at[i] = FindGuarded(base, GaugePatterns[i].pattern, &f.counts[i]);
        for (int i = 0; i < GaugeCount; ++i)
            if (!at[i]) {
                char b[96];
                std::snprintf(b, sizeof(b), "pattern %s (%d matches)", GaugePatterns[i].name, f.counts[i]);
                return b;
            }
        f.fill = at[GaugeFill];
        f.global = Rel32(f.fill + 30, 3, 7);
        f.offRate = U32(f.fill + 118);
        f.offCount = U32(f.fill + 127);
        f.offPoints = U32(f.fill + 153);
        if (U32(f.fill + 147) != f.offCount) return "GaugeFill: the count is stored in another field";
        const uintptr_t full = at[GaugeFull];
        if (Rel32(full + 4, 1, 5) != f.fill) return "GaugeFull: the call does not reach GaugeFill";
        if (Rel32(full + 9, 3, 7) != f.global) return "GaugeFull: it checks another object than GaugeFill's";
        f.offMax = U32(full + 18);
        if (U32(full + 24) != f.offPoints) return "GaugeFull: it compares another field than the points";
        for (const uint32_t v : {f.offPoints, f.offMax, f.offRate, f.offCount})
            if (v < 8 || v > 0x1000 || (v & 3)) return "gauge field offsets out of range";
        if (f.offMax == f.offPoints || f.offRate == f.offCount || f.offRate == f.offPoints || f.offCount == f.offPoints)
            return "gauge fields overlap";
        return "";
    }

    inline std::string DescribeGauge(uintptr_t base, const GaugeFound& f)
    {
        char b[256];
        std::snprintf(b, sizeof(b), "GaugeFill +0x%llx, summon points object at +0x%llx; fields points +0x%x max +0x%x "
                                    "rate +0x%x count +0x%x",
                      (unsigned long long)(f.fill - base), (unsigned long long)(f.global - base), f.offPoints,
                      f.offMax, f.offRate, f.offCount);
        return b;
    }

    // ---- The HUD summon bar (optional: without it the bar stays hidden after the arrival ultimate). ----
    //
    // While a summon is out, the battle HUD shows a bar with its name and remaining time. A summon manager (a global
    // object) drives it with a small state machine, one per battle mode. In the field battle mode:
    //     14 called -> 15 appeared (its entry shows the bar) -> 16 out -> 2 ended (its entry hides the bar)
    // The summon controller fires "appeared" when it finishes appearing, and "ended" when its ultimate starts and when
    // it is removed. So the arrival ultimate hides the bar. When the mod puts the summon back to fighting it shows the
    // bar again with the game's own code: the machine's SetState to "out" (whose entry does nothing) and the routine
    // the "appeared" entry uses to show the bar, which checks that the game is in a battle and the bar is not already
    // shown. When the summon is removed later, "ended" hides the bar as usual.
    //
    // The machine is {vtable, ..., count of states +0x18, table +0x20}; each table entry is {state, entry, tick, ?}
    // (0x20 bytes). The table is read from the running game, not from here.
    constexpr Site BarPatterns[] = {
        // "Appeared" (bound to the controller's appear-finished event): "if (mode == Alt) m = &machineAlt; else if
        // (mode == Bar) m = &machineBar; else return; if (m->IsState(called)) m->SetState(appeared)".
        {"BarAppeared", "40 53 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 83 79 ?? ?? C6 81 ?? ?? 00 00 00 75 ?? 48 8D 99 ?? ?? 00 00 EB ?? 83 79 ?? ?? 75 ?? 48 8D 59 ?? 48 8B 03 B2 ?? 48 8B CB FF 50 ?? 84 C0 74 ?? 48 8B 03 B2 ?? 48 8B CB FF 50 ?? 48 83 C4 20 5B C3"},
        // "Ended" (bound to the controller's ultimate-start and removal events): "m->SetState(ended)".
        {"BarEnded", "B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 83 79 ?? ?? 74 ?? 83 79 ?? ?? 74 ?? 48 83 C4 28 C3 48 83 C1 ?? 48 8B 01 B2 ?? 48 83 C4 28 48 FF 60 ?? 48 81 C1 ?? ?? 00 00 EB ??"},
        // In the controller's ultimate start: two checks on the summon manager, a global object; the first passes the
        // part the "appeared" and "ended" handlers get (an offset into it).
        {"BarManager", "E8 ?? ?? ?? ?? 44 38 B8 ?? ?? 00 00 0F 85 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 83 C1 ?? E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 0F 85"},
        // The "appeared" state's entry, up to its call of the bar's show routine (the fourth call).
        {"BarAppearedEntry", "40 55 53 56 57 41 56 48 8B EC B8 30 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 35 ?? ?? ?? ?? 48 8B CE E8 ?? ?? ?? ?? 33 D2 B1 01 E8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8D 55 ?? 48 8B CE E8"},
    };
    enum BarIndex { BarAppeared, BarEnded, BarManager, BarAppearedEntry, BarCount };
    static_assert(std::size(BarPatterns) == BarCount);

    // The show routine: "if (GameMode() == 2 && !shown) { shown = true; SetSummonBar(true) }".
    constexpr const char* BarShowShape = "B8 ?? 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 E8 ?? ?? ?? ?? 3C 02 75 ?? 45 33 C0 44 38 05 ?? ?? ?? ?? 75 ?? 44 38 05 ?? ?? ?? ?? C6 05 ?? ?? ?? ?? 01 74 ?? 65 48 8B 04 25 58 00 00 00 BA ?? ?? ?? ?? 48 8B 08 83 3C 0A 02 0F 85 ?? ?? ?? ?? B1 01 E8 ?? ?? ?? ?? 48 83 C4 ?? C3";
    // Its counterpart, which the "ended" state's entry jumps to: "if (GameMode() == 2 && shown) { shown = false;
    // SetSummonBar(false) }".
    constexpr const char* BarHideShape = "B8 ?? 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 E8 ?? ?? ?? ?? 3C 02 75 ?? 45 33 C0 44 38 05 ?? ?? ?? ?? 75 ?? 48 83 C4 ?? C3 44 38 05 ?? ?? ?? ?? 44 88 05 ?? ?? ?? ?? 74 ?? 65 48 8B 04 25 58 00 00 00 BA ?? ?? ?? ?? 48 8B 08 83 3C 0A 02 0F 85 ?? ?? ?? ?? 33 C9 48 83 C4 ?? E9";
    // SetSummonBar(cl): "the battle HUD's SetSummonBar(hud, cl)".
    constexpr const char* BarSetShape = "40 53 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 8A D9 E8 ?? ?? ?? ?? 8A D3 48 8B 88 ?? ?? 00 00 48 83 C4 20 5B E9";
    // The "ended" state's entry: a jump to the hide routine.
    constexpr const char* BarEndedEntryShape = "B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 83 C4 28 E9";
    // The "appeared" state's tick: "SetState(out)".
    constexpr const char* BarAppearedTickShape = "B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 01 B2 ?? 48 83 C4 28 48 FF 60";
    // The machine's virtuals: SetState(s) queues state s's entry, looked up in the table; IsState(s) reads the
    // current one.
    constexpr const char* MachineSetStateShape = "8A 41 09 88 41 0A 33 C0 88 51 09 44 0F B6 C2 48 89 41 30 39 41 18 7E ?? 48 8B 51 20 44 39 02 74 ?? FF C0 48 83 C2 20 3B 41 18 7C ?? C3";
    constexpr const char* MachineIsStateShape = "48 8B 49 28 48 85 C9 74 ?? 8B 09 0F B6 C2 3B C8 0F 94 C0 C3";
    constexpr uint32_t MachineCount = 0x18, MachineTable = 0x20, EntrySize = 0x20, EntryEnter = 8, EntryTick = 0x10;

    struct BarFound
    {
        uintptr_t global = 0;          // the summon manager's global pointer
        int32_t inner = 0;             // the part of it the handlers get
        uint32_t modeOff = 0, modeBar = 0, machineBar = 0;
        uint8_t called = 0, appeared = 0, ended = 0, isStateSlot = 0, setStateSlot = 0;
        uintptr_t appearedEntry = 0, show = 0, setBar = 0, shownFlag = 0;
        int counts[BarCount]{};
    };

    inline uint8_t U8(uintptr_t at) { return *reinterpret_cast<const uint8_t*>(at); }
    inline int8_t I8(uintptr_t at) { return *reinterpret_cast<const int8_t*>(at); }

    // Fills `f`; returns "" when the bar's code was found and checked, or why not.
    inline std::string ResolveBar(uintptr_t base, BarFound& f)
    {
        uintptr_t at[BarCount]{};
        for (int i = 0; i < BarCount; ++i) at[i] = FindGuarded(base, BarPatterns[i].pattern, &f.counts[i]);
        for (int i = 0; i < BarCount; ++i)
            if (!at[i]) {
                char b[96];
                std::snprintf(b, sizeof(b), "pattern %s (%d matches)", BarPatterns[i].name, f.counts[i]);
                return b;
            }
        const uintptr_t s = at[BarAppeared], e = at[BarEnded], m = at[BarManager];
        f.modeOff = U8(s + 17);
        const uint8_t modeAlt = U8(s + 18);
        const uint32_t machineAlt = U32(s + 31);
        f.modeBar = U8(s + 40);
        f.machineBar = uint32_t(I8(s + 46));
        f.called = U8(s + 51);
        f.isStateSlot = U8(s + 57);
        f.appeared = U8(s + 66);
        f.setStateSlot = U8(s + 72);
        if (U8(s + 39) != f.modeOff || U8(e + 15) != f.modeOff || U8(e + 21) != f.modeOff)
            return "the handlers read different mode fields";
        if (U8(e + 16) != modeAlt || U8(e + 22) != f.modeBar || modeAlt == f.modeBar)
            return "the handlers check different modes";
        if (uint32_t(I8(e + 33)) != f.machineBar || U32(e + 50) != machineAlt || f.machineBar == machineAlt)
            return "the handlers use different machines";
        if (U8(e + 46) != f.setStateSlot || f.setStateSlot == f.isStateSlot) return "the handlers call different virtuals";
        f.ended = U8(e + 38);
        if (f.called == f.appeared || f.ended == f.appeared || f.ended == f.called) return "the states overlap";

        f.global = Rel32(m + 18, 3, 7);
        if (Rel32(m + 42, 3, 7) != f.global) return "the summon manager is read from two places";
        f.inner = I8(m + 28);
        if (f.inner < 0 || f.modeOff >= 0x80 || f.machineBar >= 0x80) return "offsets out of range";

        f.appearedEntry = at[BarAppearedEntry];
        f.show = Rel32(f.appearedEntry + 47, 1, 5);
        if (!Scan::At(f.show, BarShowShape)) return "the show routine is not as expected";
        f.shownFlag = Rel32(f.show + 25, 3, 7);
        if (Rel32(f.show + 41, 2, 7) != f.shownFlag) return "the show routine sets another flag than it checks";
        f.setBar = Rel32(f.show + 79, 1, 5);
        if (!Scan::At(f.setBar, BarSetShape)) return "the show routine does not reach the HUD";
        return "";
    }

    // What the running game's machine (the "field battle" one) looks like; read once per vtable.
    struct BarMachine
    {
        uintptr_t vtable = 0, setState = 0, isState = 0;
        uint8_t out = 0;           // the state the "appeared" tick moves to (the summon is out)
        std::string why;           // "" when it is as expected
    };

    inline uintptr_t Q(uintptr_t at) { return *reinterpret_cast<const uintptr_t*>(at); }

    inline bool ReadableGuarded(uintptr_t at, size_t n)
    {
        __try {
            volatile uint8_t sink = 0;
            for (size_t k = 0; k < n; k += 8) sink ^= reinterpret_cast<const volatile uint8_t*>(at)[k];
            sink ^= reinterpret_cast<const volatile uint8_t*>(at)[n - 1];
            return true;
        } __except (1) { return false; }
    }

    // Checks the machine at `machine` against what `f` says, from its vtable and state table: the "appeared" entry is
    // the one found by pattern, its tick moves to an "out" state whose entry does nothing, and the "ended" entry
    // reaches a hide routine that clears the flag the show routine sets and reaches the same HUD routine.
    inline BarMachine CheckMachine(uintptr_t machine, const BarFound& f)
    {
        BarMachine bm;
        if (!ReadableGuarded(machine, MachineTable + 8)) { bm.why = "the machine cannot be read"; return bm; }
        bm.vtable = Q(machine);
        const size_t slots = size_t(f.isStateSlot > f.setStateSlot ? f.isStateSlot : f.setStateSlot) + 8;
        if (!ReadableGuarded(bm.vtable, slots)) { bm.why = "its vtable cannot be read"; return bm; }
        bm.setState = Q(bm.vtable + f.setStateSlot);
        bm.isState = Q(bm.vtable + f.isStateSlot);
        if (!Scan::At(bm.setState, MachineSetStateShape) || !Scan::At(bm.isState, MachineIsStateShape)) {
            bm.why = "its SetState/IsState are not as expected";
            return bm;
        }
        const int32_t count = *reinterpret_cast<const int32_t*>(machine + MachineCount);
        const uintptr_t table = Q(machine + MachineTable);
        if (count <= 0 || count > 64 || !ReadableGuarded(table, size_t(count) * EntrySize)) {
            bm.why = "its state table cannot be read";
            return bm;
        }
        auto entry = [&](uint8_t state) -> uintptr_t {
            for (int32_t k = 0; k < count; ++k)
                if (*reinterpret_cast<const uint32_t*>(table + k * EntrySize) == state) return table + k * EntrySize;
            return 0;
        };
        const uintptr_t appeared = entry(f.appeared), ended = entry(f.ended);
        if (!appeared || !ended || !entry(f.called)) { bm.why = "its table lacks a state"; return bm; }
        if (Q(appeared + EntryEnter) != f.appearedEntry) { bm.why = "its 'appeared' entry is another function"; return bm; }
        const uintptr_t tick = Q(appeared + EntryTick);
        if (!Scan::At(tick, BarAppearedTickShape) || U8(tick + 25) != f.setStateSlot) {
            bm.why = "its 'appeared' tick is not as expected";
            return bm;
        }
        bm.out = U8(tick + 17);
        const uintptr_t out = entry(bm.out);
        if (!out || bm.out == f.ended || bm.out == f.appeared || bm.out == f.called) { bm.why = "no 'out' state"; return bm; }
        const uintptr_t outEnter = Q(out + EntryEnter);
        if (!ReadableGuarded(outEnter, 3) || !(U8(outEnter) == 0xC3 || (U8(outEnter) == 0xC2 && U8(outEnter + 1) == 0 && U8(outEnter + 2) == 0))) {
            bm.why = "the 'out' state's entry does something";
            return bm;
        }
        const uintptr_t endedEnter = Q(ended + EntryEnter);
        if (!Scan::At(endedEnter, BarEndedEntryShape)) { bm.why = "its 'ended' entry is not as expected"; return bm; }
        const uintptr_t hide = Rel32(endedEnter + 17, 1, 5);
        if (!Scan::At(hide, BarHideShape) || Rel32(hide + 25, 3, 7) != f.shownFlag || Rel32(hide + 46, 3, 7) != f.shownFlag ||
            Rel32(hide + 88, 1, 5) != f.setBar || Rel32(hide + 13, 1, 5) != Rel32(f.show + 13, 1, 5)) {
            bm.why = "its 'ended' entry does not hide the bar the show routine shows";
            return bm;
        }
        return bm;
    }

    inline std::string DescribeBar(uintptr_t base, const BarFound& f)
    {
        char b[320];
        std::snprintf(b, sizeof(b), "summon manager at +0x%llx (+0x%x), mode +0x%x = %u, machine +0x%x, states called %u "
                                    "appeared %u ended %u, show routine +0x%llx, shown flag +0x%llx",
                      (unsigned long long)(f.global - base), f.inner, f.modeOff, f.modeBar, f.machineBar, f.called,
                      f.appeared, f.ended, (unsigned long long)(f.show - base), (unsigned long long)(f.shownFlag - base));
        return b;
    }

    inline std::string Describe(uintptr_t base, const Found& f)
    {
        char b[640];
        auto r = [&](uintptr_t va) { return (unsigned long long)(va ? va - base : 0); };
        std::snprintf(b, sizeof(b),
                      "TimeUp +0x%llx (slot +0x%x), Tick +0x%llx, dispatcher +0x%llx, RequestReturn +0x%llx, "
                      "SetBattleBehavior +0x%llx, SummonerDown +0x%llx, PartyDown +0x%llx, AppearFinished +0x%llx; "
                      "fields state +0x%x prev +0x%x time +0x%x frozen +0x%x reason +0x%x spec +0x%x type +0x%x "
                      "ultimate-begun +0x%x appeared +0x%x",
                      r(f.timeUp), f.timeUpSlot, r(f.tick), r(f.dispatcher), r(f.requestReturn), r(f.setBehavior),
                      r(f.summonerDown), r(f.partyDown), r(f.appearFinished), f.offState, f.offPrev, f.offTime,
                      f.offFrozen, f.offReason, f.offSpec, f.offSpecType, f.offUltBegun, f.offAppeared);
        return b;
    }
}
