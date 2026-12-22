// OG Summoning Mechanics: find code in the running game by a byte pattern ("48 8B 05 ?? ?? ?? ??", ?? = any byte).
// Same scan as No Popups' native part, Materia Loadouts' loader flush and Junon Colosseum's foyer helper.
#pragma once
#include <Windows.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace OGSM::Scan
{
    inline std::vector<int> Parse(const char* pattern)
    {
        std::vector<int> want;
        for (const char* p = pattern; *p;) {
            if (*p == ' ') { ++p; continue; }
            if (*p == '?') { want.push_back(-1); while (*p == '?') ++p; continue; }
            want.push_back(int(strtoul(p, nullptr, 16)));
            while (*p && *p != ' ') ++p;
        }
        return want;
    }

    inline bool Matches(const uint8_t* p, const std::vector<int>& want)
    {
        for (size_t k = 0; k < want.size(); ++k)
            if (want[k] >= 0 && p[k] != uint8_t(want[k])) return false;
        return true;
    }

    // .text of the image at `base`: start and size, or {nullptr, 0}.
    inline std::pair<const uint8_t*, size_t> Text(uintptr_t base)
    {
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
        const auto* section = IMAGE_FIRST_SECTION(nt);
        for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section)
            if (memcmp(section->Name, ".text", 5) == 0)
                return {reinterpret_cast<const uint8_t*>(base) + section->VirtualAddress, section->Misc.VirtualSize};
        return {nullptr, 0};
    }

    // The one place in .text where the pattern matches (an absolute address), or 0 for none; `count` says how many
    // matched (0, 1 or 2 for "more than one").
    inline uintptr_t UniqueInText(uintptr_t base, const char* pattern, int* count = nullptr)
    {
        if (count) *count = 0;
        const std::vector<int> want = Parse(pattern);
        const auto [start, size] = Text(base);
        if (!start || want.empty() || want[0] < 0 || want.size() > size) return 0;
        const uint8_t* last = start + size - want.size();
        uintptr_t found = 0;
        int n = 0;
        for (const uint8_t* p = start; p <= last; ++p) {
            p = static_cast<const uint8_t*>(memchr(p, want[0], size_t(last - p) + 1));
            if (!p) break;
            if (Matches(p, want)) {
                if (++n > 1) { if (count) *count = n; return 0; }
                found = uintptr_t(p);
            }
        }
        if (count) *count = n;
        return found;
    }

    // Guarded matching over a raw pattern (no C++ objects here, so __try is allowed).
    inline uintptr_t FirstInRaw(uintptr_t from, size_t span, const int* want, size_t n)
    {
        __try {
            for (uintptr_t p = from; p + n <= from + span; ++p) {
                size_t k = 0;
                while (k < n && (want[k] < 0 || reinterpret_cast<const uint8_t*>(p)[k] == uint8_t(want[k]))) ++k;
                if (k == n) return p;
            }
        } __except (1) {}
        return 0;
    }

    // Does the pattern match exactly at `at`?
    inline bool At(uintptr_t at, const char* pattern)
    {
        const std::vector<int> want = Parse(pattern);
        return !want.empty() && FirstInRaw(at, want.size(), want.data(), want.size()) == at;
    }

    // The first place in [from, from + span) where the pattern matches, or 0.
    inline uintptr_t FirstIn(uintptr_t from, size_t span, const char* pattern)
    {
        const std::vector<int> want = Parse(pattern);
        if (want.empty() || span < want.size()) return 0;
        return FirstInRaw(from, span, want.data(), want.size());
    }
}
