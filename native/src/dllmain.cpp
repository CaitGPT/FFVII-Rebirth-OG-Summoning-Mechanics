// OG Summoning Mechanics: summons do their ultimate as soon as they arrive, then stay and fight for their full time,
// and leave when it runs out, with no second ultimate.
//
// Needs no UE4SS: it is built on our Rebirth mod base (rb.h), which starts it, reaches the game's objects and shares hooks with
// other mods (Steam or Epic 1.005). While the game starts it finds the summon controller's "time up" virtual and its Tick by
// byte pattern (sites.hpp, find.hpp), checks them, and in the first frame hooks their entries. Those hooks run only for summon
// controllers. It also hooks the summon gauge's count, which runs once a frame while a gauge fills, for the SummonGauge
// setting, and finds (without hooking) the game's code for the HUD summon bar, to show it again after the arrival ultimate.
// What it decides is in logic.hpp.
//
// The options (more summons in a fight, no stagger needed, summoning freely with swaps, MP cost, attack pace, damage past
// 9,999, a Dismiss Summon command) are in options.hpp, with their game code in option_sites.hpp and their hooks below;
// summon materia in normal slots is in slots.hpp and slot_sites.hpp. MP cost and Dismiss Summon put a number and two texts
// into the game's command table in memory. No game file is changed, and a save only by where the player puts materia.
//
// Settings: OGSummoningMechanics.ini in this mod's folder, End\Mods\OGSummoningMechanics (reLink's menu edits it there),
// re-read within two seconds of a change. Log: OGSummoningMechanics.log beside it, one per game session.
#include <Windows.h>
#include <rb.h>
#include <../src/internal.h>   // engine.process_event_slot, Virtual

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "find.hpp"
#include "logic.hpp"
#include "option_sites.hpp"
#include "options.hpp"
#include "settings.hpp"
#include "sites.hpp"
#include "slot_sites.hpp"
#include "slots.hpp"

namespace OGSM
{
    constexpr const char* Version = "1.2.0";

    std::atomic<bool> want_log{true};
    std::atomic<size_t> log_bytes{0};
    void LogLine(const std::string& line)   // written by the mod base's own thread
    {
        constexpr size_t Most = 2u << 20;
        if (!want_log || log_bytes > Most) return;
        log_bytes += line.size() + 15;
        rb::Log("%s", line.c_str());
        if (log_bytes > Most) rb::Log("log full; nothing more this session");
    }

    void LogF(const char* fmt, ...)
    {
        char b[512];
        va_list a;
        va_start(a, fmt);
        std::vsnprintf(b, sizeof(b), fmt, a);
        va_end(a);
        LogLine(b);
    }

    std::atomic<MpCost> want_mp{MpCost::On};
    std::atomic<bool> want_dismiss{true}, want_break{false}, want_trace{true}, want_freely{false}, want_slots{true};

    // ---- What the mod costs: the game thread's time in its hooks, without the game's own functions they call. Two reads
    // of the CPU's counter per hook; with Trace, a line every 30 seconds. All hooks run on the game thread. ----
    struct Cost
    {
        LARGE_INTEGER hz{};
        int64_t mark = 0, frame = 0, sum = 0, worst = 0, since = 0;
        int frames = 0;
        static int64_t Now() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
        void On() { mark = Now(); }
        void Off() { frame += Now() - mark; }
        void Frame()   // once a frame
        {
            const int64_t now = Now();
            if (!hz.QuadPart) { QueryPerformanceFrequency(&hz); since = now; frame = 0; return; }
            sum += frame;
            if (frame > worst) worst = frame;
            frame = 0;
            ++frames;
            const double seconds = double(now - since) / double(hz.QuadPart);
            if (seconds < 30) return;
            if (want_trace)
                LogF("cost: %.3f ms a second, %.2f ms in the longest frame, %.1f frames a second", double(sum) * 1000 / double(hz.QuadPart) / seconds,
                     double(worst) * 1000 / double(hz.QuadPart), frames / seconds);
            since = now;
            sum = worst = 0;
            frames = 0;
        }
    };
    Cost cost;
    struct Timed   // a hook's own work, from here to the end of the block
    {
        Timed() { cost.On(); }
        ~Timed() { cost.Off(); }
    };

    // ---- The game, as logic.hpp sees it. ----
    Sites::Found sites;
    using TimeUpFn = bool(__fastcall*)(void*, float);
    using TickFn = void(__fastcall*)(void*, float);
    using SetBehaviorFn = bool(__fastcall*)(void*, uint8_t);
    using VoidFn = void(__fastcall*)(void*);
    using CheckFn = bool(__fastcall*)();
    TimeUpFn orig_time_up = nullptr;
    TickFn orig_tick = nullptr;

    uint8_t ReadSpecType(uintptr_t spec, uint32_t off)
    {
        __try { return spec ? *reinterpret_cast<const uint8_t*>(spec + off) : 0xFF; } __except (1) { return 0xFF; }
    }

    uintptr_t ReadPtr(uintptr_t at)
    {
        __try { return at ? *reinterpret_cast<const uintptr_t*>(at) : 0; } __except (1) { return 0; }
    }

    int64_t ReadU32(uintptr_t at)   // -1 when unreadable
    {
        __try { return at ? int64_t(*reinterpret_cast<const uint32_t*>(at)) : -1; } __except (1) { return -1; }
    }

    // ---- The HUD summon bar (sites.hpp). ----
    Sites::BarFound bar;
    bool bar_found = false;
    Sites::BarMachine bar_machine;   // the running game's machine, checked once per vtable
    bool bar_machine_checked = false;
    int64_t bar_logged_mode = -2, bar_logged_state = -2;
    using MachineIsStateFn = bool(__fastcall*)(void*, uint8_t);
    using MachineSetStateFn = void(__fastcall*)(void*, uint8_t);
    using BarShowFn = void(__fastcall*)();

    // Shows the HUD summon bar again after the arrival ultimate, with the game's own code: its bar state machine back
    // to "out" (an entry that does nothing), then its show routine. Runs on the game thread, inside the summon Tick.
    Bar ShowSummonBar()
    {
        if (!bar_found) return Bar::Unavailable;
        const uintptr_t manager = ReadPtr(bar.global);
        if (!manager) return Bar::Unavailable;
        const uintptr_t inner = manager + uint32_t(bar.inner);
        const int64_t mode = ReadU32(inner + bar.modeOff);
        if (mode != int64_t(bar.modeBar)) {
            if (mode != bar_logged_mode) {
                bar_logged_mode = mode;
                LogF("summon bar: the summons are in battle mode %lld; the bar belongs to mode %u", mode, bar.modeBar);
            }
            return Bar::OtherMode;
        }
        const uintptr_t machine = inner + bar.machineBar;
        const uintptr_t vtable = ReadPtr(machine);
        if (!bar_machine_checked || vtable != bar_machine.vtable) {
            bar_machine = Sites::CheckMachine(machine, bar);
            bar_machine_checked = true;
            if (bar_machine.why.empty())
                LogF("summon bar: the game's bar machine is as expected (the summon is out in state %u)", bar_machine.out);
            else
                LogLine("summon bar off: " + bar_machine.why);
        }
        if (!bar_machine.why.empty()) return Bar::Unavailable;
        void* m = reinterpret_cast<void*>(machine);
        const auto isState = reinterpret_cast<MachineIsStateFn>(bar_machine.isState);
        const auto setState = reinterpret_cast<MachineSetStateFn>(bar_machine.setState);
        const uint8_t requested = *reinterpret_cast<const uint8_t*>(machine + 9);   // SetState's own byte (its shape)
        if (isState(m, bar.ended)) {
            if (requested != bar_machine.out) setState(m, bar_machine.out);
        } else if (!isState(m, bar_machine.out) && !isState(m, bar.appeared)) {
            const uintptr_t current = ReadPtr(machine + 0x28);   // IsState's own field (its shape)
            const int64_t state = current ? ReadU32(current) : -1;
            if (state != bar_logged_state) {
                bar_logged_state = state;
                LogF("summon bar: its machine is in state %lld (the ultimate leaves %u)", state, bar.ended);
            }
            return Bar::OtherState;
        }
        reinterpret_cast<BarShowFn>(bar.show)();
        return *reinterpret_cast<const volatile uint8_t*>(bar.shownFlag) ? Bar::Shown : Bar::Refused;
    }

    Sites::BodyFound sites_body;
    Sites::PaceFound pace;
    bool pace_found = false;
    using SetFloatFn = void(__fastcall*)(void*, const void*, float);

    void(__fastcall* orig_remove_now)(void*) = nullptr;   // the game's own RemoveNow; null until it is hooked

    // One of the game's script functions, called with its parameters as one block of bytes, laid out as the engine has them.
    // The game runs the summons' update on a thread of its own, not on its main one, and calls script functions there
    // itself. rb::RunRaw refuses there, as do rb::Get and rb::Describe, so everything they would look up is looked up on the
    // main thread when the game starts, and the call is made here.
    class ScriptFunction
    {
        const char* path;
        rb::Object function = nullptr;
        size_t size = 0;
        bool told = false;

      public:
        explicit ScriptFunction(const char* p) : path(p) {}
        bool Find()
        {
            function = rb::Find(rb::Wide(path));
            const rb::Layout* layout = function ? rb::Describe(function) : nullptr;
            size = layout ? size_t(layout->size) : 0;
            if (!layout) { function = nullptr; LogF("not found: %s", path); }
            return function != nullptr;
        }
        template <size_t Room> bool Run(void* object, uint8_t (&params)[Room])
        {
            const bool ok = function && object && size <= Room && rb::engine.process_event_slot &&
                            rb::IsA(static_cast<rb::Object>(object), rb::OuterOf(function));
            if (ok) rb::Virtual<void (*)(void*, rb::Object, void*)>(object, size_t(rb::engine.process_event_slot) * 8, function, static_cast<void*>(params));
            else if (!told) {
                told = true;
                LogF("not run: %s (function %d, object %d, size %zu)", path, function != nullptr, object != nullptr, size);
            }
            return ok;
        }
    };

    struct Game
    {
        template <class T> static T& At(void* c, uint32_t off) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(c) + off); }

        uint8_t State(void* c) { return At<uint8_t>(c, sites.offState); }
        void SetState(void* c, uint8_t s)
        {
            At<uint8_t>(c, sites.offPrev) = At<uint8_t>(c, sites.offState);
            At<uint8_t>(c, sites.offState) = s;
        }
        float Time(void* c) { return At<float>(c, sites.offTime); }
        void SetTime(void* c, float t) { At<float>(c, sites.offTime) = t; }
        bool Frozen(void* c) { return At<uint8_t>(c, sites.offFrozen) != 0; }
        bool UltimateBegun(void* c) { return sites.offUltBegun && At<uint8_t>(c, sites.offUltBegun) != 0; }
        uint32_t Reason(void* c) { return At<uint32_t>(c, sites.offReason); }
        uint8_t Type(void* c) { return ReadSpecType(At<uintptr_t>(c, sites.offSpec), sites.offSpecType); }
        // UObjectBase: InternalIndex at +0xC, NamePrivate (index, number) at +0x18: a new object at a reused address
        // has another index or name number.
        uint64_t Id(void* c)
        {
            const uint64_t index = At<uint32_t>(c, 0xC), name = At<uint32_t>(c, 0x18), number = At<uint32_t>(c, 0x1C);
            return (index << 32) ^ (name << 8) ^ number;
        }
        bool SummonerDown()
        {
            return reinterpret_cast<CheckFn>(sites.summonerDown)() && !reinterpret_cast<CheckFn>(sites.partyDown)();
        }
        bool SetBehavior(void* c, uint8_t b) { return reinterpret_cast<SetBehaviorFn>(sites.setBehavior)(c, b); }
        // After an on-field ultimate: the summon is no longer removed when its next action ends, and the party can use the
        // Summon Abilities again.
        void TakeOrders(void* c)
        {
            if (!sites.allowOrders) return;
            At<uint8_t>(c, sites.offRemoveAfter) = 0;
            AllowOrders();
        }
        void AllowOrders()
        {
            if (sites.allowOrders) reinterpret_cast<void(__fastcall*)(void*, uint8_t)>(sites.allowOrders)(nullptr, 1);
        }
        // ---- The summon's body around its cut-scene (Sites::BodyPatterns). ----
        // A summon can be two characters: Odin sits on Sleipnir, the one the controller has. His capsule and his mesh each
        // have an offset; in the saddle both are 0. The cut-scene leaves the capsule 2.2 m up and the mesh as far down, and
        // the game may later set either one by itself: then he hovers over the horse, or sinks into it. So the sum of the two
        // is noted on arrival, and kept.
        struct Rider
        {
            rb::Handle actor, root, mesh;
            const float* rootAt = nullptr;   // RelativeLocation of each
            const float* meshAt = nullptr;
            float sum[3]{};
        };
        struct Body
        {
            void* ctrl = nullptr;
            uint64_t id = 0;
            std::vector<Rider> riders;
        };
        Body body;                   // of the summon that arrived last: one is out at a time

        void* Pawn(void* c)
        {
            alignas(16) uint8_t p[64]{};
            return get_pawn.Run(c, p) ? *reinterpret_cast<void**>(p) : nullptr;
        }
        // Where the engine keeps the parts of a character, found when the game starts.
        struct Parts
        {
            rb::Object character = nullptr;   // the class
            int mesh = 0, movement = 0, root = 0, children = 0, place = 0;
            bool Find()
            {
                character = rb::Find(L"/Script/Engine.Character");
                const auto at = [](const wchar_t* cls, const char* name, rb::Kind kind) {
                    const rb::Object found = rb::Find(cls);
                    const rb::Layout* layout = found ? rb::Describe(found) : nullptr;
                    const rb::Property* p = layout ? layout->Find(name) : nullptr;
                    return p && p->kind == kind ? p->offset : 0;
                };
                mesh = at(L"/Script/Engine.Character", "Mesh", rb::Kind::Object);
                movement = at(L"/Script/Engine.Character", "CharacterMovement", rb::Kind::Object);
                root = at(L"/Script/Engine.Actor", "RootComponent", rb::Kind::Object);
                children = at(L"/Script/Engine.SceneComponent", "AttachChildren", rb::Kind::Array);
                place = at(L"/Script/Engine.SceneComponent", "RelativeLocation", rb::Kind::Struct);
                return Ok();
            }
            bool Ok() const { return character && mesh && movement && root && children && place; }
        };
        Parts parts;
        // On arrival: who sits on the summon, and where.
        void NoteBody(void* c)
        {
            body = Body{};
            const rb::Object pawn = static_cast<rb::Object>(Pawn(c));
            if (!parts.Ok() || !rb::IsA(pawn, parts.character)) return;
            const rb::Object mesh = At<rb::Object>(pawn, parts.mesh);
            if (!mesh) return;
            body.ctrl = c;
            body.id = Id(c);
            const auto& on = At<rb::List<rb::Object>>(mesh, parts.children);
            for (int i = 0; i < on.num && i < 64; ++i) {
                const rb::Object child = on.data[i];
                const rb::Object owner = child ? rb::OuterOf(child) : nullptr;
                // a character, not a weapon or an effect
                if (!owner || owner == pawn || !rb::IsA(owner, parts.character) || At<rb::Object>(owner, parts.root) != child) continue;
                const rb::Object own = At<rb::Object>(owner, parts.mesh);
                if (!own || !At<rb::Object>(owner, parts.movement)) continue;
                Rider rider;
                rider.rootAt = &At<float>(child, parts.place);
                rider.meshAt = &At<float>(own, parts.place);
                rider.actor = rb::Handle(owner);
                rider.root = rb::Handle(child);
                rider.mesh = rb::Handle(own);
                for (int k = 0; k < 3; ++k) rider.sum[k] = rider.rootAt[k] + rider.meshAt[k];
                body.riders.push_back(rider);
            }
            if (want_trace) LogF("%p: %zu rider(s)", c, body.riders.size());
        }
        // After the cut-scene: the game's own reverse of what it did to the summon, and the riders back in their seats.
        void WakeBody(void* c)
        {
            void* pawn = Pawn(c);
            if (!pawn) return;
            if (sites_body.putAway) {
                const auto wake = [&](void* character, bool summon) {
                    reinterpret_cast<void(__fastcall*)(void*, uint8_t, uint8_t)>(sites_body.putAway)(character, 0, 0);
                    if (!summon) return;   // only the summon itself was asked to fly
                    uint8_t* part = static_cast<uint8_t*>(character) + sites_body.offMover;
                    const uintptr_t get = *reinterpret_cast<uintptr_t*>(*reinterpret_cast<uintptr_t*>(part) + sites_body.slotMover);
                    void* mover = reinterpret_cast<void*(__fastcall*)(void*)>(get)(part);
                    if (!mover) return;
                    reinterpret_cast<void(__fastcall*)(void*, uint8_t, uint8_t)>(sites_body.release)(mover, 0, 0);
                    reinterpret_cast<void(__fastcall*)(void*, uint8_t)>(sites_body.unset)(mover, 0);
                };
                wake(pawn, true);
                if (body.ctrl == c && body.id == Id(c))
                    for (const Rider& r : body.riders)
                        if (void* rider = r.actor.Get()) wake(rider, false);
            }
        }
        // Every frame after the cut-scene, for a summon with a rider: back in the saddle if the two offsets no longer add up.
        void KeepSeats(void* c)
        {
            if (body.ctrl != c || body.riders.empty()) return;
            for (const Rider& r : body.riders) {
                void* root = r.root.Get();
                if (!root || !r.mesh.Get()) continue;
                alignas(16) uint8_t p[512]{};   // K2_SetRelativeLocation's parameters: the place, no sweep, a hit result
                float* to = reinterpret_cast<float*>(p);
                float off = 0;
                for (int k = 0; k < 3; ++k) {
                    to[k] = r.sum[k] - r.meshAt[k];
                    off = std::fmax(off, std::fabs(to[k] - r.rootAt[k]));
                }
                if (off < 1.f) continue;
                set_relative.Run(root, p);
                if (want_trace) LogF("%p: its rider was %.1f m out of the saddle; put back", c, off / 100.f);
            }
        }
        void RequestReturn(void* c) { reinterpret_cast<VoidFn>(sites.requestReturn)(c); }
        // The state alone is not enough: the game also has to hear that the summon is gone.
        bool RemoveNow(void* c)
        {
            if (!orig_remove_now) return false;
            orig_remove_now(c);
            return true;
        }
        void Show(void* c)
        {
            alignas(16) uint8_t p[16]{1};
            set_appear.Run(c, p);
        }
        // Where the summon's feet are, and putting them somewhere: the two functions of the game's AI controllers for
        // it. Their parameters: a vector of three floats; for the second also a bool (move as a teleport).
        Place Feet(void* c)
        {
            Place at;
            alignas(16) uint8_t p[32]{};
            if (!get_feet.Run(c, p)) return at;
            const float* v = reinterpret_cast<const float*>(p);
            at.x = v[0];
            at.y = v[1];
            at.z = v[2];
            at.ok = v[0] != 0 || v[1] != 0 || v[2] != 0;   // all zero: it has no character
            return at;
        }
        void PutAt(void* c, const Place& to)
        {
            alignas(16) uint8_t p[32]{};
            float* v = reinterpret_cast<float*>(p);
            v[0] = to.x;
            v[1] = to.y;
            v[2] = to.z;
            p[12] = 1;
            set_feet.Run(c, p);
        }
        Bar ShowBar() { return ShowSummonBar(); }
        // The wait between a summon's own attacks: its table row's, its own copy, and setting that copy and its AI's.
        float RowWait(void* c)
        {
            const uintptr_t row = pace_found ? At<uintptr_t>(c, sites.offSpec) : 0;
            float v = 0;
            __try { if (row) v = *reinterpret_cast<const float*>(row + pace.rowWait); } __except (1) { v = 0; }
            return v;
        }
        float Wait(void* c) { return pace_found ? At<float>(c, pace.wait) : 0.f; }
        void SetWait(void* c, float seconds)
        {
            if (!pace_found) return;
            At<float>(c, pace.wait) = seconds;
            if (void* board = At<void*>(c, pace.board))
                reinterpret_cast<SetFloatFn>(pace.setFloat)(board, reinterpret_cast<const void*>(pace.key), seconds);
        }
        // Trace only, a few times per summon: its pawn (AController::K2_GetPawn), whether the game drew it in the
        // last 0.2 s (AActor::WasRecentlyRendered) and where it is (AActor::K2_GetActorLocation). Engine functions,
        // so their parameter layouts are the engine's: a pointer; a float then a bool; a vector of three floats.
        Sight See(void* c)
        {
            Sight s;
            alignas(16) uint8_t p[64]{};
            if (!get_pawn.Run(c, p)) return s;
            void* pawn = *reinterpret_cast<void**>(p);
            if (!pawn) return s;
            std::memset(p, 0, sizeof(p));
            *reinterpret_cast<float*>(p) = 0.2f;
            if (!recently_rendered.Run(pawn, p)) return s;
            s.drawn = p[4] != 0;
            s.hidden = (At<uint8_t>(pawn, 0x58) & 0x20) != 0;   // AActor's first flags byte; bHidden is its sixth bit
            std::memset(p, 0, sizeof(p));
            if (!get_location.Run(pawn, p)) return s;
            const float* v = reinterpret_cast<const float*>(p);
            s.x = v[0];
            s.y = v[1];
            s.z = v[2];
            s.ok = true;
            return s;
        }
        void Log(const char* fmt, ...)
        {
            char b[512];
            va_list a;
            va_start(a, fmt);
            std::vsnprintf(b, sizeof(b), fmt, a);
            va_end(a);
            LogLine(b);
        }
        uint64_t Now() { return GetTickCount64(); }

        ScriptFunction set_appear{"/Script/EndGame.EndBattleAISummonBaseController:SetAppear"};
        ScriptFunction get_feet{"/Script/EndGame.EndAIControllerBluePrintBase:GetCharacterFeetLocation"};
        ScriptFunction set_feet{"/Script/EndGame.EndAIControllerBluePrintBase:SetCharacterLocation"};
        ScriptFunction get_pawn{"/Script/Engine.Controller:K2_GetPawn"};
        ScriptFunction set_relative{"/Script/Engine.SceneComponent:K2_SetRelativeLocation"};
        ScriptFunction recently_rendered{"/Script/Engine.Actor:WasRecentlyRendered"};
        ScriptFunction get_location{"/Script/Engine.Actor:K2_GetActorLocation"};
        // Looked up when the game starts, not at the first summon.
        void FindFunctions()
        {
            const int64_t from = Cost::Now();
            int found = 0;
            ScriptFunction* const all[] = {&set_appear, &get_feet, &set_feet, &get_pawn, &set_relative, &recently_rendered, &get_location};
            for (ScriptFunction* f : all) found += f->Find();
            if (!parts.Find()) LogF("a character's parts were not found: a rider is not put back in the saddle");
            LARGE_INTEGER hz;
            QueryPerformanceFrequency(&hz);
            LogF("game functions: %d of %d found in %.1f ms", found, int(std::size(all)), double(Cost::Now() - from) * 1000 / double(hz.QuadPart));
        }
    };

    Game game;
    Director<Game> director(game);
    CRITICAL_SECTION lock;

    bool summons_ready = false;   // both of these hooks are in place; until then they only pass the call on
    bool __fastcall TimeUpHook(void* c, float dt)
    {
        if (!summons_ready) return orig_time_up(c, dt);
        Timed timed;
        EnterCriticalSection(&lock);
        const bool r = director.TimeUp(c, dt, [](void* o, float d) {
            cost.Off();
            const bool game_result = orig_time_up(o, d);
            cost.On();
            return game_result;
        });
        LeaveCriticalSection(&lock);
        return r;
    }

    void __fastcall TickHook(void* c, float dt)
    {
        if (!summons_ready) return orig_tick(c, dt);
        Timed timed;
        EnterCriticalSection(&lock);
        director.Tick(c, dt, [](void* o, float d) {
            cost.Off();
            orig_tick(o, d);
            cost.On();
        });
        LeaveCriticalSection(&lock);
    }

    // ---- The summon gauge. ----
    using VoidFn1 = void(__fastcall*)(void*);
    void __fastcall RemoveNowHook(void* c);
    Sites::GaugeFound gauge;
    using FillFn = void(__fastcall*)(void*, float);
    FillFn orig_fill = nullptr;
    GaugeWatch<Game> gauge_watch(game);

    // The game's gauge count (once a frame while a summon gauge fills; it uses only the frame time). It counts afresh
    // every frame; the setting is applied to what it counted, before its caller checks whether the gauge is full.
    void __fastcall FillHook(void* unused, float dt)
    {
        orig_fill(unused, dt);
        Timed timed;
        const uintptr_t points_object = *reinterpret_cast<const uintptr_t*>(gauge.global);
        if (!points_object) return;
        int32_t& points = *reinterpret_cast<int32_t*>(points_object + gauge.offPoints);
        const int32_t max = *reinterpret_cast<const int32_t*>(points_object + gauge.offMax);
        const float rate = *reinterpret_cast<const float*>(points_object + gauge.offRate);
        EnterCriticalSection(&lock);
        const int32_t out = gauge_watch.Count(director.settings, points, max, rate, dt);
        LeaveCriticalSection(&lock);
        if (out != points) points = out;
    }

    // ---- The options (options.hpp, option_sites.hpp). ----
    Sites::FightFound fight;
    uint32_t ready_time = 0;                        // where the manager's part keeps how long a summon can be called; 0: unknown
    Sites::DamageFound damage;
    Sites::CommandFound command;
    Sites::SwapFound swap;
    bool mp_ready = false, dismiss_ready = false, swap_ready = false;   // their hooks are in place

    // More summons in a fight, and no stagger needed: the summon manager, as FightWatch sees it. Used only from the
    // manager's own tick.
    struct FightGame
    {
        uintptr_t manager = 0;
        using VoidIdFn = void(__fastcall*)(int32_t, bool);
        using PartFn = void(__fastcall*)(void*, uint32_t);
        using SpentFn = void(__fastcall*)(void*, bool);

        template <class T> static T& At(uintptr_t p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }
        uintptr_t Inner() { return manager + fight.inner; }
        uintptr_t Points() { return *reinterpret_cast<const uintptr_t*>(fight.points); }
        bool Machine(uint32_t at, uint8_t state)
        {
            const uintptr_t m = manager + at;
            const auto isState = reinterpret_cast<MachineIsStateFn>(At<uintptr_t>(At<uintptr_t>(m, 0), fight.isStateSlot));
            return isState(reinterpret_cast<void*>(m), state);
        }

        // Queues a state; the game's own tick of that machine takes it up.
        bool Set(uint32_t at, uint8_t state)
        {
            const uintptr_t m = manager + at;
            const uintptr_t set = At<uintptr_t>(At<uintptr_t>(m, 0), fight.setStateSlot);
            if (!Scan::At(set, Sites::AnySetStateShape)) return false;
            reinterpret_cast<void(__fastcall*)(void*, uint8_t)>(set)(reinterpret_cast<void*>(m), state);
            return true;
        }

        uint32_t SummonMode() { return At<uint32_t>(Inner(), fight.mode); }
        uint32_t LastSummonMode() { return At<uint32_t>(Inner(), fight.lastMode); }
        int32_t Calls() { const uintptr_t p = Points(); return p ? At<int32_t>(p, fight.calls) : 0; }
        float ReadyTime() { return ready_time ? At<float>(Inner(), ready_time) : 0.f; }
        void SetReadyTime(float seconds) { if (ready_time) At<float>(Inner(), ready_time) = seconds; }
        bool InBattle() { return reinterpret_cast<uint8_t(__fastcall*)()>(fight.gameMode)() == 2; }
        // In a battle with enemies left: the game mode, then the list of enemies the game's own gauge start goes through.
        bool InFight()
        {
            if (!InBattle()) return false;
            alignas(16) uint8_t list[Sites::EnemyListSize]{};
            reinterpret_cast<VoidFn>(fight.enemies)(list);
            const bool any = *reinterpret_cast<const int32_t*>(list + Sites::EnemyListIndex) <
                             *reinterpret_cast<const int32_t*>(list + Sites::EnemyListCount);
            reinterpret_cast<VoidFn>(fight.enemiesFree)(list + Sites::EnemyListHeap);
            return any;
        }
        bool GaugeWaits() { return Machine(fight.gaugeMachine, fight.waits); }
        void StartGauge() { reinterpret_cast<PartFn>(fight.start)(reinterpret_cast<void*>(manager), 5); }
        // In a Combat Simulator battle the gauge does not start again while this mark is set: the course has used its summon.
        void ClearUsed()
        {
            if (const uintptr_t battle = At<uintptr_t>(fight.simulator, 0)) At<uint8_t>(battle, fight.used) = 0;
        }
        // What the game itself does when one of its battle effects lets a summon be called again (sites: SummonAgain).
        Again StartAgain()
        {
            const uintptr_t points = Points(), inner = Inner();
            if (!points) return Again::NotNow;
            At<int32_t>(points, fight.calls) = 0;
            if (At<uint8_t>(inner, fight.spent)) reinterpret_cast<SpentFn>(fight.clearSpent)(reinterpret_cast<void*>(inner), false);
            ClearUsed();
            reinterpret_cast<VoidIdFn>(fight.hideNote)(At<int32_t>(points, fight.note), false);
            // The bar's machine is idle at the start of a fight; after a summon it stays at "ended". Idle again, as the
            // game wants it for this, before the next one is called.
            if (Machine(fight.barMachine, fight.ended)) Set(fight.barMachine, 0);
            else if (!Machine(fight.barMachine, 0)) return Again::Busy;
            reinterpret_cast<PartFn>(fight.setMode)(reinterpret_cast<void*>(inner), fight.restart);
            return Again::Started;
        }
        void FinishLeaving()
        {
            const bool told = Set(fight.leavingMachine, fight.ended);
            if (want_trace || !told) LogLine(told ? "the summon is gone: the game is told so again"
                                                  : "the summon is gone, but the game can't be told so: no other in this fight");
        }
        void Log(const char* fmt, ...)
        {
            char b[512];
            va_list a;
            va_start(a, fmt);
            std::vsnprintf(b, sizeof(b), fmt, a);
            va_end(a);
            LogLine(b);
        }
    };
    FightGame fight_game;
    FightWatch<FightGame> fight_watch(fight_game);

    void __fastcall RemoveNowHook(void* c)
    {
        bool kept = false;
        {
            Timed timed;
            const bool fighting = fight.gameMode && fight_game.InBattle();
            EnterCriticalSection(&lock);
            kept = director.KeepFromRemoval(c, fighting);
            LeaveCriticalSection(&lock);
        }
        if (!kept) orig_remove_now(c);
    }

    // ---- Command rows: the MP cost and Dismiss Summon. ----
    //
    // A game name is two 32-bit numbers, passed in one register. FindRow gives a small object: a virtual table, the row
    // and two values; the functions that take it by value reset its virtual table and nothing else.
    struct RowRef
    {
        uintptr_t vtable = 0, row = 0, more = 0, end = 0;
    };
    using FindRowFn = void*(__fastcall*)(RowRef*, uint64_t);
    using CharacterFn = void*(__fastcall*)(uint64_t, uint8_t);
    using BattleOfFn = void*(__fastcall*)(void*);
    using EnoughMpFn = bool(__fastcall*)(void*, uint64_t, RowRef*, uint8_t);
    using MpCostFn = int32_t(__fastcall*)(uint64_t, RowRef*, void*, bool);
    using GreyFn = bool(__fastcall*)(void*, const uint64_t*);
    using RowDrawFn = uintptr_t(__fastcall*)(void*, void*, int32_t);
    using RowTextFn = uintptr_t(__fastcall*)(void*, uint8_t*, uint32_t);
    using ListFillFn = uintptr_t(__fastcall*)(void*, void*, int32_t);
    using EntryCopyFn = void*(__fastcall*)(void*, const void*);
    using PerformFn = uintptr_t(__fastcall*)(uint64_t, void*, uint8_t);
    using CostBackFn = void(__fastcall*)(void*, const RowRef*);
    CostBackFn orig_cost_back = nullptr;
    GreyFn orig_grey = nullptr, orig_ability_grey = nullptr;
    RowDrawFn orig_draw = nullptr, orig_ability_draw = nullptr;
    RowTextFn orig_text = nullptr;
    ListFillFn orig_list = nullptr;
    PerformFn orig_perform = nullptr;

    uintptr_t FindRow(uint64_t name)
    {
        RowRef r;
        reinterpret_cast<FindRowFn>(command.findRow)(&r, name);
        return r.row;
    }

    // The name as the game keeps it, or 0 while the game has no such name (its tables are not loaded yet).
    uint64_t GameName(const wchar_t* text)
    {
        const rb::Name name = rb::FindName(text);
        static_assert(sizeof(name) == 8);
        uint64_t v = 0;
        std::memcpy(&v, &name, sizeof(v));
        return v;
    }

    // Writes to a row of the game's command table, if it can be written.
    template <class T> bool Put(uintptr_t at, T v)
    {
        __try {
            if (*reinterpret_cast<volatile T*>(at) != v) *reinterpret_cast<volatile T*>(at) = v;
            return true;
        } __except (1) { return false; }
    }
    int64_t ReadU8(uintptr_t at)
    {
        __try { return *reinterpret_cast<const uint8_t*>(at); } __except (1) { return -1; }
    }

    uint64_t mp_names[SummonMpCount]{};      // each summon's command row name, once the game has it
    uint64_t spec_names[SummonMpCount]{};    // and its own
    MpField mp_fields[SummonMpCount];
    int mp_logged = -1;
    uint64_t dismiss_name = 0;       // Dismiss Summon's row name, once its row is ready; else 0
    uint64_t dismiss_row_name = 0;
    bool dismiss_refused = false;
    bool words_stale = true;
    uint64_t words_asked = 0;
    Words words{};

    // The MP field of every summon's command row. Again every second: the game may load the table anew.
    void KeepMp()
    {
        const MpCost mode = want_mp;
        const bool on = mode != MpCost::Off && mp_ready;
        int ours = 0, others = 0;
        for (int i = 0; i < SummonMpCount; ++i) {
            if (!mp_names[i]) mp_names[i] = GameName(SummonMps[i].row);
            if (!spec_names[i]) spec_names[i] = GameName(SummonMps[i].spec);
            const uintptr_t row = mp_names[i] ? FindRow(mp_names[i]) : 0;
            if (!row) continue;
            const int64_t now = ReadU32(row + command.mp);
            if (now < 0) continue;
            const int32_t value = mp_fields[i].Value(int32_t(now), SummonMps[i].Cost(mode), on);
            if (value != int32_t(now) && !Put(row + command.mp, value)) continue;
            if (on && mp_fields[i].original == 0) ++ours;
            else if (mp_fields[i].original != 0) ++others;
        }
        const int state = on ? int(mode) * 10000 + ours * 100 + others : 0;
        if (state == mp_logged) return;
        mp_logged = state;
        if (!on) LogF("MP cost: off; the summons cost no MP");
        else LogF("MP cost: %s; set for %d of %d summons (%d have a cost of the game's or another mod's)", MpCostName(mode), ours, SummonMpCount, others);
    }

    // The game's "Yes" in the player's language (EndMenuAPI's GetString: a string in, a string out).
    const wchar_t* GameText(const wchar_t* key)
    {
        static std::wstring text;
        rb::Call get(rb::Find(L"/Script/EndGame.Default__EndMenuAPI"), "GetString");
        const rb::Object function = rb::Find(L"/Script/EndGame.EndMenuAPI:GetString");
        const rb::Layout* layout = function ? rb::Describe(function) : nullptr;
        const rb::Property *in = nullptr, *out = nullptr;
        for (size_t i = 0; layout && i < layout->properties.size(); ++i) {
            const rb::Property& p = layout->properties[i];
            if (p.kind == rb::Kind::String) (p.IsReturn() ? out : in) = &p;
        }
        if (!in || !out) return nullptr;
        text = get.Set(in->name, key).Run() ? get[out->name].GetText() : std::wstring();
        return text.empty() ? nullptr : text.c_str();
    }

    // Dismiss Summon's row: a command row of the summons' that the game never shows, with our words. Checked before
    // anything is written: no name, no cost, the type and target of a command that is used at once.
    void KeepDismiss()
    {
        if (!dismiss_ready || dismiss_refused || !want_dismiss) { dismiss_name = 0; return; }
        if (!dismiss_row_name) dismiss_row_name = GameName(DismissRow);
        const uintptr_t row = dismiss_row_name ? FindRow(dismiss_row_name) : 0;
        if (!row) { dismiss_name = 0; return; }
        if (words_stale) {
            const wchar_t* yes = GameText(LanguageProbe);
            if (yes || !words.name) words = DismissWords(yes);
            words_stale = !yes;   // no text yet: ask again
            words_asked = GetTickCount64();
        }
        const uintptr_t name = row + command.name, help = row + command.help;
        const uintptr_t have = ReadPtr(name);
        const bool ours = have == uintptr_t(DismissName) || have == uintptr_t(DismissNameJa);
        if (!ours && (ReadU32(name + 8) > 1 || ReadU32(row + command.mp) != 0 || ReadU32(row + command.atb) != 0 ||
                      ReadU8(row + command.type) != 1)) {
            dismiss_refused = true;
            dismiss_name = 0;
            LogLine("DismissCommand off: the command row it uses is not as expected");
            return;
        }
        if (have != uintptr_t(words.name) || ReadPtr(help) != uintptr_t(words.help)) {
            const bool ok = Put(name, uintptr_t(words.name)) && Put(name + 8, int32_t(std::wcslen(words.name)) + 1) &&
                            Put(help, uintptr_t(words.help)) && Put(help + 8, int32_t(std::wcslen(words.help)) + 1);
            LogLine(ok ? "Dismiss Summon: its command row is ready" : "DismissCommand off: its command row can't be written");
            if (!ok) { dismiss_refused = true; dismiss_name = 0; return; }
        }
        dismiss_name = dismiss_row_name;
    }

    // ---- Another summon in place of the one that is out (options.hpp's SwapWatch). ----
    using MemberCheckFn = bool(__fastcall*)(void*, uint8_t);
    using CanPayFn = bool(__fastcall*)(uint8_t, uint64_t, uint8_t);
    using RequestFn = void(__fastcall*)(uint8_t, const void*);

    // The summon this command calls (an index into SummonMps), or -1 for another command.
    int SummonCommand(uint64_t name)
    {
        for (int i = 0; name && i < SummonMpCount; ++i)
            if (mp_names[i] == name) return i;
        return -1;
    }

    // Does this fight let the party member's own summon in, and is the place large enough for it? The game asks the same
    // before it calls one.
    bool SummonFits(uint8_t member)
    {
        return reinterpret_cast<MemberCheckFn>(swap.allowed)(nullptr, member) &&
               reinterpret_cast<MemberCheckFn>(swap.room)(nullptr, member);
    }
    bool CanPay(uint8_t member, uint64_t name) { return reinterpret_cast<CanPayFn>(swap.canPay)(member, name, 0); }

    // ---- Summon materia in normal slots (slots.hpp, slot_sites.hpp): what each party member carries. ----
    Sites::SlotFound slots;
    bool slots_found = false;          // its game code was found, and is not hooked yet
    bool slots_ready = false;          // its hooks are in place
    void HookSlots();
    DWORD game_thread = 0;             // the one that ticks the summon manager
    uint64_t asked_summon = 0;         // the summon the game's checks are asked about right now, if not the member's
    using OwnSummonFn = uint64_t*(__fastcall*)(uint64_t*, uint8_t);
    OwnSummonFn orig_own_summon = nullptr;
    bool SlotsOn() { return slots_ready && want_slots; }

    struct CarriedBy
    {
        int32_t ids[CarriedMax]{};     // the materia in the slots it was read from: the summon slot, weapon, armour
        Carried all[CarriedMax];
        int n = 0;
        uint64_t at = 0;
        int choice = 0;                // OwnChoice, and when it was made
        uint64_t chosen = 0;
        bool Mixed() const { return n > 1 || (n == 1 && !all[0].slot); }   // more than the game itself knows of
    };
    CarriedBy carried_by[Sites::PartyMembers];

    // A party member's record in the save data, or 0; `set`: which set of materia it goes with.
    uintptr_t MemberRecord(uint8_t member, uint8_t& set)
    {
        if (member >= Sites::PartyMembers) return 0;
        set = reinterpret_cast<uint8_t(__fastcall*)()>(slots.setOf)();
        return set < Sites::MateriaSets ? slots.members + ((size_t(set) * Sites::PartyMembers + member) << 8) : 0;
    }

    // Reads a materia: false when it is no summon materia, or no longer this member's.
    bool ReadCarried(int32_t id, uint8_t set, uint8_t member, bool slot, Carried& c)
    {
        if (id == -1) return false;
        const uintptr_t record = reinterpret_cast<uintptr_t(__fastcall*)(void*, int32_t, uint8_t)>(slots.recordOf)(nullptr, id, set);
        if (!record || Sites::U8(record + Sites::MateriaOwner) != member) return false;
        uint64_t key = 0;
        reinterpret_cast<uint64_t*(__fastcall*)(uint64_t*, uint32_t)>(slots.keyName)(&key, Sites::U32(record + Sites::MateriaKey));
        if (!key) return false;
        alignas(16) uint8_t more[0x40]{};
        uint8_t flag = 0;
        const uintptr_t row = reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t, uint64_t, void*, uint8_t*)>(slots.materiaRow)(slots.materiaTable, key, more, &flag);
        if (!row || Sites::U8(row + slots.type) != Sites::SummonMateria) return false;
        int level = Sites::U8(record + Sites::MateriaLevel);
        level = level < 1 ? 1 : level > Sites::MateriaLevels ? Sites::MateriaLevels : level;
        const uintptr_t materia[2] = {0, row};   // as the table's functions take it: they use the row only
        const uintptr_t name = Sites::Q(slots.names + 16 * (level - 1)), value = Sites::Q(slots.values + 16 * (level - 1));
        if (!Scan::At(name, Sites::TableEntryShape) || !Scan::At(value, Sites::TableEntryShape)) return false;
        std::memcpy(&c.spec, reinterpret_cast<const void*>(row + slots.spec), sizeof(c.spec));
        reinterpret_cast<uint64_t*(__fastcall*)(const uintptr_t*, uint64_t*)>(name)(materia, &c.command);
        c.value = int32_t(reinterpret_cast<float(__fastcall*)(const uintptr_t*)>(value)(materia));
        c.level = level;
        c.slot = slot;
        return c.spec != 0 && c.command != 0;
    }

    const CarriedBy& CarriedFor(uint8_t member)
    {
        static const CarriedBy none;
        uint8_t set = 0;
        const uintptr_t record = MemberRecord(member, set);
        if (!record) return none;
        CarriedBy& c = carried_by[member];
        int32_t ids[CarriedMax];
        std::memcpy(ids, reinterpret_cast<const void*>(record + slots.slot), 4);
        std::memcpy(ids + 1, reinterpret_cast<const void*>(record + slots.weapon), 4 * SocketsEach);
        std::memcpy(ids + 1 + SocketsEach, reinterpret_cast<const void*>(record + slots.armour), 4 * SocketsEach);
        const uint64_t now = GetTickCount64();
        const bool same = c.at && std::memcmp(ids, c.ids, sizeof(ids)) == 0;
        if (same && now - c.at < 1000) return c;
        std::memcpy(c.ids, ids, sizeof(ids));
        c.at = now;
        c.n = 0;
        if (!same) c.chosen = 0;
        for (int i = 0; i < CarriedMax; ++i) {
            Carried one;
            if (ReadCarried(ids[i], set, member, i == 0, one) && !FindCarried(c.all, c.n, one.command)) c.all[c.n++] = one;
        }
        if (!same && want_trace && c.Mixed())
            for (int i = 0; i < c.n; ++i) {
                const int s = SummonCommand(c.all[i].command);
                LogF("party member %u carries %s in %s slot: materia level %d, value %d", member, s < 0 ? "a summon" : SummonMps[s].name,
                     c.all[i].slot ? "the summon" : "a normal", c.all[i].level, c.all[i].value);
            }
        return c;
    }

    // As above, for one summon.
    bool SummonFitsAs(uint8_t member, uint64_t spec)
    {
        const uint64_t before = asked_summon;
        asked_summon = spec;
        const bool fits = SummonFits(member);
        asked_summon = before;
        return fits;
    }
    bool SummonFits(uint8_t member, uint64_t name)
    {
        if (SlotsOn()) {
            const CarriedBy& by = CarriedFor(member);
            if (const Carried* c = FindCarried(by.all, by.n, name)) return SummonFitsAs(member, c->spec);
        }
        return SummonFits(member);
    }

    // OwnSummon(out, member): "the party member's summon", of which the game knows one. Its checks before and in a fight
    // ask for it: does the fight let it in, is there room for it, has anyone one at all.
    uint64_t* __fastcall OwnSummonHook(uint64_t* out, uint8_t member)
    {
        if (!SlotsOn() || member >= Sites::PartyMembers || GetCurrentThreadId() != game_thread) return orig_own_summon(out, member);
        if (asked_summon) { *out = asked_summon; return out; }
        orig_own_summon(out, member);
        Timed timed;
        CarriedBy& by = const_cast<CarriedBy&>(CarriedFor(member));
        if (!by.Mixed()) return out;
        const uint64_t now = GetTickCount64();
        if (!by.chosen || now - by.chosen >= 250 || by.choice >= by.n) {
            by.chosen = now;
            const bool battle = reinterpret_cast<uint8_t(__fastcall*)()>(fight.gameMode)() == 2;
            by.choice = OwnChoice(by.all, by.n, [&](const Carried& c) { return !battle || SummonFitsAs(member, c.spec); });
        }
        *out = by.all[by.choice].spec;
        return out;
    }

    // CanPay(member, command, flag): the game asks it as a command is used. A summon must also fit this fight, which the
    // game has only asked about the member's one.
    CanPayFn orig_can_pay = nullptr;
    bool __fastcall CanPayHook(uint8_t member, uint64_t name, uint8_t flag)
    {
        if (!orig_can_pay(member, name, flag)) return false;
        return !SlotsOn() || SummonCommand(name) < 0 || SummonFits(member, name);
    }

    struct SwapGame
    {
        uint32_t SummonMode() { return fight_game.SummonMode(); }
        bool InBattle() { return fight_game.InBattle(); }
        bool CanSummon(uint8_t member)
        {
            return reinterpret_cast<MemberCheckFn>(swap.canSummon)(reinterpret_cast<void*>(fight_game.manager), member);
        }
        bool CanPay(uint8_t member, uint64_t name) { return OGSM::CanPay(member, name); }
        // As the game's menu does for a command of the Summon list. It copies the request.
        void Call(uint8_t member, uint64_t name)
        {
            alignas(16) uint8_t request[Sites::RequestSize]{};
            std::memcpy(request, &name, sizeof(name));
            request[Sites::RequestNoPartnerAt] = Sites::RequestNoPartner;
            const int32_t none = -1;
            std::memcpy(request + Sites::RequestMinusOneAt, &none, sizeof(none));
            reinterpret_cast<RequestFn>(swap.request)(member, request);
        }
        const char* SummonOf(uint64_t name)
        {
            const int i = SummonCommand(name);
            return i < 0 ? "summon" : SummonMps[i].name;
        }
        template <class... A> void Log(const char* fmt, A... a) { LogF(fmt, a...); }
    };
    SwapGame swap_game;
    SwapWatch<SwapGame> swap_watch(swap_game);

    // The summon manager's tick, once a frame, after the game's own.
    TickFn orig_manager_tick = nullptr;
    float rows_in = 0;
    uint32_t mode_logged = 0;
    void __fastcall ManagerTickHook(void* manager, float dt)
    {
        orig_manager_tick(manager, dt);
        cost.Frame();
        Timed timed;
        game_thread = GetCurrentThreadId();
        if (slots_found) HookSlots();
        if (!manager || ReadPtr(fight.manager) != uintptr_t(manager)) return;
        EnterCriticalSection(&lock);
        fight_game.manager = uintptr_t(manager);
        if (const uint32_t mode = fight_game.SummonMode(); mode != mode_logged) {
            if (want_trace) LogF("summons in this fight: mode %u -> %u", mode_logged, mode);
            mode_logged = mode;
        }
        fight_watch.Tick(director.settings, dt);
        if (swap_ready) swap_watch.Tick(dt);
        LeaveCriticalSection(&lock);
        if (!mp_ready && !dismiss_ready && !swap_ready) return;
        if ((rows_in -= dt > 0 ? dt : 0) > 0) return;
        rows_in = 1.f;
        KeepMp();
        KeepDismiss();
    }

    // ---- The Summon list: what a summon costs, and whether the party member can pay. ----
    bool drawing = false;
    int32_t draw_cost = 0;
    bool draw_enough = true;

    // Has the page's party member the MP for this command too? Asked for every row shown; notes the cost for RowTextHook
    // while a row is drawn.
    bool AndMp(bool atb, void* menu, uint64_t name)
    {
        if (want_mp == MpCost::Off || !mp_ready) return atb;
        Timed timed;
        RowRef row;
        reinterpret_cast<FindRowFn>(command.findRow)(&row, name);
        const int32_t cost = row.row ? *reinterpret_cast<const int32_t*>(row.row + command.mp) : 0;
        if (cost <= 0) return atb;
        const uint8_t member = *(static_cast<const uint8_t*>(menu) + command.pageMember);
        void* character = reinterpret_cast<CharacterFn>(command.character)(0, member);
        void* battle = character ? reinterpret_cast<BattleOfFn>(command.battleOf)(character) : nullptr;
        const bool enough = !battle || reinterpret_cast<EnoughMpFn>(command.enoughMp)(battle, name, &row, 0);
        if (drawing) {
            // The cost to this party member, as the spell list shows it (equipment can lower it).
            draw_cost = battle ? reinterpret_cast<MpCostFn>(command.mpCost)(name, &row, battle, false) : cost;
            draw_enough = enough;
        }
        return atb && enough;
    }

    // "Has this page's party member the ATB for this command?": of the Summon list, and of the Summon Abilities list,
    // where a summon's command is one the mod put there.
    // An action's cost is given back. Not a summon call's once the summon is out (KeepPaid).
    void __fastcall CostBackHook(void* battle, const RowRef* row)
    {
        {
            Timed timed;
            const int64_t paid = battle ? ReadU32(uintptr_t(battle) + command.paidMp) : 0;
            if (paid > 0 && row && row->row && want_mp != MpCost::Off) {
                int at = -1;
                for (int i = 0; i < SummonMpCount && at < 0; ++i)
                    if (mp_names[i] && FindRow(mp_names[i]) == row->row) at = i;
                EnterCriticalSection(&lock);
                const uint32_t mode = fight_game.SummonMode();
                LeaveCriticalSection(&lock);
                if (KeepPaid(at >= 0, int32_t(paid), mode)) Put(uintptr_t(battle) + command.paidMp, int32_t(0));
                if (at >= 0 && want_trace)
                    LogF("%s: the call's %d MP %s", SummonMps[at].name, int(paid),
                         mode == SummonMode::Out ? "stay paid" : "are given back (no summon came)");
            }
        }
        orig_cost_back(battle, row);
    }
    bool __fastcall GreyHook(void* menu, const uint64_t* name)
    {
        const bool can = AndMp(orig_grey(menu, name), menu, *name);
        if (!SlotsOn() || SummonCommand(*name) < 0) return can;
        return can && SummonFits(*(static_cast<const uint8_t*>(menu) + command.pageMember), *name);
    }
    bool __fastcall AbilityGreyHook(void* menu, const uint64_t* name)
    {
        const bool atb = orig_ability_grey(menu, name);
        if (SummonCommand(*name) < 0) return atb;
        return AndMp(atb, menu, *name) && SummonFits(*(static_cast<const uint8_t*>(menu) + command.pageMember), *name);
    }

    uintptr_t __fastcall RowDrawHook(void* menu, void* widget, int32_t index)
    {
        drawing = true;
        draw_cost = 0;
        const uintptr_t r = orig_draw(menu, widget, index);
        drawing = false;
        return r;
    }
    uintptr_t __fastcall AbilityDrawHook(void* menu, void* widget, int32_t index)
    {
        drawing = true;
        draw_cost = 0;
        const uintptr_t r = orig_ability_draw(menu, widget, index);
        drawing = false;
        return r;
    }

    // Writes a list row's texts. For a summon's row with a cost: the MP cost, the way the game's own spell list has it
    // (kind 1, the number, shown, enough MP or not).
    uintptr_t __fastcall RowTextHook(void* parts, uint8_t* row, uint32_t kind)
    {
        if (!drawing || kind != 0 || draw_cost <= 0) return orig_text(parts, row, kind);
        int32_t& mp = *reinterpret_cast<int32_t*>(row + Sites::RowMp);
        uint8_t& shown = *(row + Sites::RowMpShown);
        int32_t& enough = *reinterpret_cast<int32_t*>(row + Sites::RowMpEnough);
        const int32_t mp0 = mp, enough0 = enough;
        const uint8_t shown0 = shown;
        mp = draw_cost;
        shown = 1;
        enough = draw_enough ? 1 : 0;
        const uintptr_t r = orig_text(parts, row, Sites::RowKindMp);
        mp = mp0;
        shown = shown0;
        enough = enough0;
        return r;
    }

    // ---- The Summon Abilities list: after the summon's own, the party member's summons and Dismiss Summon. ----

    // Adds a command to the list the way the game's own fill does.
    void AppendCommand(void* list, uint64_t name)
    {
        struct List { uint8_t* entries; int32_t count, max; };
        List& l = *static_cast<List*>(list);
        alignas(16) uint8_t entry[Sites::CommandEntrySize]{};
        reinterpret_cast<VoidFn>(command.entryMake)(entry);
        const uint64_t one = 1;
        std::memcpy(entry, &one, sizeof(one));
        std::memcpy(entry + command.entryName, &name, sizeof(name));
        const int32_t at = l.count++;
        if (l.count > l.max) reinterpret_cast<VoidFn>(command.listGrow)(list);
        reinterpret_cast<EntryCopyFn>(command.entryCopy)(l.entries + size_t(at) * Sites::CommandEntrySize, entry);
        reinterpret_cast<VoidFn>(command.entryFree)(entry);
    }

    // The summon with this row name (an index into SummonMps), or -1. A summon can have more than one row, and its
    // materia then names another than ours (Odin's does): SameSummon knows them.
    int SummonOfSpec(uint64_t spec)
    {
        static uint64_t last = 0;
        static int last_index = -1;
        for (int i = 0; spec && i < SummonMpCount; ++i)
            if (spec_names[i] == spec) return i;
        if (!spec || spec == last) return spec ? last_index : -1;
        rb::Name name;
        std::memcpy(&name, &spec, sizeof(spec));
        const std::wstring text = rb::Wide(rb::NameText(name));
        last = spec;
        last_index = -1;
        for (int i = 0; i < SummonMpCount; ++i)
            if (SameSummon(text.c_str(), SummonMps[i].spec, SummonMps[i].name)) last_index = i;
        LogF("a party member's own summon is the row %ls: %s", text.c_str(), last_index < 0 ? "not one we know" : SummonMps[last_index].name);
        return last_index;
    }

    // The command that calls the party member's own summon, or 0.
    uint64_t OwnSummonCommand(uint8_t member)
    {
        if (member >= Sites::PartyMembers) return 0;
        uint64_t own = 0;
        reinterpret_cast<OwnSummonFn>(swap.ownSummon)(&own, member);
        const int i = SummonOfSpec(own);
        return i < 0 ? 0 : mp_names[i];
    }

    uintptr_t __fastcall ListFillHook(void* list, void* summon, int32_t level)
    {
        if (GetTickCount64() - words_asked > 60000) words_stale = true;   // the language may have changed: for the next time
        const bool any = static_cast<const RowRef*>(summon)->row != 0;    // the summon that is out has a table row
        const uintptr_t r = orig_list(list, summon, level);
        if (!any) return r;
        Timed timed;
        if (want_freely && swap_ready) {
            const uint8_t member = *(static_cast<const uint8_t*>(list) - swap.pageList + command.pageMember);
            const CarriedBy* by = SlotsOn() && member < Sites::PartyMembers ? &CarriedFor(member) : nullptr;
            if (by && by->Mixed()) {
                for (int i = 0; i < by->n; ++i)
                    if (SummonCommand(by->all[i].command) >= 0) AppendCommand(list, by->all[i].command);
            } else if (const uint64_t own = OwnSummonCommand(member)) {
                AppendCommand(list, own);
            }
        }
        if (dismiss_name) AppendCommand(list, dismiss_name);
        return r;
    }

    // A command of the Summon Abilities was chosen. The mod's own do nothing in the game: both ask the summon that is out
    // to leave, and a summon's command has the party member call that one next.
    uintptr_t __fastcall PerformHook(uint64_t name, void* target, uint8_t member)
    {
        const bool dismiss = dismiss_row_name && name == dismiss_row_name;
        const int summon = dismiss || !swap_ready ? -1 : SummonCommand(name);
        if (!dismiss && summon < 0) return orig_perform(name, target, member);
        reinterpret_cast<VoidFn>(command.release)(target);   // the callee releases it, as the game's own does
        // The list greys the row without the ATB or MP for it. CanPay is asked when it is called (SwapWatch): it also
        // wants the party member free to act, and right now the member is giving this command.
        if (!dismiss && !SummonFits(member, name)) {
            LogF("swap: party member %u can't call %s now", member, SummonMps[summon].name);
            return 0;
        }
        EnterCriticalSection(&lock);
        if (dismiss) {
            swap_watch.Cancel("Dismiss Summon was chosen");
            director.Dismiss();
        } else {
            LogF("swap: party member %u chose %s", member, SummonMps[summon].name);
            swap_watch.Ask(member, name);
            director.Dismiss("swapped", true);
        }
        LeaveCriticalSection(&lock);
        return 0;
    }

    // ---- Summon materia in normal slots: how one arrives, the materia menus, and no materia in two places. ----

    // The game starts a summon that was called (manager, the summon, who called it, materia level, name, own level).
    using StartSummonFn = bool(__fastcall*)(void*, const uint64_t*, void*, int32_t, const uint64_t*, int32_t);
    StartSummonFn orig_start_summon = nullptr;
    bool __fastcall StartSummonHook(void* manager, const uint64_t* spec, void* character, int32_t level, const uint64_t* name, int32_t own)
    {
        if (SlotsOn() && spec && character) {
            Timed timed;
            const int s = SummonOfSpec(*spec);
            const uint8_t member = reinterpret_cast<uint8_t(__fastcall*)(void*)>(slots.memberOf)(character);
            if (s >= 0 && member < Sites::PartyMembers) {
                const CarriedBy& by = CarriedFor(member);
                const uintptr_t kept = reinterpret_cast<uintptr_t(__fastcall*)(uint8_t)>(slots.slotOf)(member);
                const uint64_t slotCommand = kept ? Sites::Q(kept + slots.slotCommand) : 0;
                const Arrival a = ArriveAs({level, own}, mp_names[s], slotCommand, FindCarried(by.all, by.n, mp_names[s]));
                if (want_trace)
                    LogF("party member %u calls %s: materia level %d, own level %d%s", member, SummonMps[s].name, a.level, a.value,
                         a.level != level || a.value != own ? " (from a normal slot; the game had not counted it)" : "");
                level = a.level;
                own = a.value;
            }
        }
        return orig_start_summon(manager, spec, character, level, name, own);
    }

    void GrowList(IdList& list, int32_t had) { reinterpret_cast<void(__fastcall*)(IdList*, int32_t)>(slots.grow)(&list, had); }

    // A materia screen with tabs opened and worked out which it has.
    template <class T>
    T& FieldOf(void* menu, uint32_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(menu) + offset); }
    void AddSummonTab(void* menu, int which)
    {
        if (!SlotsOn() || !menu) return;
        TabRow& row = FieldOf<TabRow>(menu, slots.tabRow[which]);
        const IdList& summons = FieldOf<IdList>(menu, slots.tabSummons[which]);
        void* lists = static_cast<uint8_t*>(menu) + slots.tabLists[which];
        const auto find = [&](uint8_t tab) -> IdList* {
            int32_t at = -1;
            reinterpret_cast<int32_t*(__fastcall*)(void*, int32_t*, uint8_t)>(slots.tabFind)(lists, &at, tab);
            return at < 0 ? nullptr : reinterpret_cast<IdList*>(Sites::Q(uintptr_t(lists)) + size_t(at) * Sites::TabListSize + Sites::TabListAt);
        };
        const auto add = [&](uint8_t tab) {
            IdList copy{nullptr, summons.count, 0};       // the game's own memory; it takes it over
            GrowList(copy, 0);
            std::memcpy(copy.items, summons.items, sizeof(int32_t) * size_t(summons.count));
            struct { uint8_t* tab; IdList* list; } entry{&tab, &copy};
            int32_t at = -1;
            reinterpret_cast<int32_t*(__fastcall*)(void*, int32_t*, void*)>(slots.tabAdd)(lists, &at, &entry);
        };
        const bool given = GiveSummonTab(row, summons, find, add, GrowList,
                                         [&] { reinterpret_cast<void(__fastcall*)(TabRow*)>(slots.tabRowGrow)(&row); });
        if (want_trace) LogF("materia screen %d: %d tabs, %d summon materia%s", which, row.count, summons.count, given ? ", with a tab" : "");
    }
    rb::Handle materia_screens[2];                        // the last of each that opened
    VoidFn orig_tabs = nullptr, orig_quick_tabs = nullptr;
    void __fastcall TabsHook(void* menu)
    {
        orig_tabs(menu);
        AddSummonTab(menu, 0);
        materia_screens[0] = rb::Handle(static_cast<rb::Object>(menu));
    }
    void __fastcall QuickTabsHook(void* menu)
    {
        orig_quick_tabs(menu);
        AddSummonTab(menu, 1);
        materia_screens[1] = rb::Handle(static_cast<rb::Object>(menu));
    }
    // Gives the tab the game does not use the summon materia's icon.
    void SetTabIcon(uint8_t from, uint8_t to)
    {
        for (const uintptr_t at : slots.tabIcon)
            if (at && Sites::U8(at) == from) rb::WriteCode(at, &to, 1);
    }

    // The mod emptied a party member's summon slot (or a weapon or armour slot): the open screens draw it again. The game
    // draws only the slots it changed itself.
    void DrawSlots(uint8_t member, bool summonSlot)
    {
        using PipFn = void(__fastcall*)(void*, uint8_t);
        if (void* menu = materia_screens[0].Get()) {
            const int32_t shown = FieldOf<int32_t>(menu, slots.shown);
            const IdList& of = FieldOf<IdList>(menu, slots.members0);      // one byte each
            if (of.items && shown >= 0 && shown < of.count && reinterpret_cast<const uint8_t*>(of.items)[shown] == member) {
                if (summonSlot) reinterpret_cast<PipFn>(slots.pip[0])(menu, member);
                for (uint8_t armour = 0; !summonSlot && armour < 2; ++armour)
                    reinterpret_cast<void(__fastcall*)(void*, uint8_t, uint8_t)>(slots.sockets)(menu, member, armour);
            }
        }
        if (void* menu = materia_screens[1].Get()) {
            uint8_t& noted = FieldOf<uint8_t>(menu, slots.noted);
            const uint8_t was = noted;
            if (summonSlot) reinterpret_cast<PipFn>(slots.pip[1])(menu, member);
            for (uint8_t armour = 0; !summonSlot && armour < 2; ++armour) {
                void* row[8]{};
                void** of = reinterpret_cast<void**(__fastcall*)(void**, uint8_t)>(armour ? slots.armourRow : slots.weaponRow)(row, member);
                reinterpret_cast<void(__fastcall*)(void*, uint8_t, uint8_t, void*)>(slots.row)(menu, member, uint8_t(1 + armour), *of);
            }
            noted = was;
        }
    }

    // The game has two more materia screens, without tabs. A weapon or armour slot was chosen in one: its list gets the
    // summon materia too. The screen sorts the list next, and fills both lists anew whenever it refreshes.
    void ListSummonMateria(void* menu, int which)
    {
        if (!SlotsOn() || !menu) return;
        ListAlso(FieldOf<IdList>(menu, slots.all[which]), FieldOf<IdList>(menu, slots.summons[which]), GrowList);
        if (want_trace) LogF("materia screen without tabs %d", which);
    }
    using PressFn = uintptr_t(__fastcall*)(void*, uintptr_t, uintptr_t, uintptr_t);
    PressFn orig_press = nullptr, orig_party_press = nullptr;
    uintptr_t __fastcall MenuPressHook(void* menu, uintptr_t a, uintptr_t b, uintptr_t c)
    {
        ListSummonMateria(menu, 0);
        return orig_press(menu, a, b, c);
    }
    uintptr_t __fastcall PartyMenuPressHook(void* menu, uintptr_t a, uintptr_t b, uintptr_t c)
    {
        ListSummonMateria(menu, 1);
        return orig_party_press(menu, a, b, c);
    }

    // A change of weapon or armour slots is about to be made: a materia that goes into one leaves the summon slot it was
    // in. The game looks for it in the other slots only.
    VoidFn orig_refresh = nullptr;
    void __fastcall SocketsRefreshHook(void* change)
    {
        for (uint8_t m = 0; slots_ready && m < Sites::PartyMembers; ++m) {
            uint8_t set = 0;
            const uintptr_t record = MemberRecord(m, set);
            if (!record || !Sockets::Holds(static_cast<const uint8_t*>(change), int32_t(Sites::U32(record + slots.slot)))) continue;
            LogF("party member %u: the materia of the summon slot goes into a normal slot", m);
            reinterpret_cast<void(__fastcall*)(uint8_t)>(slots.remove)(m);
            DrawSlots(m, true);
        }
        orig_refresh(change);
    }

    // And the other way: a materia that goes into a member's summon slot leaves the normal slot it was in. The game sees
    // to that only when it was another member's.
    using EquipFn = uintptr_t(__fastcall*)(void*, uint8_t, int32_t);
    EquipFn orig_equip = nullptr;
    uintptr_t __fastcall SummonEquipHook(void* party, uint8_t member, int32_t id)
    {
        uint8_t set = 0;
        const uintptr_t record = slots_ready && id != -1 ? MemberRecord(member, set) : 0;
        using SetFn = void(__fastcall*)(uint8_t, int32_t, int32_t);
        bool moved = false;
        for (int i = 0; record && i < 2 * SocketsEach; ++i) {
            const bool weapon = i < SocketsEach;
            const int socket = i % SocketsEach;
            if (int32_t(Sites::U32(record + (weapon ? slots.weapon : slots.armour) + 4 * socket)) != id) continue;
            LogF("party member %u: a materia goes from %s slot %d into the summon slot", member, weapon ? "weapon" : "armour", socket + 1);
            reinterpret_cast<SetFn>(weapon ? slots.weaponSet : slots.armourSet)(member, socket, -1);
            moved = true;
        }
        const uintptr_t result = orig_equip(party, member, id);
        if (moved) DrawSlots(member, false);
        return result;
    }

    // ---- Damage past 9,999. ----
    using LimitFn = void(__fastcall*)(double*, void*, void*, bool, uint8_t);
    LimitFn orig_limit = nullptr;
    int limit_logs = 0;
    bool IsSummon(void* attacker)
    {
        if (!attacker) return false;
        void* battle = reinterpret_cast<BattleOfFn>(damage.battleOf)(attacker);
        if (!battle) return false;
        const auto summon = *reinterpret_cast<bool(__fastcall**)(void*)>(*static_cast<uintptr_t*>(battle) + damage.summonSlot);
        return summon(battle);
    }
    void __fastcall LimitDamageHook(double* amount, void* attacker, void* target, bool mp, uint8_t flags)
    {
        const double before = *amount;
        orig_limit(amount, attacker, target, mp, flags);
        Timed timed;
        if (mp || !DamageCut(before, *amount)) return;
        const bool summon = IsSummon(attacker);
        EnterCriticalSection(&lock);
        const bool scene = director.SceneNow();
        LeaveCriticalSection(&lock);
        if (want_break && (summon || scene)) *amount = DamageUncut(before);
        if (want_trace && limit_logs < 60) {
            ++limit_logs;
            LogF("damage: %.0f, cut by the game to 9999%s; attacker %s%s", before,
                 *amount > DamageLimit ? ", let through" : "", summon ? "a summon" : "not a summon",
                 scene ? ", during a summon's cut-scene" : "");
        }
    }

    // ---- Settings file and the background thread. ----
    std::filesystem::file_time_type ini_time{};

    void LoadSettings(bool first)
    {
        const auto path = std::filesystem::path(rb::ModFolder()) / "OGSummoningMechanics.ini";
        std::error_code ec;
        const auto when = std::filesystem::last_write_time(path, ec);
        if (ec) {
            if (first) LogLine("settings: no OGSummoningMechanics.ini; using the defaults");
            return;
        }
        if (!first && when == ini_time) return;
        ini_time = when;
        std::ifstream f(path);
        const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        Settings s;
        std::string notes;
        ParseSettings(text, s, notes);
        EnterCriticalSection(&lock);
        director.settings = Effective(s);
        LeaveCriticalSection(&lock);
        want_freely = s.freely;
        want_slots = s.anySlot;
        want_mp = s.mpCost;
        want_dismiss = s.dismiss;
        want_break = s.breakLimit;
        want_trace = s.trace;
        want_log = s.log;
        LogLine(std::string(first ? "settings: " : "settings changed: ") + Describe(s) + notes);
    }

    void WatchSettings()   // a thread of its own: reading a file is not for the game's
    {
        for (;;) {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            LoadSettings(false);
        }
    }

    // ---- Start. ----
    // Puts `mine` in front of a game function whose first bytes are the ones we know, sharing it with other mods. "" or why not.
    template <class F> void HookIf(std::string& why, const char* name, uintptr_t target, const char* entry, F* mine, F** original)
    {
        if (!why.empty()) return;
        uint8_t bytes[16]{};
        const std::vector<int> want = Scan::Parse(entry);
        if (!target || want.size() > sizeof(bytes) || !rb::FileBytes(target, bytes, sizeof(bytes)) || !Scan::Matches(bytes, want))
            why = std::string(name) + ": entry bytes differ";
        else if (!rb::Hook(name, target, mine, original))
            why = std::string(name) + " could not be hooked";
    }

    void HookSummons(const Sites::All& all)
    {
        std::string why = all.why.summons;
        // TimeUp starts "mov rax,rsp; mov [rax+10h],rbx"; Tick starts "mov [rsp+8],rbx".
        HookIf(why, "TimeUp", sites.timeUp, "48 8B C4 48 89 58 10", &TimeUpHook, &orig_time_up);
        HookIf(why, "Tick", sites.tick, "48 89 5C 24 08", &TickHook, &orig_tick);
        summons_ready = why.empty();
        LogLine(summons_ready ? std::string("on: summon hooks in place") : "off: " + why + "; summons keep the game's rules");
    }

    void HookGauge(const Sites::All& all)
    {
        std::string why = all.why.gauge;
        HookIf(why, "GaugeFill", gauge.fill, "48 89 5C 24 08", &FillHook, &orig_fill);
        LogLine(why.empty() ? std::string("on: gauge hook in place") : "gauge off: " + why + "; it fills at the game's pace");
    }

    // An option that cannot be hooked stays off; the rest of the mod is not affected.
    void HookOptions(const Sites::All& all)
    {
        std::string why = all.why.fight;
        if (why.empty()) {
            HookIf(why, "ManagerTick", fight.tick, "40 53 B8 30 00 00 00", &ManagerTickHook, &orig_manager_tick);
            if (!all.why.body.empty()) LogLine("summons walk after a cut-scene ultimate off: " + all.why.body);
            std::string own = all.why.summons.empty() && sites.removeNow ? "" : "not found as expected";
            HookIf(own, "RemoveNow", sites.removeNow, "48 89 5C 24 08", &RemoveNowHook, &orig_remove_now);
            LogLine(own.empty() ? std::string("on: summons that end their ultimate by leaving stay too")
                                : "summons that end their ultimate by leaving (Posh Chocobo) do so: " + own);
        }
        const bool ticks = why.empty();
        LogLine(ticks ? std::string("on: NoStagger and SeveralSummons are available")
                      : "NoStagger, SeveralSummons and SummonFreely off: " + why);
        if (ticks)
            LogLine(ready_time ? std::string("on: SummonFreely is available")
                               : "on: SummonFreely is available, but the gauge can empty and fill again before you summon: " + all.why.readyTime);
        LogLine(pace_found ? std::string("on: AttackPace is available") : "AttackPace off: " + all.why.pace);

        why = all.why.damage;
        HookIf(why, "LimitDamage", damage.limit, "48 89 5C 24 08", &LimitDamageHook, &orig_limit);
        LogLine(why.empty() ? std::string("on: BreakDamageLimit is available") : "BreakDamageLimit off: " + why);

        why = all.why.command;
        if (why.empty() && !ticks) why = "the summon manager's tick is not hooked";
        if (!why.empty()) {
            LogLine("MPCost, DismissCommand and swapping summons off: " + why);
        } else {
            // The MP cost: a row is drawn (RowDraw) with its grey state (Grey) and its number (RowText).
            HookIf(why, "RowDraw", command.rowDraw, "48 89 5C 24 20", &RowDrawHook, &orig_draw);
            HookIf(why, "RowText", command.rowText, "48 8B C4 48 89 58 10", &RowTextHook, &orig_text);
            HookIf(why, "Grey", command.grey, "40 53 B8 40 00 00 00", &GreyHook, &orig_grey);
            HookIf(why, "CostBack", command.costBack, "48 89 5C 24 10", &CostBackHook, &orig_cost_back);
            mp_ready = why.empty();
            LogLine(mp_ready ? std::string("on: MPCost is available") : "MPCost off: " + why);
            // Dismiss Summon: the list is filled (ListFill) and one of its commands is used (Perform).
            why = summons_ready ? "" : "the summon hooks are not in place";
            HookIf(why, "Perform", command.perform, "48 89 5C 24 08", &PerformHook, &orig_perform);
            HookIf(why, "ListFill", command.listFill, "48 89 5C 24 18", &ListFillHook, &orig_list);
            dismiss_ready = why.empty();
            LogLine(dismiss_ready ? std::string("on: DismissCommand is available") : "DismissCommand off: " + why);
            // Swapping: in the same list, where a summon's command is greyed (AbilityGrey) and drawn (AbilityDraw) with its
            // MP cost.
            if (why.empty()) why = all.why.swap;
            HookIf(why, "AbilityGrey", swap.abilityGrey, "40 53 B8 50 00 00 00", &AbilityGreyHook, &orig_ability_grey);
            HookIf(why, "AbilityDraw", swap.abilityDraw, "48 89 5C 24 20", &AbilityDrawHook, &orig_ability_draw);
            swap_ready = why.empty();
            LogLine(swap_ready ? std::string("on: with SummonFreely, a summon that is out can be swapped") : "swapping summons off: " + why);
        }

        // Summon materia in normal slots: hooked at the manager's first tick (HookSlots).
        why = swap_ready ? all.why.slots : "swapping summons is off";
        slots_found = why.empty();
        if (!slots_found) LogLine("SummonsInAnySlot off: " + why);
    }

    // At the summon manager's first tick, on the game's own thread. Another mod that calls the same functions may compare
    // their first bytes with the game's when it starts (Materia Loadouts does up to 1.1.0), whichever of us starts first.
    void HookSlots()
    {
        slots_found = false;
        std::string why;
        HookIf(why, "SocketsRefresh", slots.refresh, "48 89 5C 24 08", &SocketsRefreshHook, &orig_refresh);
        HookIf(why, "SummonEquip", slots.equip, "48 89 5C 24 20", &SummonEquipHook, &orig_equip);
        HookIf(why, "OwnSummon", swap.ownSummon, "40 53 B8 30 00 00 00", &OwnSummonHook, &orig_own_summon);
        HookIf(why, "CanPay", swap.canPay, "48 89 5C 24 08", &CanPayHook, &orig_can_pay);
        HookIf(why, "StartSummon", slots.start, "48 89 5C 24 08", &StartSummonHook, &orig_start_summon);
        HookIf(why, "MenuPress", slots.press[0], "48 89 5C 24 20", &MenuPressHook, &orig_press);
        HookIf(why, "PartyMenuPress", slots.press[1], "40 55 53 56 57", &PartyMenuPressHook, &orig_party_press);
        HookIf(why, "Tabs", slots.tabs[0], "40 55 53 56 57", &TabsHook, &orig_tabs);
        HookIf(why, "QuickTabs", slots.tabs[1], "40 55 53 56 57", &QuickTabsHook, &orig_quick_tabs);
        slots_ready = why.empty();
        if (slots_ready) SetTabIcon(UnusedIcon, SummonIcon);
        LogLine(slots_ready ? std::string("on: SummonsInAnySlot is available") : "SummonsInAnySlot off: " + why);
    }

    Sites::All found;
    bool Search()   // the mod's start thread, while the game starts
    {
        InitializeCriticalSection(&lock);
        LoadSettings(true);
        wchar_t path[2048]{};
        GetModuleFileNameW(nullptr, path, DWORD(std::size(path)) - 1);
        if (!Sites::FindAll(path, uintptr_t(GetModuleHandleW(nullptr)), found)) {
            LogLine("off: " + found.why.map);
            return false;
        }
        for (const std::string& line : found.log) LogLine(line);
        return true;
    }
    bool Ready()   // the game's thread, in its first frame
    {
        sites = found.summons;
        sites_body = found.body;
        gauge = found.gauge;
        bar = found.bar;
        fight = found.fight;
        ready_time = found.readyTime;
        pace = found.pace;
        damage = found.damage;
        command = found.command;
        swap = found.swap;
        slots = found.slots;
        bar_found = found.why.bar.empty();
        pace_found = found.why.pace.empty();
        if (!bar_found) LogLine("summon bar off: " + found.why.bar + "; the bar stays hidden after the arrival ultimate");
        game.FindFunctions();
        HookSummons(found);
        HookGauge(found);
        HookOptions(found);
        std::thread(WatchSettings).detach();
        return true;
    }
}

RB_START({.id = "OGSummoningMechanics", .name = "OG Summoning Mechanics", .version = OGSM::Version, .old_folders = {"OGSummoningMechanics"},
          .search = OGSM::Search, .ready = OGSM::Ready})
