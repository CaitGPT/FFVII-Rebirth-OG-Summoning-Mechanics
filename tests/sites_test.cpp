// Offline test of native/src/sites.hpp, option_sites.hpp and slot_sites.hpp: runs the mod's own resolver (the code the game runs at start) over game
// executables, mapped as read-only images (nothing is executed), and checks what it finds.
//
//   sites_test.exe steam=<path to ff7rebirth_.exe> epic=<path to ff7rebirth_.exe>
//
// For "steam" and "epic" (1.005) it also compares the results with the values found by hand in each build. Any other
// label (a later build) only has to resolve, with the entry bytes the hooks need.
#include <Windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../native/src/slot_sites.hpp"

using namespace OGSM;

namespace
{
    struct Expected
    {
        const char* label;
        uint32_t timeUp, tick, dispatcher, requestReturn, setBehavior, summonerDown, partyDown, appearFinished, removeNow, allowOrders;
    };
    // Relative to the image base. The fields (state +0xBD0, time +0xC30 ...) are the same in both.
    constexpr Expected Known[] = {
        {"steam", 0xEB1BC0, 0xEB32BC, 0xEB30E4, 0x17FE204, 0x17FEA84, 0xBFC480, 0xEB1B04, 0x17FEBB8, 0x17FE250, 0x96A968},
        {"epic", 0xEB1BC0, 0xEB32BC, 0xEB30E4, 0x17FE214, 0x17FEA94, 0xBFC480, 0xEB1B04, 0x17FEBC8, 0x17FE260, 0x96A968},
    };
    // The summon gauge: GaugeFill and the global pointer to the summon points object. Fields: points +0xA0,
    // max +0xA4, rate +0xA8, count +0xAC in both.
    struct ExpectedGauge { const char* label; uint32_t fill, global; };
    constexpr ExpectedGauge KnownGauge[] = {
        {"steam", 0xB98118, 0x91D8478},
        {"epic", 0xB98118, 0x91D8458},
    };

    // The HUD summon bar: the summon manager's global, the "appeared" entry and the show routine, and its flag.
    struct ExpectedBar { const char* label; uint32_t global, appearedEntry, show, shownFlag; };
    constexpr ExpectedBar KnownBar[] = {
        {"steam", 0x91D8470, 0x838B80, 0x837870, 0x8F322D5},
        {"epic", 0x91D8450, 0x838B80, 0x837870, 0x8F32315},
    };

    int failures = 0;
    void Check(bool ok, const std::string& what)
    {
        if (!ok) { ++failures; std::printf("   FAIL %s\n", what.c_str()); }
    }

    // Sites::CheckMachine reads the running game's bar machine. Here it reads a stand-in: a machine whose vtable and
    // state table are copies of the game's (found in the file), with their pointers moved to where the file is mapped
    // (a file mapped as data gets no relocations).
    void CheckBarMachine(uintptr_t base, const Sites::BarFound& bf)
    {
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        const uint64_t preferred = nt->OptionalHeader.ImageBase;
        auto mapped = [&](uint64_t va) { return va ? uintptr_t(va - preferred + base) : 0; };
        // The "appeared" table entry: the one qword in the data sections holding the entry function's address.
        const uint64_t needle = bf.appearedEntry - base + preferred;
        uintptr_t entry = 0;
        int hits = 0;
        const auto* section = IMAGE_FIRST_SECTION(nt);
        for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
            if (section->Characteristics & IMAGE_SCN_MEM_EXECUTE) continue;
            const uintptr_t from = base + section->VirtualAddress;
            const size_t size = section->Misc.VirtualSize < section->SizeOfRawData ? section->Misc.VirtualSize : section->SizeOfRawData;
            for (uintptr_t p = from; p + 8 <= from + size; p += 8)
                if (*reinterpret_cast<const uint64_t*>(p) == needle) { entry = p - Sites::EntryEnter; ++hits; }
        }
        Check(hits == 1, "one table entry for the 'appeared' state (" + std::to_string(hits) + ")");
        if (hits != 1) return;
        // Its table: the nearest entries for the states the check needs, copied with mapped pointers.
        struct Entry { uint64_t state, enter, tick, other; };
        std::vector<Entry> table;
        for (uint32_t want : {uint32_t(bf.called), uint32_t(bf.appeared), 0x10u, uint32_t(bf.ended)}) {
            for (int d = 0; d <= 4; ++d) {
                bool got = false;
                for (int sign : {-1, 1}) {
                    const uintptr_t e = entry + intptr_t(sign * d) * Sites::EntrySize;
                    if (*reinterpret_cast<const uint32_t*>(e) != want) continue;
                    table.push_back({want, mapped(Sites::Q(e + Sites::EntryEnter)), mapped(Sites::Q(e + Sites::EntryTick)), 0});
                    got = true;
                    break;
                }
                if (got) break;
            }
        }
        Check(table.size() == 4, "the table's states near the 'appeared' entry");
        if (table.size() != 4) return;
        // Its vtable: SetState and IsState are each the one function of their shape.
        uintptr_t vtable[8]{};
        vtable[bf.setStateSlot / 8] = Scan::UniqueInText(base, Sites::MachineSetStateShape);
        vtable[bf.isStateSlot / 8] = Scan::UniqueInText(base, Sites::MachineIsStateShape);
        Check(vtable[bf.setStateSlot / 8] && vtable[bf.isStateSlot / 8], "SetState and IsState found");
        alignas(8) uint8_t machine[0x40]{};
        *reinterpret_cast<uintptr_t*>(machine) = uintptr_t(vtable);
        *reinterpret_cast<int32_t*>(machine + Sites::MachineCount) = int32_t(table.size());
        *reinterpret_cast<uintptr_t*>(machine + Sites::MachineTable) = uintptr_t(table.data());
        const Sites::BarMachine bm = Sites::CheckMachine(uintptr_t(machine), bf);
        Check(bm.why.empty(), "the bar machine: " + bm.why);
        Check(bm.out == 0x10, "the summon is out in state 16 (" + std::to_string(bm.out) + ")");
        if (bm.why.empty()) std::printf("   bar machine as expected: out state %u\n", bm.out);
        // And it refuses machines that are not as expected.
        std::vector<Entry> saved = table;
        table[2].enter = table[1].enter;   // "out" does something
        Check(!Sites::CheckMachine(uintptr_t(machine), bf).why.empty(), "refuses an 'out' state whose entry does something");
        table = saved;
        *reinterpret_cast<uintptr_t*>(machine + Sites::MachineTable) = uintptr_t(table.data());
        table[3].enter = table[1].tick;    // "ended" does not hide the bar
        Check(!Sites::CheckMachine(uintptr_t(machine), bf).why.empty(), "refuses an 'ended' state that does not hide the bar");
        table = saved;
        *reinterpret_cast<uintptr_t*>(machine + Sites::MachineTable) = uintptr_t(table.data());
        std::swap(vtable[bf.setStateSlot / 8], vtable[bf.isStateSlot / 8]);
        Check(!Sites::CheckMachine(uintptr_t(machine), bf).why.empty(), "refuses swapped virtuals");
    }

    // Summon materia in normal slots (slot_sites.hpp).
    void CheckSlots(uintptr_t base, const std::string& label, const Sites::SwapFound& swap)
    {
        for (int i = 0; i < Sites::SlotCount; ++i) {
            int count = 0;
            Scan::UniqueInText(base, Sites::SlotPatterns[i].pattern, &count);
            Check(count == 1, std::string("one place for ") + Sites::SlotPatterns[i].name + " (" + std::to_string(count) + ")");
        }
        Sites::SlotFound f;
        const std::string why = Sites::ResolveSlots(base, swap, f);
        Check(why.empty(), "resolve the slots group: " + why);
        if (!why.empty()) return;
        std::printf("   %s\n", Sites::Describe(base, f).c_str());
        Check(Scan::At(f.refresh, "48 89 5C 24 08") && Scan::At(f.equip, "48 89 5C 24 20") && Scan::At(f.start, "48 89 5C 24 08") &&
                  Scan::At(f.press[0], "48 89 5C 24 20") && Scan::At(f.press[1], "40 55 53 56 57") &&
                  Scan::At(swap.ownSummon, "40 53 B8 30 00 00 00") && Scan::At(swap.canPay, "48 89 5C 24 08"),
              "slots entry bytes for the hooks");
        Check(f.all[0] == 0x4E8 && f.summons[0] == 0x4F8 && f.all[1] == 0x4B0 && f.summons[1] == 0x4A0 && f.slot == 0xA4 &&
                  f.weapon == 0xC4 && f.armour == 0x7C && f.type == 0x126 && f.spec == 0x98 && f.slotCommand == 0x78 &&
                  f.slotLevel == 0x80 && f.slotValue == 0x84,
              "slots fields as found by hand");
        Check(Scan::At(f.tabs[0], "40 55 53 56 57") && Scan::At(f.tabs[1], "40 55 53 56 57") && f.tabRow[0] == 0x5F0 &&
                  f.tabLists[0] == 0x600 && f.tabSummons[0] == 0x660 && f.tabRow[1] == 0x588 && f.tabLists[1] == 0x598 &&
                  f.tabSummons[1] == 0x5F8 && Sites::U8(f.tabIcon[0]) == 5 && Sites::U8(f.tabIcon[1]) == 5,
              "the screens with tabs as found by hand");
        Check(f.shown == 0x7A0 && f.members0 == 0x5A0 && f.noted == 0x568, "what draws the slots as found by hand");
        // The two tables hold what the mod calls through them: a small function each, at every level.
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        const uint64_t preferred = nt->OptionalHeader.ImageBase;
        for (int i = 0; i < Sites::MateriaLevels; ++i)
            for (const uintptr_t table : {f.names, f.values}) {
                const uint64_t entry = Sites::Q(table + 16 * i);
                const bool inside = entry > preferred && entry < preferred + nt->OptionalHeader.SizeOfImage;
                Check(inside && Scan::At(uintptr_t(entry - preferred + base), Sites::TableEntryShape),
                      "a materia's table entry for level " + std::to_string(i + 1));
            }
        if (label == "steam") {
            auto rva = [&](uintptr_t va) { return uint32_t(va - base); };
            Check(rva(f.press[0]) == 0x35E1C3C && rva(f.press[1]) == 0x3685D78 && rva(f.grow) == 0x82E8B4 && rva(f.weaponSet) == 0x3D64520 &&
                      rva(f.armourSet) == 0x3D63300 && rva(f.refresh) == 0x3D82C08 && rva(f.equip) == 0x178E524 && rva(f.remove) == 0x178EB54 &&
                      rva(f.setOf) == 0x92B47C && rva(f.members) == 0x6FF46B0 && rva(f.recordOf) == 0x8053C4 && rva(f.keyName) == 0x805408 &&
                      rva(f.materiaRow) == 0x76A330 && rva(f.materiaTable) == 0x9062C70 && rva(f.names) == 0x616F730 &&
                      rva(f.values) == 0x616F780 && rva(f.start) == 0x837558 && rva(f.memberOf) == 0x9B2888 && rva(f.slotOf) == 0x92DE38 &&
                      rva(f.tabs[0]) == 0x1720F18 && rva(f.tabs[1]) == 0x3655798 && rva(f.tabIcon[0]) == 0x277754F &&
                      rva(f.tabIcon[1]) == 0x3661C41 && rva(f.tabFind) == 0x1606670 && rva(f.tabAdd) == 0x1721498 &&
                      rva(f.tabRowGrow) == 0x17216D0 && rva(f.pip[0]) == 0x95FECC && rva(f.pip[1]) == 0x366DF64 &&
                      rva(f.sockets) == 0x960D58 && rva(f.row) == 0x366CD70 && rva(f.weaponRow) == 0x7FFC04 &&
                      rva(f.armourRow) == 0x960128,
                  "slots group as found by hand");
        }
    }

    // The options' game code (option_sites.hpp).
    void CheckOptions(uintptr_t base, const std::string& label, const Sites::Found& f, const Sites::GaugeFound& gf,
                      const Sites::BarFound& bf)
    {
        for (int i = 0; i < Sites::OptionCount; ++i) {
            int count = 0;
            Scan::UniqueInText(base, Sites::OptionPatterns[i].pattern, &count);
            Check(count == 1, std::string("one place for ") + Sites::OptionPatterns[i].name + " (" + std::to_string(count) + ")");
        }
        const bool steam = label == "steam", epic = label == "epic";
        auto rva = [&](uintptr_t va) { return uint32_t(va - base); };
        Sites::FightFound ff;
        std::string why = Sites::ResolveFight(base, gf, bf, ff);
        Check(why.empty(), "resolve the fight group: " + why);
        if (why.empty()) {
            std::printf("   %s\n", Sites::Describe(base, ff).c_str());
            Check(Scan::At(ff.tick, "40 53 B8 30 00 00 00"), "manager tick entry bytes for the hook");
            Check(ff.inner == 8 && ff.mode == 0x2C && ff.lastMode == 0x30 && ff.calls == 0xFC && ff.note == 0x104 &&
                      ff.spent == 0x381 && ff.barMachine == 0x40 && ff.gaugeMachine == 0x190 && ff.waits == 11 && ff.restart == 10,
                  "fight fields as found by hand");
            if (steam)
                Check(rva(ff.tick) == 0xB97704 && rva(ff.start) == 0x12A06F0 && rva(ff.setMode) == 0x27D695C &&
                          rva(ff.clearSpent) == 0x8373E0 && rva(ff.hideNote) == 0x969FCC && rva(ff.gameMode) == 0x10D5270 &&
                          rva(ff.enemies) == 0xB76CA0 && rva(ff.enemiesFree) == 0x764EA8,
                      "fight group as found by hand");
        }
        Sites::PaceFound pf;
        why = Sites::ResolvePace(base, f, pf);
        Check(why.empty(), "resolve the pace group: " + why);
        if (why.empty()) {
            std::printf("   %s\n", Sites::Describe(base, pf).c_str());
            Check(pf.rowWait == 0xD0 && pf.wait == 0xC70 && pf.board == 0x300, "pace fields as found by hand");
            if (steam) Check(rva(pf.setFloat) == 0xA61D3C, "pace group as found by hand");
        }
        Sites::DamageFound df;
        why = Sites::ResolveDamage(base, df);
        Check(why.empty(), "resolve the damage group: " + why);
        if (why.empty()) {
            std::printf("   %s\n", Sites::Describe(base, df).c_str());
            Check(Scan::At(df.limit, "48 89 5C 24 08"), "LimitDamage entry bytes for the hook");
            Check(df.summonSlot == 0x90, "the summon check's slot as found by hand");
            if (steam) Check(rva(df.limit) == 0x151E544 && rva(df.battleOf) == 0x9B295C, "damage group as found by hand");
            if (epic) Check(rva(df.limit) == 0x151E554, "damage group as found by hand");
        }
        Sites::CommandFound cf;
        why = Sites::ResolveCommands(base, cf);
        Check(why.empty(), "resolve the command group: " + why);
        if (why.empty()) {
            std::printf("   %s\n", Sites::Describe(base, cf).c_str());
            Check(Scan::At(cf.perform, "48 89 5C 24 08") && Scan::At(cf.listFill, "48 89 5C 24 18") &&
                      Scan::At(cf.rowDraw, "48 89 5C 24 20") && Scan::At(cf.grey, "40 53 B8 40 00 00 00") &&
                      Scan::At(cf.rowText, "48 8B C4 48 89 58 10"),
                  "command entry bytes for the hooks");
            Check(cf.mp == 0x170 && cf.atb == 0x180 && cf.type == 0x19D && cf.name == 0x130 && cf.help == 0x110 &&
                      cf.pageMember == 0x50 && cf.entryName == 0x38 && cf.paidMp == 0x47C,
                  "command fields as found by hand");
            if (steam)
                Check(rva(cf.findRow) == 0x92D544 && rva(cf.listFill) == 0xD44814 && rva(cf.entryMake) == 0x11D73F8 &&
                          rva(cf.listGrow) == 0x11D74A0 && rva(cf.entryCopy) == 0xF82294 && rva(cf.entryFree) == 0x1973D74 &&
                          rva(cf.perform) == 0xD43AF4 && rva(cf.release) == 0x9772F8 &&
                          rva(cf.rowDraw) == 0x17A1F38 && rva(cf.grey) == 0x17A2750 && rva(cf.rowText) == 0xEC9FF0 &&
                          rva(cf.enoughMp) == 0x92D16C && rva(cf.mpCost) == 0x151EF1C && rva(cf.character) == 0x9AE1E8 &&
                          rva(cf.battleOf) == 0x9B295C && rva(cf.costBack) == 0x12A3E1C,
                      "command group as found by hand");
        }
        if (!ff.points || !cf.listFill) return;
        std::string ready;
        const uint32_t time = Sites::FindReadyTime(base, ff, ready);
        Check(time == 8, "the time to call a summon as found by hand (" + std::to_string(time) + ") " + ready);
        Sites::SwapFound sf;
        why = Sites::ResolveSwap(base, ff, cf, sf);
        Check(why.empty(), "resolve the swap group: " + why);
        if (why.empty()) {
            std::printf("   %s\n", Sites::Describe(base, sf).c_str());
            Check(Scan::At(sf.abilityDraw, "48 89 5C 24 20") && Scan::At(sf.abilityGrey, "40 53 B8 50 00 00 00"),
                  "swap entry bytes for the hooks");
            Check(sf.pageList == 0x30, "swap fields as found by hand");
            if (steam)
                Check(rva(sf.abilityDraw) == 0xD43C28 && rva(sf.abilityGrey) == 0xD44384 && rva(sf.canSummon) == 0x80310C &&
                          rva(sf.allowed) == 0x803558 && rva(sf.room) == 0xBF2B3C && rva(sf.ownSummon) == 0x805230 &&
                          rva(sf.canPay) == 0x895C58 && rva(sf.request) == 0x13FEBEC,
                      "swap group as found by hand");
            CheckSlots(base, label, sf);
        }
    }

    void Run(const std::string& label, const std::wstring& path)
    {
        std::printf("== %s\n", label.c_str());
        HMODULE h = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE | LOAD_LIBRARY_AS_DATAFILE);
        if (!h) { Check(false, "could not map the file (error " + std::to_string(GetLastError()) + ")"); return; }
        const uintptr_t base = uintptr_t(h) & ~uintptr_t(3);
        Sites::Found f;
        const std::string why = Sites::Resolve(base, f);
        Check(why.empty(), "resolve: " + why);
        if (why.empty()) {
            std::printf("   %s\n", Sites::Describe(base, f).c_str());
            Check(Scan::At(f.timeUp, "48 8B C4 48 89 58 10"), "TimeUp entry bytes for the hook");
            Check(Scan::At(f.tick, "48 89 5C 24 08"), "Tick entry bytes for the hook");
            Check(f.offState == 0xBD0 && f.offPrev == 0xBD1 && f.offTime == 0xC30 && f.offFrozen == 0xC44 &&
                      f.offReason == 0xD70 && f.offSpec == 0xBE0 && f.offSpecType == 0xD9 && f.offUltBegun == 0xD5C &&
                      f.offAppeared == 0xC48 && f.timeUpSlot == 0xB80,
                  "fields as found by hand");
            for (const Expected& e : Known) {
                if (label != e.label) continue;
                auto rva = [&](uintptr_t va) { return uint32_t(va - base); };
                Check(rva(f.timeUp) == e.timeUp && rva(f.tick) == e.tick && rva(f.dispatcher) == e.dispatcher &&
                          rva(f.requestReturn) == e.requestReturn && rva(f.setBehavior) == e.setBehavior &&
                          rva(f.summonerDown) == e.summonerDown && rva(f.partyDown) == e.partyDown &&
                          rva(f.appearFinished) == e.appearFinished && rva(f.removeNow) == e.removeNow && rva(f.allowOrders) == e.allowOrders && f.offRemoveAfter == 0xD48 &&
                          Scan::At(f.removeNow, "48 89 5C 24 08"),
                      "functions as found by hand in " + label);
            }
        }
        Sites::BodyFound body;
        const std::string body_why = Sites::ResolveBody(base, body);
        Check(body_why.empty(), "resolve the summon's body: " + body_why);
        if (body_why.empty()) {
            std::printf("   %s\n", Sites::DescribeBody(base, body).c_str());
            Check(body.offMover == 0x4B8 && body.slotMover == 0x118, "the mover as found by hand");
            if (label == "steam")
                Check(body.putAway - base == 0xA5064C && body.release - base == 0xBF9050 && body.unset - base == 0x123EBA4, "the body functions as found by hand in steam");
        }
        Sites::GaugeFound gf;
        const std::string gwhy = Sites::ResolveGauge(base, gf);
        Check(gwhy.empty(), "resolve the gauge: " + gwhy);
        if (gwhy.empty()) {
            std::printf("   %s\n", Sites::DescribeGauge(base, gf).c_str());
            Check(Scan::At(gf.fill, "48 89 5C 24 08"), "GaugeFill entry bytes for the hook");
            Check(gf.offPoints == 0xA0 && gf.offMax == 0xA4 && gf.offRate == 0xA8 && gf.offCount == 0xAC,
                  "gauge fields as found by hand");
            for (const ExpectedGauge& e : KnownGauge) {
                if (label != e.label) continue;
                Check(uint32_t(gf.fill - base) == e.fill && uint32_t(gf.global - base) == e.global,
                      "gauge as found by hand in " + label);
            }
        }
        Sites::BarFound bf;
        const std::string bwhy = Sites::ResolveBar(base, bf);
        Check(bwhy.empty(), "resolve the summon bar: " + bwhy);
        if (bwhy.empty()) {
            std::printf("   %s\n", Sites::DescribeBar(base, bf).c_str());
            Check(bf.inner == 8 && bf.modeOff == 0x2C && bf.modeBar == 7 && bf.machineBar == 0x38 && bf.called == 14 &&
                      bf.appeared == 15 && bf.ended == 2 && bf.isStateSlot == 0x28 && bf.setStateSlot == 0x20,
                  "bar fields as found by hand");
            for (const ExpectedBar& e : KnownBar) {
                if (label != e.label) continue;
                auto rva = [&](uintptr_t va) { return uint32_t(va - base); };
                Check(rva(bf.global) == e.global && rva(bf.appearedEntry) == e.appearedEntry && rva(bf.show) == e.show &&
                          rva(bf.shownFlag) == e.shownFlag,
                      "bar as found by hand in " + label);
            }
            if (gwhy.empty())
                Check(Sites::Rel32(bf.appearedEntry + 23, 3, 7) == gf.global, "the 'appeared' entry reads the summon points object");
            CheckBarMachine(base, bf);
        }
        if (why.empty() && gwhy.empty() && bwhy.empty()) CheckOptions(base, label, f, gf, bf);
        FreeLibrary(h);
    }
}

int wmain(int argc, wchar_t** argv)
{
    if (argc < 2) {
        std::printf("usage: sites_test label=<ff7rebirth_.exe> ...\n");
        return 2;
    }
    for (int i = 1; i < argc; ++i) {
        const std::wstring arg = argv[i];
        const size_t eq = arg.find(L'=');
        if (eq == std::wstring::npos) { Check(false, "argument without a label"); continue; }
        std::string label;
        for (wchar_t ch : arg.substr(0, eq)) label += char(ch);
        Run(label, arg.substr(eq + 1));
    }
    std::printf("sites test: %d failed\n", failures);
    return failures ? 1 : 0;
}
