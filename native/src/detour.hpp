// OG Summoning Mechanics: a function-entry hook (5-byte jump) with a trampoline for the original.
//
// The entry's first instructions are checked byte for byte before anything is written, and they must be position
// independent (no RIP-relative operands): they are copied as they are into the trampoline, followed by a jump back.
// The jump at the entry goes to a stub on a page within rel32 reach, which jumps on to the hook in this DLL.
// Hooks are installed at start-up, before any battle, and removed when the mod unloads.
#pragma once

#include <Windows.h>
#include <cstdint>
#include <cstring>
#include <string>

#include "scan.hpp"

namespace OGSM::Detour
{
    struct Hook
    {
        uintptr_t target = 0;
        size_t length = 0;          // bytes overwritten at the entry
        uint8_t saved[16]{};
        uint8_t* trampoline = nullptr;
        bool installed = false;
    };

    // A page within rel32 reach of `near_va`, searched downward then upward from it.
    inline uint8_t* AllocNear(uintptr_t near_va)
    {
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        const uintptr_t gran = si.dwAllocationGranularity;
        const uintptr_t span = 0x7FF00000;
        const uintptr_t lowest = near_va > span ? near_va - span : gran;
        const uintptr_t highest = near_va + span;
        for (uintptr_t a = (near_va & ~(gran - 1)) - gran; a > lowest; a -= gran) {
            MEMORY_BASIC_INFORMATION mbi{};
            if (!VirtualQuery(reinterpret_cast<void*>(a), &mbi, sizeof(mbi)) || mbi.State != MEM_FREE) continue;
            if (void* p = VirtualAlloc(reinterpret_cast<void*>(a), 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE))
                return static_cast<uint8_t*>(p);
        }
        for (uintptr_t a = (near_va & ~(gran - 1)) + gran; a < highest; a += gran) {
            MEMORY_BASIC_INFORMATION mbi{};
            if (!VirtualQuery(reinterpret_cast<void*>(a), &mbi, sizeof(mbi)) || mbi.State != MEM_FREE) continue;
            if (void* p = VirtualAlloc(reinterpret_cast<void*>(a), 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE))
                return static_cast<uint8_t*>(p);
        }
        return nullptr;
    }

    inline bool Reach(uintptr_t from_end, uintptr_t to)
    {
        const intptr_t d = intptr_t(to) - intptr_t(from_end);
        return d >= INT32_MIN && d <= INT32_MAX;
    }

    inline bool WriteCode(uintptr_t at, const void* bytes, size_t n)
    {
        DWORD old = 0;
        if (!VirtualProtect(reinterpret_cast<void*>(at), n, PAGE_EXECUTE_READWRITE, &old)) return false;
        memcpy(reinterpret_cast<void*>(at), bytes, n);
        VirtualProtect(reinterpret_cast<void*>(at), n, old, &old);
        FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(at), n);
        return true;
    }

    // Stubs and trampolines share one page near the game; `used` counts its bytes.
    struct Page
    {
        uint8_t* base = nullptr;
        size_t used = 0;
        uint8_t* Take(size_t n)
        {
            if (!base || used + n > 0x1000) return nullptr;
            uint8_t* p = base + used;
            used += (n + 15) & ~size_t(15);
            return p;
        }
    };

    // Hooks `target`, whose first bytes must be exactly `entry` (hex, no wildcards) and whose first `length` bytes are
    // whole, position-independent instructions (length >= 5). `*original` receives the trampoline.
    inline std::string Install(Hook& h, Page& page, uintptr_t target, const char* entry, size_t length, void* hook, void** original)
    {
        if (length < 5 || length > sizeof(h.saved)) return "bad length";
        if (!Scan::At(target, entry)) return "entry bytes differ";
        if (!page.base) {
            page.base = AllocNear(target);
            if (!page.base) return "no memory near the game";
        }
        uint8_t* stub = page.Take(14);
        uint8_t* tramp = page.Take(length + 5);
        if (!stub || !tramp) return "stub page full";
        if (!Reach(target + 5, uintptr_t(stub)) || !Reach(uintptr_t(tramp) + length + 5, target + length))
            return "stub page out of reach";

        // stub: jmp qword ptr [rip+0]; dq hook
        stub[0] = 0xFF; stub[1] = 0x25; memset(stub + 2, 0, 4);
        const uint64_t to = uint64_t(uintptr_t(hook));
        memcpy(stub + 6, &to, 8);
        // trampoline: the original first instructions, then jmp back
        memcpy(h.saved, reinterpret_cast<const void*>(target), length);
        memcpy(tramp, h.saved, length);
        tramp[length] = 0xE9;
        const int32_t back = int32_t(intptr_t(target + length) - intptr_t(uintptr_t(tramp) + length + 5));
        memcpy(tramp + length + 1, &back, 4);
        FlushInstructionCache(GetCurrentProcess(), page.base, 0x1000);

        h.target = target;
        h.length = length;
        h.trampoline = tramp;
        *original = tramp;
        // the entry: jmp stub, then int3 padding up to `length`
        uint8_t patch[16];
        memset(patch, 0xCC, sizeof(patch));
        patch[0] = 0xE9;
        const int32_t rel = int32_t(intptr_t(uintptr_t(stub)) - intptr_t(target + 5));
        memcpy(patch + 1, &rel, 4);
        if (!WriteCode(target, patch, length)) return "could not write the entry";
        h.installed = true;
        return "";
    }

    inline void Remove(Hook& h)
    {
        if (!h.installed) return;
        WriteCode(h.target, h.saved, h.length);
        h.installed = false;
    }
}
