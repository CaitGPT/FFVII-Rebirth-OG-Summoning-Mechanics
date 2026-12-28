// OG Summoning Mechanics: everything the mod uses in the game's code, found in one go in a clean copy of the game's EXE.
//
// The EXE is mapped a second time as a read-only image (nothing in it runs) and the resolvers of sites.hpp, option_sites.hpp and
// slot_sites.hpp work on that, so hooks other mods have already put into the running game don't matter. What they find is then moved
// to where the running game has it.
#pragma once

#include "slot_sites.hpp"

#include <type_traits>
#include <vector>

namespace OGSM::Sites
{
    struct All
    {
        Found summons;
        BodyFound body;
        GaugeFound gauge;
        BarFound bar;
        FightFound fight;
        uint32_t readyTime = 0;   // where the manager's part keeps how long a summon can be called; 0: unknown
        PaceFound pace;
        DamageFound damage;
        CommandFound command;
        SwapFound swap;
        SlotFound slots;
        struct { std::string map, summons, body, gauge, bar, fight, readyTime, pace, damage, command, swap, slots; } why;   // "" when found
        std::vector<std::string> log;
    };

    // Every address in `f` that lies in the image at `from` becomes the same place in the image at `to`. The structs hold nothing but
    // addresses (8 bytes, on 8) and small numbers, and no two small numbers side by side make an address.
    template <class T> void MoveTo(T& f, uintptr_t from, size_t size, uintptr_t to)
    {
        static_assert(std::is_trivially_copyable_v<T> && alignof(T) == 8);
        for (size_t at = 0; at + 8 <= sizeof(T); at += 8) {
            uintptr_t v;
            std::memcpy(&v, reinterpret_cast<const uint8_t*>(&f) + at, 8);
            if (v < from || v >= from + size) continue;
            v = v - from + to;
            std::memcpy(reinterpret_cast<uint8_t*>(&f) + at, &v, 8);
        }
    }

    inline void FindIn(uintptr_t base, All& a)
    {
        const auto note = [&](const std::string& why, auto describe) { if (why.empty()) a.log.push_back("found: " + describe()); };
        a.why.summons = Resolve(base, a.summons);
        note(a.why.summons, [&] { return Describe(base, a.summons); });
        a.why.bar = ResolveBar(base, a.bar);
        note(a.why.bar, [&] { return DescribeBar(base, a.bar); });
        a.why.gauge = ResolveGauge(base, a.gauge);
        note(a.why.gauge, [&] { return DescribeGauge(base, a.gauge); });
        a.why.fight = ResolveFight(base, a.gauge, a.bar, a.fight);
        note(a.why.fight, [&] { return Describe(base, a.fight); });
        if (a.why.fight.empty()) a.readyTime = FindReadyTime(base, a.fight, a.why.readyTime);
        const std::string none = a.why.summons.empty() ? "" : "the summon code was not found";
        a.why.body = none.empty() ? ResolveBody(base, a.body) : none;
        note(a.why.body, [&] { return DescribeBody(base, a.body); });
        if (!a.why.body.empty()) a.body = {};
        a.why.pace = none.empty() ? ResolvePace(base, a.summons, a.pace) : none;
        note(a.why.pace, [&] { return Describe(base, a.pace); });
        a.why.damage = ResolveDamage(base, a.damage);
        note(a.why.damage, [&] { return Describe(base, a.damage); });
        a.why.command = ResolveCommands(base, a.command);
        note(a.why.command, [&] { return Describe(base, a.command); });
        a.why.swap = !a.why.command.empty() ? "the commands were not found" : !a.why.fight.empty() ? "the summon manager was not found"
                                                                                               : ResolveSwap(base, a.fight, a.command, a.swap);
        note(a.why.swap, [&] { return Describe(base, a.swap); });
        a.why.slots = a.why.swap.empty() ? ResolveSlots(base, a.swap, a.slots) : "swapping summons is off";
        note(a.why.slots, [&] { return Describe(base, a.slots); });
    }

    // Looks in the EXE file at `path` and gives the addresses for the game that runs at `game`. False when the file can't be mapped.
    inline bool FindAll(const wchar_t* path, uintptr_t game, All& a)
    {
        // Mapped by hand: LoadLibraryEx may answer with the EXE that is already running.
        const HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        const HANDLE image = file == INVALID_HANDLE_VALUE ? nullptr : CreateFileMappingW(file, nullptr, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE, 0, 0, nullptr);
        const void* view = image ? MapViewOfFile(image, FILE_MAP_READ, 0, 0, 0) : nullptr;
        if (!view) a.why.map = "the game's EXE could not be read (error " + std::to_string(GetLastError()) + ")";
        if (image) CloseHandle(image);
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
        if (!view) return false;
        const uintptr_t base = uintptr_t(view);
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        const size_t size = nt->OptionalHeader.SizeOfImage;
        FindIn(base, a);
        const auto move = [&](auto&... found) { (MoveTo(found, base, size, game), ...); };
        move(a.summons, a.body, a.gauge, a.bar, a.fight, a.pace, a.damage, a.command, a.swap, a.slots);
        UnmapViewOfFile(view);
        return true;
    }
}
