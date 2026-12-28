// Offline test of native/src/find.hpp with the Rebirth mod base:   find_test.exe <ff7rebirth_.exe>
//
// Loads the game's EXE as Windows would (its code isn't run), changes the first bytes of three functions as another mod's hooks would,
// then finds everything as the mod does when the game starts, and checks that each function the mod hooks is found where the loaded EXE
// has it and that the mod base can hook it. One EXE per run, since the mod base keeps the file it reads.
#include <rb.h>
#include "../native/src/find.hpp"
#include <cstdio>

#include "src/internal.h"
using namespace OGSM;

static int failures = 0;
static void Check(bool ok, const std::string& what)
{
    if (!ok) { ++failures; std::printf("   FAIL %s\n", what.c_str()); }
}

int wmain(int count, wchar_t** arguments)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (count < 2) return 2;
    const HMODULE game = LoadLibraryExW(arguments[1], nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!game) { std::printf("   FAIL could not load the EXE (error %lu)\n", GetLastError()); return 1; }
    const uintptr_t base = uintptr_t(game);
    rb::exe = base;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const size_t size = nt->OptionalHeader.SizeOfImage;

    Sites::All a;
    ULONGLONG from = GetTickCount64();
    Check(Sites::FindAll(arguments[1], base, a), "map the EXE: " + a.why.map);
    std::printf("   found in %llu ms\n", GetTickCount64() - from);
    if (failures) return 1;
    for (const std::string& why : {a.why.summons, a.why.body, a.why.gauge, a.why.bar, a.why.fight, a.why.readyTime, a.why.pace, a.why.damage,
                                   a.why.command, a.why.swap, a.why.slots})
        Check(why.empty(), why);
    Check(a.log.size() == 10, "a line for each group (" + std::to_string(a.log.size()) + ")");

    const struct { const char* name; uintptr_t at; const char* entry; } hooks[] = {
        {"TimeUp", a.summons.timeUp, "48 8B C4 48 89 58 10"}, {"Tick", a.summons.tick, "48 89 5C 24 08"},
        {"RemoveNow", a.summons.removeNow, "48 89 5C 24 08"}, {"GaugeFill", a.gauge.fill, "48 89 5C 24 08"},
        {"ManagerTick", a.fight.tick, "40 53 B8 30 00 00 00"}, {"LimitDamage", a.damage.limit, "48 89 5C 24 08"},
        {"RowDraw", a.command.rowDraw, "48 89 5C 24 20"}, {"RowText", a.command.rowText, "48 8B C4 48 89 58 10"},
        {"Grey", a.command.grey, "40 53 B8 40 00 00 00"}, {"CostBack", a.command.costBack, "48 89 5C 24 10"},
        {"Perform", a.command.perform, "48 89 5C 24 08"}, {"ListFill", a.command.listFill, "48 89 5C 24 18"},
        {"AbilityGrey", a.swap.abilityGrey, "40 53 B8 50 00 00 00"}, {"AbilityDraw", a.swap.abilityDraw, "48 89 5C 24 20"},
        {"SocketsRefresh", a.slots.refresh, "48 89 5C 24 08"}, {"SummonEquip", a.slots.equip, "48 89 5C 24 20"},
        {"OwnSummon", a.swap.ownSummon, "40 53 B8 30 00 00 00"}, {"CanPay", a.swap.canPay, "48 89 5C 24 08"},
        {"StartSummon", a.slots.start, "48 89 5C 24 08"}, {"MenuPress", a.slots.press[0], "48 89 5C 24 20"},
        {"PartyMenuPress", a.slots.press[1], "40 55 53 56 57"}, {"Tabs", a.slots.tabs[0], "40 55 53 56 57"},
        {"QuickTabs", a.slots.tabs[1], "40 55 53 56 57"}};
    for (const auto& h : hooks) {
        const bool inside = h.at > base && h.at < base + size;
        Check(inside && Scan::At(h.at, h.entry), std::string(h.name) + " is where the loaded EXE has it");
        uint8_t file[16]{};
        Check(inside && rb::FileBytes(h.at, file, sizeof(file)) && Scan::Matches(file, Scan::Parse(h.entry)), std::string(h.name) + ": the file's bytes");
        Check(inside && rb::Untouched(h.at, 16) && rb::Movable(h.at), std::string(h.name) + " can be hooked");
    }
    // Data the mod reads or writes must be in the loaded EXE too, not in the copy that is gone by now.
    for (const uintptr_t at : {a.gauge.global, a.bar.global, a.bar.shownFlag, a.fight.points, a.fight.manager, a.pace.key, a.slots.names,
                               a.slots.values, a.slots.materiaTable, a.slots.tabIcon[0], a.slots.tabIcon[1]})
        Check(at > base && at < base + size, "data in the loaded EXE");
    Check(Sites::U8(a.slots.tabIcon[0]) == 5 && Sites::U8(a.slots.tabIcon[1]) == 5, "the tab's icon in the loaded EXE");
    uint64_t entry = 0;
    Check(rb::Read(reinterpret_cast<const void*>(a.slots.names), &entry) && entry > base && entry < base + size, "the loaded EXE's own table of levels");

    // With other mods' hooks already in: the same answers.
    for (const uintptr_t at : {a.summons.timeUp, a.command.perform, a.slots.refresh}) {
        DWORD old;
        VirtualProtect(reinterpret_cast<void*>(at), 5, PAGE_EXECUTE_READWRITE, &old);
        std::memcpy(reinterpret_cast<void*>(at), "\xE9\x00\x10\x00\x00", 5);
    }
    Sites::All b;
    Check(Sites::FindAll(arguments[1], base, b), "map the EXE again");
    Check(b.log == a.log && b.summons.timeUp == a.summons.timeUp && b.command.perform == a.command.perform && b.slots.refresh == a.slots.refresh,
          "the same places with other mods' hooks in");
    std::printf("find test: %d failed\n", failures);
    return failures ? 1 : 0;
}
