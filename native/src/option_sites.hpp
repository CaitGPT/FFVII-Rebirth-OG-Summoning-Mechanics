// OG Summoning Mechanics: where the game code the options use is (options.hpp), found by byte patterns when the game
// starts, like sites.hpp. Independent groups; one that is not as expected turns only its own options off:
//
//   fight     more summons in a fight, no stagger needed (the summon manager's tick, gauge start and restart)
//   pace      how often a summon attacks by itself (its attack wait and its AI's copy of it)
//   damage    damage past 9,999 (the function that cuts a hit's damage)
//   commands  the MP cost and the Dismiss Summon command (the command rows, their list, drawing, greying, use)
//   swap      calling another summon in place of the one that is out (the game's checks and its command queue)
//
// Each pattern matches exactly once on Steam 1.005 and Epic 1.005 (tests/sites_test.cpp runs these resolvers on the
// executables). Everything else is reached from the matches and checked for its shape before it is used; field offsets
// are read out of the matched instructions.
#pragma once

#include "sites.hpp"

namespace OGSM::Sites
{
    constexpr Site OptionPatterns[] = {
        // The summon manager's tick, once a frame.
        {"ManagerTick", "40 53 B8 30 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 80 B9 ?? ?? ?? ?? 00 48 8B D9 C5 F8 29 74 24 20 C5 F8 28 F1 74 40 80 B9 ?? ?? ?? ?? 00 74 37 48 8B 93 ?? ?? ?? ?? 48 83 C1 08 E8 ?? ?? ?? ?? 84 C0 74 23 48 C7 44 24 40 00 00 00 00 48 8B 44 24 40 48 89 83 ?? ?? ?? ?? C6 83 ?? ?? ?? ?? 00 C6 83 ?? ?? ?? ?? 01"},
        // "A trigger for the summon gauge happened" (manager, trigger): with the game's checks passed, the gauge machine
        // leaves "waiting for the first stagger" and fills.
        {"StartGauge", "48 8B C4 48 89 58 08 48 89 68 10 48 89 70 18 48 89 78 20 41 54 41 56 41 57 B8 30 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 2D ?? ?? ?? ?? 4C 8B F9 44 0F B6 F2 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 40 32 FF 48 8D 4C 24 20"},
        // The game's own "a summon can be called again" (a battle effect only some fights use): calls = 0; if the
        // "spent" mark is set, clear it; hide its note; if the HUD bar's machine is idle, mode = restart.
        {"SummonAgain", "48 8B 3D ?? ?? ?? ?? 48 8D 4B 08 C7 87 ?? ?? ?? ?? 00 00 00 00 80 B9 ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 33 D2 E8 ?? ?? ?? ?? B8 01 00 00 00 39 43 34 0F 84 ?? ?? ?? ?? 8B 8F ?? ?? ?? ?? 33 D2 E8 ?? ?? ?? ?? 48 8D 4B 40 33 D2 48 8B 01 FF 50 28 84 C0 0F 84 ?? ?? ?? ?? BA 0A 00 00 00 48 8D 4B 08 E8 ?? ?? ?? ??"},
        // Cuts a hit's damage: (double* damage, attacker, target, is MP damage, flags).
        {"LimitDamage", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 41 8A E9 49 8B F0 48 8B FA 48 8B D9 48 85 D2 74 50 48 8B 8A ?? ?? ?? ?? 48 85 C9 74 44 48 8B 01 FF 50 38 48 85 C0 74 39 48 8B 8F ?? ?? ?? ?? 48 8B 01 FF 50 38 44 8A 4C 24 50 44 8A C5 48 8B D6 48 8B 08 4C 8B 91 ?? ?? ?? ?? 48 8B C8 41 FF D2 84 C0 74 0D"},
        // A summon controller's set-up from its table row: "row pointer = row; if (row) { wait = row->AttackInterval;
        // ... time = row->ActiveTime }".
        {"SummonSetup", "48 8B 12 4C 8D 4D 40 48 8B D9 4C 8D 45 48 45 33 ED 48 8D 0D ?? ?? ?? ?? 44 88 6D 40 4C 89 6D 48 E8 ?? ?? ?? ?? 48 8B 4D 48 48 8B D0 48 89 8B ?? ?? ?? ?? 48 8D B3 ?? ?? ?? ?? 8A 4D 40 88 8B ?? ?? ?? ?? 48 89 83 ?? ?? ?? ?? 48 85 C0 0F 84 ?? ?? ?? ?? 8B 88 ?? ?? ?? ?? 89 8B ?? ?? ?? ?? 8B 88 ?? ?? ?? ?? 89 8B ?? ?? ?? ?? 8B 80 ?? ?? ?? ?? 89 06"},
        // Further on in it: "time left = time; if (Blackboard) Blackboard->SetFloat(CoolDownTime, wait)".
        {"SummonSetupWait", "48 8B 8B ?? ?? ?? ?? C5 FA 11 83 ?? ?? ?? ?? 48 85 C9 74 14 C5 FA 10 93 ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ?? E8 ?? ?? ?? ??"},
        // Fills the Summon Abilities list (list, the summon's table row, materia level): for each of five places, "if
        // (the place's level <= level) add the place's command, if it has a row with a command type".
        {"ListFill", "48 89 5C 24 18 48 89 6C 24 20 56 57 41 56 B8 E0 01 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 ?? ?? ?? ?? 45 8B F0 48 8B F2 48 8B F9 E8 ?? ?? ?? ?? 48 83 7E 08 00 0F 84 ?? ?? ?? ?? 48 8D 4C 24 50 E8 ?? ?? ?? ?? 33 DB 8B D3 48 8B CE E8 ?? ?? ?? ?? 0F B6 C0 44 3B F0 7C 73 44 8B C3 48 8D 54 24 20 48 8B CE E8 ?? ?? ?? ?? 48 8B 54 24 20 48 8D 4C 24 28 E8 ?? ?? ?? ?? 48 8B 44 24 30 48 85 C0 74 4A 80 B8 ?? ?? ?? ?? 00 74 41 48 63 6F 08 48 8B 44 24 20 48 89 84 24 ?? ?? ?? ?? 48 C7 44 24 50 01 00 00 00 8D 45 01 89 47 08 3B 47 0C 7E 08 48 8B CF E8 ?? ?? ?? ?? 48 69 CD 78 01 00 00 48 8D 54 24 50 48 03 0F E8 ?? ?? ?? ?? FF C3 83 FB 05 0F 8C ?? ?? ?? ??"},
        // Has the summon perform a Summon Ability (command name, target, commanding party member).
        {"Perform", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 B8 90 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 41 8A F8 48 8B F2 48 8B D9 E8 ?? ?? ?? ?? 40 8A D7 33 C9 48 8B E8 E8 ?? ?? ?? ?? 48 8B F8 48 85 C0 0F 84 ?? ?? ?? ??"},
        // Draws a row of the Summon list (menu page, row widget, row index).
        {"RowDraw", "48 89 5C 24 20 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ?? ?? ?? ?? B8 C0 01 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 ?? ?? ?? ?? 45 33 ED 4D 63 F8 4C 8B E2 48 8B D9 4C 39 69 18 0F 84 ?? ?? ?? ?? 48 8D 4D B0 4C 89 6D B0"},
        // Has a party member enough MP for a command? (battle object, command name, its row, flags).
        {"EnoughMp", "48 8B C4 48 89 58 08 48 89 68 10 48 89 70 18 48 89 78 20 41 56 B8 40 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B DA 48 8B E9 48 8B 89 ?? ?? ?? ?? B2 38 4D 8B F1 49 8B F0 E8 ?? ?? ?? ?? 33 FF 84 C0 75 50 48 8B 46 08 48 8D 54 24 20 48 89 44 24 28 4C 8B C5 48 8B 46 10 48 8B CB 48 89 44 24 30 8A 46 18 88 44 24 38 48 8D 05 ?? ?? ?? ?? 41 C0 EE 07 41 80 E6 01 48 89 44 24 20 45 8A CE E8 ?? ?? ?? ?? 48 8B 4D 60 8B D8 48 8B 11 FF 52 68 3B C3 72 03 40 B7 01"},
        // The manager's tick while a summon can be called: "if (nothing holds it && time > 0) time -= dt; if (time <= 0)
        // no summon any more, calls + 1".
        {"ReadyTick", "B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 05 ?? ?? ?? ?? C5 E8 57 D2 48 8B 90 ?? ?? ?? ?? 8B 82 ?? ?? ?? ?? 03 82 ?? ?? ?? ?? 48 8D 41 ?? 75 12 C5 FA 10 00 C5 F8 2F C2 76 08 C5 FA 5C C1 C5 FA 11 00 C5 F8 2F 10 72 ?? E8 ?? ?? ?? ?? 48 8B 15 ?? ?? ?? ?? 8B 82 ?? ?? ?? ?? 8B 8A ?? ?? ?? ??"},
        // The Summon Abilities page as it opens: "ListFill(page's list, summon's row, level); count = list's count".
        {"AbilityPage", "48 8D 4B ?? 45 8B C1 48 8B D0 E8 ?? ?? ?? ?? 8B 7B ?? 48 8D 4B ?? 85 FF 41 BF 01 00 00 00 41 0F 44 FF 8B D7 E8 ?? ?? ?? ?? 48 8B 4B 18 8B D7 E8"},
        // Draws a row of the Summon Abilities list (menu page, row widget, row index).
        {"AbilityDraw", "48 89 5C 24 20 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 D0 B8 30 01 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 20 45 33 ED 4D 63 F0 4C 8B FA 48 8B F1 4C 39 69 18 0F 84 ?? ?? ?? ?? 44 39 69 38"},
        // Using a command of the Summon list: "if (CanSummon(manager, member) && (CanPay(member, name, flag) ...))
        // Enqueue(menu, command, ..., target)".
        {"SummonUse", "8A 56 06 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 4C 8D 7E 38 44 8A 46 03 49 8B 17 8A 4E 06 E8 ?? ?? ?? ?? 84 C0 75 ?? E9 ?? ?? ?? ?? 8A 56 06 E8 ?? ?? ?? ?? 84 C0 74 ?? C5 F9 7F 75 E0 48 85 FF 74 05 F0 44 01 77 0C 48 8B 4D 30 4C 8D 4D E0 48 8B D6 E8 ?? ?? ?? ??"},
        // The manager's tick while a summon is leaving: "if (!leaving machine's tick) { clean up; SetMode(next, or 9) }".
        {"LeavingTick", "40 53 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B D9 48 81 C1 ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 74 06 48 83 C4 20 5B C3 48 8B CB E8 ?? ?? ?? ?? 83 7B ?? 00 BA 09 00 00 00 48 8B CB 0F 45 53 ?? 48 83 C4 20 5B E9"},
        // An action ends before it is marked as carried out: what it cost is given back (battle object, the command's row):
        // "if (ATB paid != 0) {...} if (MP paid != 0) { AddMp(MP paid); MP paid = 0; } ...".
        {"CostBack", "48 89 5C 24 10 48 89 74 24 18 57 B8 40 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 C5 F8 29 74 24 30 C5 F8 29 7C 24 20 C5 C0 57 FF C5 F8 2E B9 ?? ?? ?? ?? 48 8B F2 48 8B D9 0F 85 ?? ?? ?? ?? 8B 93 ?? ?? ?? ?? 85 D2 0F 85 ?? ?? ?? ??"},
    };
    enum OptionIndex { ManagerTick, StartGauge, SummonAgain, LimitDamage, SummonSetup, SummonSetupWait, ListFill, Perform,
                       RowDraw, EnoughMp, ReadyTick, AbilityPage, AbilityDraw, SummonUse, LeavingTick, CostBack, OptionCount };
    static_assert(std::size(OptionPatterns) == OptionCount);

    // One pattern's place; `why` says how many matched when it is not one.
    inline uintptr_t FindOption(uintptr_t base, OptionIndex i, std::string& why)
    {
        int count = 0;
        const uintptr_t at = FindGuarded(base, OptionPatterns[i].pattern, &count);
        if (!at && why.empty()) {
            char b[96];
            std::snprintf(b, sizeof(b), "pattern %s (%d matches)", OptionPatterns[i].name, count);
            why = b;
        }
        return at;
    }

    // ---- fight ----
    // SetMode(manager part, mode): "previous = mode; mode = new; ...".
    constexpr const char* SetModeShape = "8B 41 ?? 44 8B CA 89 41 ?? 33 C0 89 51 ?? 44 8B 91 ?? ?? ?? ??";
    // ClearSpent(manager part, spent): "spent = dl; for each ...".
    constexpr const char* ClearSpentShape = "48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 4C 89 68 20 55 41 56 41 57 48 8D 68 A1 B8 90 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 45 33 C0 88 91 ?? ?? ?? ??";
    // HideNote(id, shown): "if (id != -1) ...".
    constexpr const char* HideNoteShape = "83 F9 FF 74 26 B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 44 8A C2 8B D1 48 8B 0D ?? ?? ?? ?? 48 8B 49 50 E8 ?? ?? ?? ?? 48 83 C4 28 C3";
    // In StartGauge: "if (gauge machine->IsState(waiting for a stagger))".
    constexpr const char* StartGaugeWaits = "49 8D 9F ?? ?? ?? ?? B2 ?? 48 8B 03 48 8B CB FF 50 ?? 84 C0 74";
    // The first check in StartGauge: goes through the enemies in the fight.
    constexpr const char* EnemyCheckShape = "48 89 5C 24 08 57 B8 B0 18 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 A0 18 00 00 80 B9 ?? ?? ?? ?? 00 0F 85 ?? ?? ?? ?? 32 DB 48 8D 8C 24 80 00 00 00 E8 ?? ?? ?? ?? 48 63 8C 24 88 00 00 00 39 8C 24 98 18 00 00 7E ?? 48 8B 84 24 90 18 00 00";
    constexpr const char* EnemyCheckFree = "48 8D 8C 24 90 18 00 00 E8 ?? ?? ?? ?? 8A C3";
    // A machine's tick for the manager: "apply the queued state and tick it; return !IsState(ended)".
    constexpr const char* MachineRunShape = "40 53 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B D9 48 83 C1 10 48 8B D3 C5 F8 28 D1 E8 ?? ?? ?? ?? 48 8B 03 B2 ?? 48 8B CB FF 50 ?? 84 C0 0F 94 C0";
    // The second check in StartGauge: "in a Combat Simulator battle, has a summon been used?" (its battle's "simulator"
    // and "used" marks). The game clears the mark when a course starts.
    constexpr const char* SimulatorUsedShape = "48 8B 0D ?? ?? ?? ?? 32 C0 38 81 ?? ?? ?? ?? 74 06 8A 81 ?? ?? ?? ?? C3";
    // Every machine's SetState(state) starts like this (sites.hpp has the bar's in full); how it then looks the state up
    // differs with how many states a machine has.
    constexpr const char* AnySetStateShape = "8A 41 09 88 41 0A 33 C0 88 51 09 44 0F B6 C2 48 89 41 30 39 41 18 7E";
    // GameMode(): "switch (battle state)"; 2 in a battle. The HUD bar's show routine asks it too (sites.hpp).
    constexpr const char* GameModeShape = "48 8B 05 ?? ?? ?? ?? 48 8B 88 ?? ?? ?? ?? B8 02 00 00 00 0F B6 91 ?? ?? ?? ?? 2B D0 74";

    struct FightFound
    {
        uintptr_t tick = 0, start = 0, setMode = 0, clearSpent = 0, hideNote = 0, gameMode = 0, enemies = 0, enemiesFree = 0;
        uintptr_t points = 0, manager = 0;          // the globals: the summon points object, the summon manager
        uint32_t inner = 0, mode = 0, lastMode = 0; // the manager's part SetMode gets, and its fields
        uint32_t calls = 0, note = 0, spent = 0;    // points object fields; the "spent" mark in the manager's part
        uint32_t barMachine = 0, gaugeMachine = 0, leavingMachine = 0;  // machines, from the manager
        uintptr_t simulator = 0;                    // the global with the object that holds the simulator's mark
        uint32_t used = 0;                          // the mark: a summon was used in this course
        uint8_t waits = 0, isStateSlot = 0, setStateSlot = 0, ended = 0, restart = 0;
    };

    inline std::string ResolveFight(uintptr_t base, const GaugeFound& gauge, const BarFound& bar, FightFound& f)
    {
        std::string why;
        if (!gauge.global || !bar.global || !bar.show) return "the summon gauge or the summon manager was not found";
        f.tick = FindOption(base, ManagerTick, why);
        f.start = FindOption(base, StartGauge, why);
        const uintptr_t a = FindOption(base, SummonAgain, why), l = FindOption(base, LeavingTick, why);
        if (!why.empty()) return why;

        f.points = Rel32(a, 3, 7);
        f.manager = bar.global;
        f.inner = U8(a + 10);
        f.calls = U32(a + 13);
        f.spent = U32(a + 23);
        f.clearSpent = Rel32(a + 36, 1, 5);
        f.note = U32(a + 57);
        f.hideNote = Rel32(a + 63, 1, 5);
        f.barMachine = U8(a + 71);
        f.isStateSlot = U8(a + 79);
        f.restart = uint8_t(U32(a + 89));
        f.setMode = Rel32(a + 97, 1, 5);
        if (f.points != gauge.global || Rel32(f.start + 38, 3, 7) != gauge.global) return "another summon points object";
        if (int32_t(f.inner) != bar.inner || U8(a + 96) != f.inner || f.barMachine != f.inner + bar.machineBar)
            return "another part of the summon manager";
        if (!Scan::At(f.setMode, SetModeShape)) return "SetMode is not as expected";
        f.mode = U8(f.setMode + 2);
        f.lastMode = U8(f.setMode + 8);
        if (f.mode != bar.modeOff || U8(f.setMode + 13) != f.mode || U8(a + 48) != f.inner + f.mode)
            return "SetMode sets another field";
        if (!Scan::At(f.clearSpent, ClearSpentShape) || U32(f.clearSpent + 46) != f.spent) return "ClearSpent is not as expected";
        if (!Scan::At(f.hideNote, HideNoteShape)) return "HideNote is not as expected";
        if (f.isStateSlot != bar.isStateSlot || f.restart != 10) return "the restart is not as expected";

        const uintptr_t sim = U8(f.start + 0x41) == 0xE8 ? Rel32(f.start + 0x41, 1, 5) : 0;
        if (!sim || !Scan::At(sim, SimulatorUsedShape)) return "StartGauge asks for a used summon another way";
        f.simulator = Rel32(sim, 3, 7);
        f.used = U32(sim + 19);
        if (f.used > 0x4000) return "the simulator's mark is out of range";

        const uintptr_t run = Rel32(l + 25, 1, 5);
        if (!Scan::At(run, MachineRunShape) || U8(run + 44) != f.isStateSlot || U8(run + 38) != bar.ended || Rel32(l + 69, 1, 5) != f.setMode)
            return "a leaving summon is waited for another way";
        f.leavingMachine = f.inner + U32(l + 21);
        f.ended = bar.ended;
        f.setStateSlot = bar.setStateSlot;

        const uintptr_t w = Scan::FirstIn(f.start, 0x180, StartGaugeWaits);
        if (!w || U8(w + 17) != f.isStateSlot) return "StartGauge does not check the gauge machine";
        f.gaugeMachine = U32(w + 3);
        f.waits = U8(w + 8);
        const uintptr_t check = Rel32(f.start + 52, 1, 5);
        const uintptr_t freed = Scan::At(check, EnemyCheckShape) ? Scan::FirstIn(check, 0x100, EnemyCheckFree) : 0;
        if (!freed) return "StartGauge does not check the enemies";
        f.enemies = Rel32(check + 60, 1, 5);
        f.enemiesFree = Rel32(freed + 8, 1, 5);
        f.gameMode = Rel32(bar.show + 13, 1, 5);
        if (!Scan::At(f.gameMode, GameModeShape)) return "GameMode is not as expected";
        if (f.calls < 8 || f.calls > 0x1000 || f.note < 8 || f.note > 0x1000 || f.gaugeMachine > 0x1000 ||
            f.leavingMachine > 0x1000)
            return "field offsets out of range";
        return "";
    }

    // Where the manager's part keeps how long a summon can still be called, or 0.
    inline uint32_t FindReadyTime(uintptr_t base, const FightFound& fight, std::string& why)
    {
        const uintptr_t t = FindOption(base, ReadyTick, why);
        if (!t) return 0;
        const uint32_t at = U8(t + 46);
        if (Rel32(t + 78, 3, 7) == fight.points && U32(t + 87) == fight.calls && at >= 4 && at < 0x80 && !(at & 3)) return at;
        why = "the time to call a summon is counted another way";
        return 0;
    }

    // The list of enemies the game's own check builds on its stack: index, then heap pointer and count.
    constexpr size_t EnemyListSize = 0x1820, EnemyListIndex = 8, EnemyListHeap = 0x1810, EnemyListCount = 0x1818;

    // ---- pace ----
    struct PaceFound
    {
        uint32_t rowWait = 0, wait = 0, board = 0;   // the table row's wait; the controller's copy; its Blackboard
        uintptr_t key = 0, setFloat = 0;             // the "CoolDownTime" name; SetFloat(Blackboard, name*, value)
    };

    inline std::string ResolvePace(uintptr_t base, const Found& summon, PaceFound& f)
    {
        std::string why;
        const uintptr_t s = FindOption(base, SummonSetup, why), w = FindOption(base, SummonSetupWait, why);
        if (!why.empty()) return why;
        if (w < s || w - s > 0x300) return "the set-up is in two functions";
        f.rowWait = U32(s + 85);
        f.wait = U32(s + 91);
        if (U32(s + 70) != summon.offSpec) return "the set-up keeps the row in another field";
        f.board = U32(w + 3);
        if (U32(w + 11) != summon.offTime || U32(w + 24) != f.wait) return "the set-up uses other fields";
        f.key = Rel32(w + 28, 3, 7);
        f.setFloat = Rel32(w + 35, 1, 5);
        for (const uint32_t v : {f.rowWait, f.wait, f.board})
            if (v < 0x40 || v > 0x2000 || (v & 3)) return "field offsets out of range";
        return "";
    }

    // ---- damage ----
    // In LimitDamage: "battle = attacker's battle object; if (battle && OnPlayersSide(battle))".
    constexpr const char* LimitSide = "48 8B CF E8 ?? ?? ?? ?? 48 85 C0 74 14 48 8B CF E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 84 C0";
    constexpr const char* OnPlayersSideShape = "48 89 5C 24 08 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B F9 E8 ?? ?? ?? ?? 32 DB 84 C0 74 ?? B3 01";
    // Its first part: "if (party member != none) yes; if (this->IsSummon()) yes; ...".
    constexpr const char* PlayersSideShape = "48 89 5C 24 08 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 01 48 8B D9 FF 50 ?? 3C 10 75 ?? 48 8B 03 48 8B CB FF 90 ?? ?? ?? ?? 40 32 FF 84 C0 75";
    // The two limits, as doubles: 9,999 and 99,999.
    constexpr const char* Limit9999 = "48 B8 00 00 00 00 80 87 C3 40", * Limit99999 = "48 B8 00 00 00 00 F0 69 F8 40";
    // BattleOf(character): "part = character->battle; return part ? part->Object() : null".
    constexpr const char* BattleOfShape = "B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 89 ?? ?? ?? ?? 48 85 C9 74 0B 48 8B 01 48 83 C4 28 48 FF 60 ?? 33 C0 48 83 C4 28 C3";

    struct DamageFound
    {
        uintptr_t limit = 0, battleOf = 0;
        uint32_t summonSlot = 0;   // the battle object's virtual that is true for a summon only
    };

    inline std::string ResolveDamage(uintptr_t base, DamageFound& f)
    {
        std::string why;
        f.limit = FindOption(base, LimitDamage, why);
        if (!why.empty()) return why;
        if (!Scan::FirstIn(f.limit, 0x180, Limit9999) || !Scan::FirstIn(f.limit, 0x180, Limit99999))
            return "the limits are not 9,999 and 99,999";
        const uintptr_t s = Scan::FirstIn(f.limit, 0x100, LimitSide);
        if (!s) return "it does not check whose side the attacker is on";
        f.battleOf = Rel32(s + 3, 1, 5);
        if (Rel32(s + 16, 1, 5) != f.battleOf || !Scan::At(f.battleOf, BattleOfShape) || U32(f.battleOf + 16) != U32(f.limit + 49))
            return "the attacker's battle object is not as expected";
        const uintptr_t side = Rel32(s + 24, 1, 5);
        if (!Scan::At(side, OnPlayersSideShape)) return "the side check is not as expected";
        const uintptr_t players = Rel32(side + 22, 1, 5);
        if (!Scan::At(players, PlayersSideShape)) return "the summon check is not as expected";
        f.summonSlot = U32(players + 40);
        if (f.summonSlot < 8 || f.summonSlot > 0x1000 || (f.summonSlot & 7)) return "the summon check's slot is out of range";
        return "";
    }

    // ---- commands ----
    // The end of ListFill: its spare list entry is destroyed. An entry (0x178 bytes) is made, copied to the list's end
    // and destroyed with the game's own functions: EntryMake(entry), ListGrow(list) (room for its count),
    // EntryCopy(to, from), EntryFree(entry).
    constexpr const char* ListFillEnd = "48 8D 4C 24 50 E8 ?? ?? ?? ?? 48 8D 05";
    constexpr size_t CommandEntrySize = 0x178, CommandEntryStack = 0x50;
    constexpr const char* EntryMakeShape = "48 89 5C 24 08 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 8D 78 E8 48 8B D9 44 8B C7 4C 8D 0D ?? ?? ?? ?? 8B D7 48 83 C1 38 E8 ?? ?? ?? ?? 48 8D 4B 78";
    constexpr const char* ListGrowShape = "48 89 5C 24 08 48 89 74 24 10 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 63 79 08 33 F6 48 8B D9 B8 04 00 00 00 48 8B D7 39 71 0C";
    constexpr const char* EntryCopyShape = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 8B 02 48 8D 5A 78 89 01 48 8B E9 8B 42 04 48 8B F9 89 41 04 BE 08 00 00 00";
    constexpr const char* EntryFreeShape = "B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 83 C1 78 4C 8D 0D ?? ?? ?? ?? 8D 50 F8 44 8D 40 E0 48 83 C4 28 E9";
    // FindRow(out row, command name): looks the command up in BattleAbility.
    constexpr const char* FindRowShape = "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 41 54 41 55 41 56 41 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 33 F6 48 8D 2D";
    // The end of Perform: releases the target it was given.
    constexpr const char* PerformEnd = "48 8B CE E8 ?? ?? ?? ?? 4C 8D 9C 24 90 00 00 00";
    constexpr const char* ReleaseShape = "B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 49 08 48 85 C9 74 05 E8 ?? ?? ?? ?? 48 83 C4 28 C3";
    // In RowDraw: "enough ATB = Grey(page, name)" ...
    constexpr const char* DrawGrey = "48 8D 54 24 60 89 45 0C 48 8B CB E8 ?? ?? ?? ?? 8A 4B ?? 0F B6 C0 89 45 10 E8 ?? ?? ?? ??";
    // ... "FillRow(row values, widget, kind 0)" ...
    constexpr const char* DrawFill = "45 33 C9 48 8D 55 B0 4D 8B C4 E8 ?? ?? ?? ??";
    // ... and its texts: the row's name, and its help through a reader of its own.
    constexpr const char* DrawName = "49 8D 96 ?? ?? ?? ?? 4C 89 6C 24 50 48 8D 4C 24 68 4C 89 6C 24 58 E8 ?? ?? ?? ??";
    constexpr const char* DrawHelp = "48 8D 54 24 68 4C 89 6C 24 50 48 8D 4D 88 4C 89 6C 24 58 E8 ?? ?? ?? ??";
    // Text(out {pointer, length}, field): "field = {pointer (odd: half of it is the distance from the field), length
    // with its end mark}".
    constexpr const char* TextShape = "83 7A 08 00 4C 8B C1 74 24 48 8B 02 A8 01 74 06 48 D1 F8 48 03 C2 48 89 01 8B 42 08 8D 48 FF F7 D8 1B C0 23 C1 41 89 40 08 49 8B C0 C3";
    constexpr const char* HelpShape = "B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 4C 8B CA 48 8B 51 08 48 81 C2 ?? ?? ?? ?? 49 8B C9 E8 ?? ?? ?? ?? 49 8B C1 48 83 C4 28 C3";
    // Grey(page, name*): "has the page's party member the ATB the command needs?".
    constexpr const char* GreyShape = "40 53 B8 40 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 12 48 8B D9 48 8D 4C 24 20 E8 ?? ?? ?? ?? 48 8B 44 24 28 8A 4B ?? C5 FA 10 88 ?? ?? ?? ?? 48 83 C4 40 5B E9 ?? ?? ?? ??";
    constexpr const char* EnoughAtbShape = "40 53 B8 90 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 8A D1 33 C9 C5 F8 29 B4 24 ?? ?? ?? ?? C5 F8 28 F1 E8 ?? ?? ?? ?? 48 8B D8 48 85 C0 74 50";
    constexpr const char* EnoughAtbBattle = "48 8B CB E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 48 85 C0";
    // FillRow, and in it the call that writes the row's texts (row widget, row values, kind).
    constexpr const char* FillRowShape = "4D 85 C0 0F 84 ?? ?? ?? ?? 48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 55 41 56 41 57 48 8D 68 A1";
    constexpr const char* FillRowText = "45 8B C7 48 8D 4D 87 49 8B D6 E8 ?? ?? ?? ?? 49 8B D6 48 8D 4D 87 E8 ?? ?? ?? ??";
    constexpr const char* RowTextShape = "48 8B C4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8D 68 A1 B8 C0 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 C5 F8 29 B4 24 B0 00 00 00 48 8B F1 41 8B D8";
    // In it: "switch (kind) { case 1: if (shown) text = MP label + number (red without enough) }".
    constexpr const char* RowTextKind = "83 EB 01 74 ?? 83 EB 01 0F 84 ?? ?? ?? ?? 83 EB 01 0F 84 ?? ?? ?? ??";
    constexpr const char* RowTextMpShown = "41 38 7E 24 0F 84 ?? ?? ?? ?? BA 12 00 00 00";
    constexpr const char* RowTextMpValue = "41 8B 56 20 C5 F8 77 E8 ?? ?? ?? ??";
    constexpr const char* RowTextMpEnough = "41 39 7E 70 0F 84 ?? ?? ?? ??";
    constexpr uint32_t RowMp = 0x20, RowMpShown = 0x24, RowMpEnough = 0x70, RowKindMp = 1;
    // MpCost(name, row, battle object, no cost): "cost = row->MP; ...".
    constexpr const char* MpCostShape = "48 89 5C 24 08 48 89 6C 24 18 56 57 41 56 B8 40 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 42 08 45 8A F1 C5 F8 29 74 24 30 C5 F8 29 7C 24 20 49 8B F8 48 8B F2 8B A8 ?? ?? ?? ?? 48 8B D9 85 ED 7F";

    struct CommandFound
    {
        uintptr_t findRow = 0, listFill = 0, entryMake = 0, listGrow = 0, entryCopy = 0, entryFree = 0, perform = 0, release = 0;
        uintptr_t rowDraw = 0, grey = 0, fillRow = 0, rowText = 0, enoughMp = 0, mpCost = 0, character = 0, battleOf = 0;
        uint32_t mp = 0, atb = 0, type = 0, name = 0, help = 0;   // BattleAbility row fields
        uint32_t entryName = 0;                                  // a list entry's command name
        uint32_t pageMember = 0;                                 // the menu page's party member
        uintptr_t costBack = 0;
        uint32_t paidMp = 0;                                     // battle object: MP the current action took
    };

    inline std::string ResolveCommands(uintptr_t base, CommandFound& f)
    {
        std::string why;
        f.listFill = FindOption(base, ListFill, why);
        f.perform = FindOption(base, Perform, why);
        f.rowDraw = FindOption(base, RowDraw, why);
        f.enoughMp = FindOption(base, EnoughMp, why);
        if (!why.empty()) return why;

        f.entryMake = Rel32(f.listFill + 75, 1, 5);
        f.entryName = U32(f.listFill + 163) - uint32_t(CommandEntryStack);
        f.listGrow = Rel32(f.listFill + 190, 1, 5);
        f.entryCopy = Rel32(f.listFill + 210, 1, 5);
        if (!Scan::At(f.listFill + 226, ListFillEnd)) return "ListFill does not end as expected";
        f.entryFree = Rel32(f.listFill + 231, 1, 5);
        f.findRow = Rel32(f.listFill + 126, 1, 5);
        f.type = U32(f.listFill + 143);
        if (!Scan::At(f.entryMake, EntryMakeShape) || !Scan::At(f.listGrow, ListGrowShape) ||
            !Scan::At(f.entryCopy, EntryCopyShape) || !Scan::At(f.entryFree, EntryFreeShape) || f.entryName != 0x38)
            return "a list entry is not as expected";
        if (!Scan::At(f.findRow, FindRowShape)) return "FindRow is not as expected";
        const uintptr_t end = Scan::FirstIn(f.perform, 0x140, PerformEnd);
        if (!end) return "Perform does not end as expected";
        f.release = Rel32(end + 3, 1, 5);
        if (!Scan::At(f.release, ReleaseShape)) return "Perform releases its target another way";
        f.character = Rel32(f.perform + 51, 1, 5);

        const uintptr_t g = Scan::FirstIn(f.rowDraw, 0x480, DrawGrey), fill = Scan::FirstIn(f.rowDraw, 0x480, DrawFill);
        const uintptr_t n = Scan::FirstIn(f.rowDraw, 0x480, DrawName), h = Scan::FirstIn(f.rowDraw, 0x480, DrawHelp);
        if (!g || !fill || !n || !h || g > fill) return "a Summon row is drawn another way";
        f.name = U32(n + 3);
        if (!Scan::At(Rel32(n + 22, 1, 5), TextShape)) return "a row's name is stored another way";
        const uintptr_t help = Rel32(h + 19, 1, 5);
        if (!Scan::At(help, HelpShape) || Rel32(help + 30, 1, 5) != Rel32(n + 22, 1, 5)) return "a row's help is stored another way";
        f.help = U32(help + 23);
        f.grey = Rel32(g + 11, 1, 5);
        if (!Scan::At(f.grey, GreyShape) || Rel32(f.grey + 26, 1, 5) != f.findRow) return "a Summon row is greyed another way";
        f.pageMember = U8(f.grey + 38);
        if (U8(g + 18) != f.pageMember) return "the page's party member is in another field";
        f.atb = U32(f.grey + 43);
        const uintptr_t atb = Rel32(f.grey + 52, 1, 5);
        const uintptr_t battle = Scan::At(atb, EnoughAtbShape) ? Scan::FirstIn(atb, 0x80, EnoughAtbBattle) : 0;
        if (!battle || Rel32(atb + 32, 1, 5) != f.character) return "the ATB check is not as expected";
        f.battleOf = Rel32(battle + 3, 1, 5);
        if (!Scan::At(f.battleOf, BattleOfShape)) return "BattleOf is not as expected";

        const uintptr_t row = f.fillRow = Rel32(fill + 10, 1, 5);
        const uintptr_t text = Scan::At(row, FillRowShape) ? Scan::FirstIn(row, 0x640, FillRowText) : 0;
        if (!text) return "FillRow is not as expected";
        f.rowText = Rel32(text + 10, 1, 5);
        if (!Scan::At(f.rowText, RowTextShape)) return "RowText is not as expected";
        for (const char* part : {RowTextKind, RowTextMpShown, RowTextMpValue, RowTextMpEnough})
            if (!Scan::FirstIn(f.rowText, 0x590, part)) return "a row's MP is drawn another way";

        f.mpCost = Rel32(f.enoughMp + 125, 1, 5);
        if (!Scan::At(f.mpCost, MpCostShape)) return "MpCost is not as expected";
        f.mp = U32(f.mpCost + 54);
        for (const uint32_t v : {f.mp, f.atb, f.type, f.name, f.help})
            if (v < 0x20 || v > 0x800) return "row field offsets out of range";
        if (f.name == f.help || f.mp == f.atb) return "row fields overlap";

        f.costBack = FindOption(base, CostBack, why);
        if (!why.empty()) return why;
        f.paidMp = U32(f.costBack + 62);
        // "AddMp(battle object, MP paid); MP paid = 0", in the part it jumps to.
        const uintptr_t back = Rel32(f.costBack + 68, 2, 6);
        if (U32(f.costBack + 44) + 4 != f.paidMp || !Scan::At(back, "48 8B CB E8 ?? ?? ?? ?? C7 83 ?? ?? ?? ?? 00 00 00 00") ||
            U32(back + 10) != f.paidMp)
            return "an action's cost is given back another way";
        return "";
    }

    // ---- swap ----
    // The Summon Abilities page keeps its party member: "page's member = the menu's".
    constexpr const char* PageMember = "42 8A 44 02 66 88 43 ??";
    // In AbilityDraw: "enough ATB = AbilityGrey(page, name)" and "FillRow(row values, widget, kind 0)".
    constexpr const char* AbilityDrawGrey = "48 8D 54 24 20 48 8B CE E8 ?? ?? ?? ?? 84 C0 41 0F 95 C4";
    constexpr const char* AbilityDrawFill = "45 33 C9 89 45 E4 4D 8B C7 48 8D 55 80 E8 ?? ?? ?? ??";
    // AbilityGrey(page, name*): Grey's twin for this page.
    constexpr const char* AbilityGreyShape = "40 53 B8 50 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 12 48 8B D9 48 8D 4C 24 20 C5 F8 29 74 24 40 E8 ?? ?? ?? ?? 48 8B 44 24 28 83 CA FF 48 8B 4B 18 C5 FA 10 B0 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 85 C0 0F 85 ?? ?? ?? ?? 8A 4B ??";
    // CanSummon(manager, member): "... && Allowed(member) && Room(member) && no summon is out && calls < max ...".
    constexpr const char* CanSummonShape = "48 89 5C 24 08 57 B8 50 18 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 40 18 00 00 40 8A FA 48 8B D1 E8 ?? ?? ?? ?? 33 DB 84 C0 0F 85 ?? ?? ?? ?? 48 8B CA E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 40 8A D7 E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 40 8A D7 E8 ?? ?? ?? ??";
    // Allowed(-, member): "does this fight let the member's own summon in?".
    constexpr const char* AllowedShape = "48 89 4C 24 08 53 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 1D ?? ?? ?? ?? 48 8D 4C 24 30 E8 ?? ?? ?? ?? 48 8D 4C 24 30 E8 ?? ?? ?? ?? 85 43 ?? 0F 95 C0";
    // Room(-, member): "is this place large enough for the member's own summon?".
    constexpr const char* RoomShape = "48 8B C4 48 89 58 10 48 89 68 18 48 89 70 20 48 89 48 08 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 3D ?? ?? ?? ?? 48 8D 4C 24 30 E8 ?? ?? ?? ??";
    // OwnSummon(out name, member): the summon of the member's summon materia (its BattleSummonSpec name), or none.
    constexpr const char* OwnSummonShape = "40 53 B8 30 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B D9 48 8D 4C 24 58 E8 ?? ?? ?? ?? 48 8B 54 24 58";
    // CanPay(member, name, flag): the game's own check that the member can use the command now.
    constexpr const char* CanPayShape = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 B8 80 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B DA 41 0F B6 E8 8A D1 33 C9 E8 ?? ?? ?? ??";
    // In Enqueue: the request it makes from a command of the menu, and "Request(member, &request)".
    constexpr const char* RequestMake = "8A 47 03 BB 01 00 00 00 8B 4F 0C 88 45 C0 8A 47 04 88 45 D7 48 C7 45 A7 00 00 00 00 C6 45 BF 00 48 C7 45 C3 00 00 00 00 C7 45 CB 00 00 00 00 C6 45 CF 00 C7 45 D3 FF FF FF FF";
    constexpr const char* RequestSend = "8A 47 08 48 8D 55 A7 8A 4F 06 88 45 D0 E8 ?? ?? ?? ??";
    constexpr const char* RequestShape = "48 89 5C 24 08 55 56 57 B8 90 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B FA 40 8A F1 8A D1 33 C9 E8 ?? ?? ?? ??";
    constexpr const char* RequestPartner = "8A 57 29 80 FA 10 74";
    // A request, as those three have it: the command's name, a weak pointer to a target (none: the game picks it), and
    // flags that are off but for "no second party member" and a -1.
    constexpr size_t RequestSize = 0x38, RequestNoPartnerAt = 0x29, RequestMinusOneAt = 0x2C;
    constexpr uint8_t RequestNoPartner = 0x10;
    constexpr uint8_t PartyMembers = 0xF;   // members are 0 to 14; 15 and 16 stand for others and nobody

    struct SwapFound
    {
        uintptr_t abilityDraw = 0, abilityGrey = 0, canSummon = 0, allowed = 0, room = 0, ownSummon = 0, canPay = 0, request = 0;
        uint32_t pageList = 0;   // the page's list
    };

    inline std::string ResolveSwap(uintptr_t base, const FightFound& fight, const CommandFound& c, SwapFound& f)
    {
        std::string why;
        const uintptr_t page = FindOption(base, AbilityPage, why), use = FindOption(base, SummonUse, why);
        f.abilityDraw = FindOption(base, AbilityDraw, why);
        if (!why.empty()) return why;

        if (Rel32(page + 10, 1, 5) != c.listFill) return "the Summon Abilities page fills its list another way";
        f.pageList = U8(page + 3);
        const uintptr_t member = Scan::FirstIn(page - 0x60, 0x60, PageMember);
        if (!member || U8(member + 7) != c.pageMember || U8(page + 17) != f.pageList + 8)
            return "the Summon Abilities page keeps its party member in another field";

        const uintptr_t g = Scan::FirstIn(f.abilityDraw, 0x140, AbilityDrawGrey);
        const uintptr_t fill = Scan::FirstIn(f.abilityDraw, 0x300, AbilityDrawFill);
        if (!g || !fill || g > fill || Rel32(fill + 13, 1, 5) != c.fillRow) return "a Summon Abilities row is drawn another way";
        f.abilityGrey = Rel32(g + 8, 1, 5);
        if (!Scan::At(f.abilityGrey, AbilityGreyShape) || Rel32(f.abilityGrey + 32, 1, 5) != c.findRow ||
            U32(f.abilityGrey + 53) != c.atb || U8(f.abilityGrey + 73) != c.pageMember)
            return "a Summon Abilities row is greyed another way";

        if (Rel32(use + 3, 3, 7) != fight.manager) return "another summon manager";
        f.canSummon = Rel32(use + 10, 1, 5);
        if (!Scan::At(f.canSummon, CanSummonShape)) return "CanSummon is not as expected";
        f.allowed = Rel32(f.canSummon + 77, 1, 5);
        f.room = Rel32(f.canSummon + 93, 1, 5);
        if (!Scan::At(f.allowed, AllowedShape) || Rel32(f.allowed + 19, 3, 7) != fight.points ||
            !Scan::At(f.room, RoomShape) || Rel32(f.room + 33, 3, 7) != fight.points)
            return "CanSummon's checks are not as expected";
        f.ownSummon = Rel32(f.allowed + 31, 1, 5);
        if (!Scan::At(f.ownSummon, OwnSummonShape) || Rel32(f.room + 45, 1, 5) != f.ownSummon)
            return "OwnSummon is not as expected";
        f.canPay = Rel32(use + 37, 1, 5);
        if (!Scan::At(f.canPay, CanPayShape) || Rel32(f.canPay + 40, 1, 5) != c.character) return "CanPay is not as expected";
        const uintptr_t enqueue = Rel32(use + 89, 1, 5);
        const uintptr_t send = Scan::FirstIn(enqueue, 0x380, RequestMake) ? Scan::FirstIn(enqueue, 0x380, RequestSend) : 0;
        if (!send) return "a command is queued another way";
        f.request = Rel32(send + 13, 1, 5);
        if (!Scan::At(f.request, RequestShape) || Rel32(f.request + 31, 1, 5) != c.character ||
            !Scan::FirstIn(f.request, 0xA0, RequestPartner))
            return "Request is not as expected";
        return "";
    }

    inline std::string Describe(uintptr_t base, const FightFound& f)
    {
        char b[420];
        auto r = [&](uintptr_t va) { return (unsigned long long)(va ? va - base : 0); };
        std::snprintf(b, sizeof(b), "ManagerTick +0x%llx, StartGauge +0x%llx, SetMode +0x%llx, ClearSpent +0x%llx, HideNote "
                                    "+0x%llx, GameMode +0x%llx, enemies +0x%llx; mode +0x%x last +0x%x calls +0x%x note "
                                    "+0x%x spent +0x%x, machines bar +0x%x gauge +0x%x (waits in %u)",
                      r(f.tick), r(f.start), r(f.setMode), r(f.clearSpent), r(f.hideNote), r(f.gameMode), r(f.enemies), f.mode,
                      f.lastMode, f.calls, f.note, f.spent, f.barMachine, f.gaugeMachine, f.waits);
        return b;
    }
    inline std::string Describe(uintptr_t base, const PaceFound& f)
    {
        char b[200];
        std::snprintf(b, sizeof(b), "attack wait: row +0x%x, summon +0x%x, blackboard +0x%x, SetFloat +0x%llx, name +0x%llx",
                      f.rowWait, f.wait, f.board, (unsigned long long)(f.setFloat - base), (unsigned long long)(f.key - base));
        return b;
    }
    inline std::string Describe(uintptr_t base, const DamageFound& f)
    {
        char b[160];
        std::snprintf(b, sizeof(b), "LimitDamage +0x%llx, BattleOf +0x%llx, summon check in slot +0x%x",
                      (unsigned long long)(f.limit - base), (unsigned long long)(f.battleOf - base), f.summonSlot);
        return b;
    }
    inline std::string Describe(uintptr_t base, const CommandFound& f)
    {
        char b[640];
        auto r = [&](uintptr_t va) { return (unsigned long long)(va ? va - base : 0); };
        std::snprintf(b, sizeof(b), "FindRow +0x%llx, ListFill +0x%llx, EntryMake +0x%llx, ListGrow +0x%llx, EntryCopy +0x%llx, "
                                    "EntryFree +0x%llx, Perform +0x%llx, Release +0x%llx, RowDraw +0x%llx, Grey +0x%llx, RowText +0x%llx, EnoughMp +0x%llx, MpCost "
                                    "+0x%llx, Character +0x%llx, BattleOf +0x%llx; row fields mp +0x%x atb +0x%x type +0x%x "
                                    "name +0x%x help +0x%x, page member +0x%x; CostBack +0x%llx, paid MP +0x%x",
                      r(f.findRow), r(f.listFill), r(f.entryMake), r(f.listGrow), r(f.entryCopy), r(f.entryFree),
                      r(f.perform), r(f.release), r(f.rowDraw),
                      r(f.grey), r(f.rowText), r(f.enoughMp), r(f.mpCost), r(f.character), r(f.battleOf), f.mp, f.atb, f.type,
                      f.name, f.help, f.pageMember, r(f.costBack), f.paidMp);
        return b;
    }
    inline std::string Describe(uintptr_t base, const SwapFound& f)
    {
        char b[400];
        auto r = [&](uintptr_t va) { return (unsigned long long)(va ? va - base : 0); };
        std::snprintf(b, sizeof(b), "AbilityDraw +0x%llx, AbilityGrey +0x%llx, CanSummon +0x%llx, Allowed +0x%llx, Room +0x%llx, "
                                    "OwnSummon +0x%llx, CanPay +0x%llx, Request +0x%llx; page list +0x%x",
                      r(f.abilityDraw), r(f.abilityGrey), r(f.canSummon), r(f.allowed), r(f.room), r(f.ownSummon), r(f.canPay),
                      r(f.request), f.pageList);
        return b;
    }
}
