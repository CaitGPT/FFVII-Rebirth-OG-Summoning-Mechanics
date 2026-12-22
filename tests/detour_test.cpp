// Offline test of native/src/detour.hpp: hooks two small machine-code functions whose first bytes are the same as the
// game's TimeUp ("mov rax,rsp; mov [rax+10h],rbx") and Tick ("mov [rsp+8],rbx"), checks that the hook runs, that the
// trampoline runs the original, that a wrong entry is refused, and that Remove puts the original back. Then as many
// hooks as the mod has, over the other entries it hooks, on one stub page.
#include <Windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../native/src/detour.hpp"

using namespace OGSM;

namespace
{
    using Fn = int64_t(__fastcall*)(int64_t);
    Fn origA = nullptr, origB = nullptr;
    int64_t __fastcall HookA(int64_t x) { return origA(x) * 2; }
    int64_t __fastcall HookB(int64_t x) { return origB(x) + 100; }

    // The entries of the options' functions (option_sites.hpp), made runnable: the first instructions are the game's,
    // the rest gives back what the function was called with (one of them a fifth argument, on the stack).
    using Fn5 = int64_t(__fastcall*)(int64_t, int64_t, int64_t, int64_t, uint8_t);
    Fn5 origC[9]{};
    template <int N> int64_t __fastcall HookC(int64_t a, int64_t b, int64_t c, int64_t d, uint8_t e)
    {
        return origC[N](a, b, c, d, e) + 1000 * (N + 1);
    }

    int failures = 0;
    void Check(bool ok, const char* what)
    {
        if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
    }
}

int main()
{
    // "Game code": a page near this executable, like the game's .text near its stubs.
    uint8_t* code = Detour::AllocNear(uintptr_t(GetModuleHandleW(nullptr)));
    Check(code != nullptr, "code page");
    if (!code) return 1;
    const uint8_t a[] = {0x48, 0x8B, 0xC4,               // mov rax, rsp
                         0x48, 0x89, 0x58, 0x10,         // mov [rax+10h], rbx
                         0x48, 0x8B, 0x58, 0x10,         // mov rbx, [rax+10h]
                         0x48, 0x8D, 0x41, 0x05,         // lea rax, [rcx+5]
                         0xC3};
    const uint8_t b[] = {0x48, 0x89, 0x5C, 0x24, 0x08,   // mov [rsp+8], rbx
                         0x48, 0x8D, 0x41, 0x07,         // lea rax, [rcx+7]
                         0xC3};
    memcpy(code, a, sizeof(a));
    memcpy(code + 0x40, b, sizeof(b));
    FlushInstructionCache(GetCurrentProcess(), code, 0x100);
    const auto fa = reinterpret_cast<Fn>(code);
    const auto fb = reinterpret_cast<Fn>(code + 0x40);
    Check(fa(10) == 15 && fb(10) == 17, "the functions before hooking");

    Detour::Page page;
    Detour::Hook ha, hb, hc;
    Check(Detour::Install(ha, page, uintptr_t(fa), "48 8B C4 48 89 58 10", 7, reinterpret_cast<void*>(&HookA),
                          reinterpret_cast<void**>(&origA)).empty(), "install A");
    Check(Detour::Install(hb, page, uintptr_t(fb), "48 89 5C 24 08", 5, reinterpret_cast<void*>(&HookB),
                          reinterpret_cast<void**>(&origB)).empty(), "install B");
    Check(fa(10) == 30, "A goes through its hook, and the trampoline runs the original");
    Check(fb(10) == 117, "B goes through its hook, and the trampoline runs the original");
    Check(origA(1) == 6 && origB(1) == 8, "the trampolines alone");

    void* unused = nullptr;
    Check(Detour::Install(hc, page, uintptr_t(code + 0x80), "48 89 5C 24 08", 5, reinterpret_cast<void*>(&HookB),
                          &unused) == "entry bytes differ", "a wrong entry is refused");

    Detour::Remove(ha);
    Detour::Remove(hb);
    Check(fa(10) == 15 && fb(10) == 17, "Remove puts the originals back");
    Check(memcmp(code, a, sizeof(a)) == 0 && memcmp(code + 0x40, b, sizeof(b)) == 0, "the original bytes");

    struct Entry { const char* text; size_t length; std::vector<uint8_t> code; };
    // ... "movzx eax, byte [rsp+28h]; add rax, rcx; ret" (the fifth argument and the first)
    const std::vector<uint8_t> tail = {0x0F, 0xB6, 0x44, 0x24, 0x28, 0x48, 0x03, 0xC1, 0xC3};
    const auto with = [&](std::vector<uint8_t> v) { v.insert(v.end(), tail.begin(), tail.end()); return v; };
    const Entry slot8 = {"48 89 5C 24 08", 5, with({0x48, 0x89, 0x5C, 0x24, 0x08})};
    const Entry slot18 = {"48 89 5C 24 18", 5, with({0x48, 0x89, 0x5C, 0x24, 0x18})};
    const Entry slot20 = {"48 89 5C 24 20", 5, with({0x48, 0x89, 0x5C, 0x24, 0x20})};
    const Entry frame = {"B8 28 00 00 00", 5, with({0xB8, 0x28, 0x00, 0x00, 0x00})};
    const Entry rax = {"48 8B C4 48 89 58 10", 7, with({0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10})};
    // "push rbx; mov eax, N", then "pop rbx" before the tail
    const auto pushed = [&](uint8_t n) { return with({0x40, 0x53, 0xB8, n, 0x00, 0x00, 0x00, 0x5B}); };
    const Entry entries[] = {slot8, slot8, slot18, slot20, frame, rax, {"40 53 B8 30 00 00 00", 7, pushed(0x30)},
                             {"40 53 B8 40 00 00 00", 7, pushed(0x40)}, {"40 53 B8 20 00 00 00", 7, pushed(0x20)}};
    void* const hooks[] = {&HookC<0>, &HookC<1>, &HookC<2>, &HookC<3>, &HookC<4>, &HookC<5>, &HookC<6>, &HookC<7>, &HookC<8>};
    Detour::Page other;
    Detour::Hook hs[9], first[3];
    void* skip = nullptr;
    for (Detour::Hook& h : first) {   // the mod's three first hooks take their part of the page
        memcpy(code + 0x100, slot8.code.data(), slot8.code.size());
        Check(Detour::Install(h, other, uintptr_t(code + 0x100), slot8.text, 5, reinterpret_cast<void*>(&HookB), &skip).empty(), "the first three");
    }
    bool ok = true;
    for (int i = 0; i < 9; ++i) {
        uint8_t* at = code + 0x200 + 0x40 * i;
        memcpy(at, entries[i].code.data(), entries[i].code.size());
        const auto f = reinterpret_cast<Fn5>(at);
        ok = ok && f(7, 2, 3, 4, 30) == 37;
        ok = ok && Detour::Install(hs[i], other, uintptr_t(at), entries[i].text, entries[i].length, hooks[i],
                                   reinterpret_cast<void**>(&origC[i])).empty();
        ok = ok && f(7, 2, 3, 4, 30) == 37 + 1000 * (i + 1) && origC[i](7, 2, 3, 4, 30) == 37;
    }
    Check(ok, "nine more hooks on one page: each runs its hook and its original, with all five arguments");
    for (Detour::Hook& h : hs) Detour::Remove(h);
    for (int i = 0; i < 9; ++i)
        ok = ok && memcmp(code + 0x200 + 0x40 * i, entries[i].code.data(), entries[i].code.size()) == 0;
    Check(ok, "and are taken out again");

    std::printf("detour test: %d failed\n", failures);
    return failures ? 1 : 0;
}
