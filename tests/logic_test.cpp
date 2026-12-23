// Offline tests for OG Summoning Mechanics' decisions (native/src/logic.hpp, options.hpp) and settings (settings.hpp).
//
// A small simulator stands in for the game's summon controller. It follows what the game's code does on Steam and
// Epic 1.005, as read from the executable (see docs/HOW-IT-WORKS.md): the TimeUp countdown and its checks, the state
// machine the Tick runs (1 -> 2 -> 5 -> 6 for a cut-scene ultimate, 8 -> RequestReturn for an on-field one,
// 3 -> 4 -> 5 -> 6 for a departure), SetBattleBehavior's rules and RequestReturn. Then each case runs a summon from
// arrival until it is gone and checks what a player would see: how many ultimates, when, how long it fought, how it
// left. Build and run with tests/Run-Tests.ps1.
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <map>
#include <vector>

#include "../native/src/logic.hpp"
#include "../native/src/options.hpp"
#include "../native/src/settings.hpp"
#include "../native/src/slots.hpp"

using namespace OGSM;

namespace
{
    constexpr float Dt = 1.f / 30.f;
    constexpr float CutSceneSeconds = 12.f;   // an ultimate cut-scene
    constexpr float OnFieldWait = 6.f;        // state 8's wait before the game sends an on-field-ultimate summon away
    constexpr float DepartSeconds = 2.f;      // the departure action

    struct Ctrl
    {
        uint8_t state = 0, prev = 0, behavior = Behavior::Appear;
        float time = 60;
        bool frozen = false, ultBegun = false, cutscene = true;
        uint32_t reason = 0, holdReason = 3;   // 0: a party member is using a command
        uint8_t type = 0;
        uint64_t id = 1;
        int holdCalls = 0;          // the game holds the ultimate for this many TimeUp calls
        float cutLeft = 0, waitOnField = 0, departLeft = 0;
        // what happened
        int ultimates = 0, returns = 0;
        float firstUltimateAt = -1, clock = 0, fought = 0, foughtAfterUltimate = 0;
        bool removedByUltimate = false, departed = false;
        // what the game would draw (Trace looks)
        bool drawn = true, hasPawn = true;
        float x = 0, y = 0, z = 0;
        float cutX = 0, cutZ = 0;   // where the cut-scene leaves it, from where it was
        float shownAt = -1;         // its height when it was shown again
        // its attacks: the AI waits `wait` seconds between them (the row says rowWait)
        float rowWait = 5, wait = 5, attackIn = 5;
        int attacks = 0, waitSets = 0;
    };

    struct World
    {
        bool summonerDown = false, partyDown = false, paused = false, allowed = true;
        uint64_t nowMs = 0;
        std::vector<std::string> log;
    } W;

    bool GameSetBehavior(Ctrl& c, uint8_t nb)   // SetBattleBehavior
    {
        const uint8_t cur = c.behavior;
        if (nb == cur) return false;
        if (cur == Behavior::Appear) c.ultBegun = false;   // "appear finished" virtual
        if (cur != Behavior::BattleLoop && nb == Behavior::CommandExecute) return false;
        const bool notResetOrMove = !(nb == Behavior::ResetLocation || nb == Behavior::MoveToAnother);
        if (cur == Behavior::Hide && notResetOrMove) return false;
        if (cur == Behavior::MoveToAnother) { c.prev = c.state; c.state = State::Fight; }
        c.behavior = nb;
        return true;
    }

    void GameRequestReturn(Ctrl& c)
    {
        ++c.returns;
        c.prev = c.state;
        c.state = State::Return;
        GameSetBehavior(c, Behavior::DoNothing);
    }

    bool GameTimeUp(Ctrl& c, float dt)   // the game's TimeUp (state 7)
    {
        c.reason = 0;
        if (W.summonerDown && !c.frozen && !W.partyDown) c.time = 0;
        if (c.behavior != Behavior::AcceptingCommands && !W.paused && !c.frozen) c.time -= dt;
        if (c.time > 0) return c.state == State::Fight;
        c.time = 0;
        W.allowed = false;   // AllowOrders(false)
        if (c.holdCalls > 0) { --c.holdCalls; c.reason = c.holdReason; return c.state == State::Fight; }
        if (c.behavior != Behavior::Return && !GameSetBehavior(c, Behavior::Return)) return c.state == State::Fight;
        ++c.ultimates;
        if (c.firstUltimateAt < 0) c.firstUltimateAt = c.clock;
        c.prev = c.state;
        if (c.cutscene) c.state = State::Start;
        else { c.ultBegun = true; c.state = State::OnField; c.waitOnField = 0; }
        c.reason = 6;
        return c.state == State::Fight;
    }

    template <class TimeUp>
    void GameTick(Ctrl& c, float dt, TimeUp&& timeUp)   // the base Tick and its dispatcher
    {
        c.clock += dt;
        if (c.behavior == Behavior::Appear) return;
        switch (c.state) {
        case State::Start: c.ultBegun = true; c.cutLeft = CutSceneSeconds; c.prev = c.state; c.state = State::CutScene; break;
        case State::CutScene:
            c.cutLeft -= dt;
            if (c.cutLeft <= 0) { c.prev = c.state; c.state = State::Remove; c.x += c.cutX; c.z += c.cutZ; }
            break;
        case State::Return: c.departLeft = DepartSeconds; c.prev = c.state; c.state = State::Departing; break;
        case State::Departing: break;   // the departure ends in a callback, see Step()
        case State::Remove: c.removedByUltimate = true; c.prev = c.state; c.state = State::Gone; break;
        case State::Fight:
            c.fought += dt;
            if (c.ultimates > 0) c.foughtAfterUltimate += dt;
            if ((c.attackIn -= dt) <= 0) { ++c.attacks; c.attackIn = c.wait; }
            timeUp(&c, dt);
            break;
        case State::OnField:
            c.waitOnField += dt;
            if (c.waitOnField >= OnFieldWait) { GameRequestReturn(c); c.waitOnField = 0; }
            break;
        default: break;
        }
    }

    struct FakeGame
    {
        static Ctrl& C(void* c) { return *static_cast<Ctrl*>(c); }
        uint8_t State(void* c) { return C(c).state; }
        void SetState(void* c, uint8_t s) { C(c).prev = C(c).state; C(c).state = s; }
        float Time(void* c) { return C(c).time; }
        void SetTime(void* c, float t) { C(c).time = t; }
        bool Frozen(void* c) { return C(c).frozen; }
        bool UltimateBegun(void* c) { return C(c).ultBegun; }
        uint32_t Reason(void* c) { return C(c).reason; }
        uint8_t Type(void* c) { return C(c).type; }
        uint64_t Id(void* c) { return C(c).id; }
        bool SummonerDown() { return W.summonerDown && !W.partyDown; }
        bool SetBehavior(void* c, uint8_t b) { return GameSetBehavior(C(c), b); }
        void RequestReturn(void* c) { GameRequestReturn(C(c)); }
        bool canRemove = true;
        int removed = 0;   // the game's RemoveNow: states 5 and 6 in one call
        bool RemoveNow(void* c) { if (!canRemove) return false; ++removed; C(c).prev = State::Remove; C(c).state = State::Gone; return true; }
        float RowWait(void* c) { return C(c).rowWait; }
        float Wait(void* c) { return C(c).wait; }
        void SetWait(void* c, float s) { C(c).wait = s; ++C(c).waitSets; }
        int shows = 0, puts = 0;
        void Show(void* c) { ++shows; C(c).shownAt = C(c).z; }
        int orders = 0, noted = 0, woken = 0;
        void TakeOrders(void*) { ++orders; AllowOrders(); }
        void AllowOrders() { W.allowed = true; }
        void NoteBody(void*) { ++noted; }
        void WakeBody(void*) { ++woken; }
        void KeepSeats(void*) { ++seats; }
        int seats = 0;
        Place Feet(void* c)
        {
            Place p;
            p.ok = C(c).hasPawn;
            p.x = C(c).x;
            p.y = C(c).y;
            p.z = C(c).z;
            return p;
        }
        void PutAt(void* c, const Place& p) { ++puts; C(c).x = p.x; C(c).y = p.y; C(c).z = p.z; }
        // The HUD summon bar: what the game answers each request, in order (the last one repeats; none: shown).
        int barAsks = 0;
        float lastBarAskAt = -1;
        std::vector<Bar> barScript;
        const Ctrl* barCtrl = nullptr;   // for the time of each request
        Bar ShowBar()
        {
            ++barAsks;
            if (barCtrl) lastBarAskAt = barCtrl->foughtAfterUltimate;
            if (barScript.empty()) return Bar::Shown;
            return barScript[size_t(barAsks - 1) < barScript.size() ? size_t(barAsks - 1) : barScript.size() - 1];
        }
        void Log(const char* fmt, ...)
        {
            char b[512];
            va_list a;
            va_start(a, fmt);
            std::vsnprintf(b, sizeof(b), fmt, a);
            va_end(a);
            W.log.push_back(b);
        }
        uint64_t Now() { return W.nowMs; }
        int sees = 0;
        Sight See(void* c)
        {
            ++sees;
            Sight s;
            s.ok = C(c).hasPawn;
            s.drawn = C(c).drawn;
            s.x = C(c).x;
            s.y = C(c).y;
            s.z = C(c).z;
            return s;
        }
    };

    struct Sim
    {
        FakeGame g;
        Director<FakeGame> d{g};
        void Step(Ctrl& c, float dt = Dt)
        {
            d.Tick(&c, dt, [&](void* o, float t) {
                GameTick(*static_cast<Ctrl*>(o), t, [&](void* o2, float t2) {
                    return d.TimeUp(o2, t2, [](void* o3, float t3) { return GameTimeUp(*static_cast<Ctrl*>(o3), t3); });
                });
            });
            if (c.state == State::Departing) {   // the departure action's end callback (outside the Tick)
                c.departLeft -= dt;
                if (c.departLeft <= 0) {
                    c.prev = c.state; c.state = State::Remove;
                    GameSetBehavior(c, Behavior::DoNothing);
                    c.departed = true;
                    c.prev = c.state; c.state = State::Gone;
                }
            }
        }
        void Arrive(Ctrl& c)   // the appear sequence ends: the Blueprint moves to the battle loop and state 7
        {
            GameSetBehavior(c, Behavior::BattleLoop);
            c.prev = c.state;
            c.state = State::Fight;
        }
        // Runs until gone (or `limit` seconds), then a few more ticks in state 6. `each` runs before every step.
        void Run(Ctrl& c, float limit = 400.f, const std::function<void(Ctrl&)>& each = nullptr)
        {
            Arrive(c);
            for (float t = 0; t < limit && c.state != State::Gone; t += Dt) {
                if (each) each(c);
                Step(c);
                W.nowMs += uint64_t(Dt * 1000);
            }
            for (int i = 0; i < 3; ++i) Step(c);
        }
    };

    int failures = 0, checks = 0;
    void Check(bool ok, const char* name, const char* what, const char* detail = "")
    {
        ++checks;
        if (!ok) { ++failures; std::printf("FAIL %s: %s %s\n", name, what, detail); }
    }
    bool Near(float a, float b, float tol) { return std::fabs(a - b) <= tol; }
    std::string F(const char* fmt, double v) { char b[64]; std::snprintf(b, sizeof(b), fmt, v); return b; }

    void Reset() { W = World{}; }

    // ---- The cases. ----

    void Vanilla()
    {
        Reset();
        Sim s;
        s.d.settings.enabled = false;
        Ctrl c;
        s.Run(c);
        const char* n = "vanilla (Enabled=0)";
        Check(c.ultimates == 1, n, "one ultimate");
        Check(Near(c.firstUltimateAt, 60.f, 0.2f), n, "ultimate when the time runs out", F("at %.2f", c.firstUltimateAt).c_str());
        Check(c.removedByUltimate && !c.departed, n, "removed by its ultimate");
        Check(c.foughtAfterUltimate < 0.1f, n, "no fighting after the ultimate");
        Check(s.g.barAsks == 0, n, "the HUD summon bar is left to the game");
    }

    void CutSceneStay()
    {
        Reset();
        Sim s;
        Ctrl c;
        s.Run(c);
        const char* n = "cut-scene summon, Stay";
        Check(c.ultimates == 1, n, "exactly one ultimate", F("(%g)", c.ultimates).c_str());
        Check(c.firstUltimateAt >= 0 && c.firstUltimateAt < 0.1f, n, "ultimate on arrival", F("at %.2f", c.firstUltimateAt).c_str());
        Check(Near(c.foughtAfterUltimate, 60.f, 0.2f), n, "fights its full 60 s after the ultimate", F("%.2f", c.foughtAfterUltimate).c_str());
        Check(c.departed && !c.removedByUltimate, n, "leaves by the departure, not removed by an ultimate");
        Check(c.returns == 1, n, "sent away once");
        Check(c.behavior == Behavior::DoNothing, n, "ends doing nothing");
        Check(s.d.Get(&c) == nullptr, n, "record dropped when gone");
        Check(s.g.barAsks == 1, n, "the HUD summon bar shown again once, when it comes back", F("(%g asks)", s.g.barAsks).c_str());
    }

    void OnFieldStay()
    {
        Reset();
        Sim s;
        Ctrl c;
        c.cutscene = false;
        c.time = 30;
        c.type = 17;   // Magic Pot
        s.Run(c);
        const char* n = "on-field-ultimate summon, Stay";
        Check(c.ultimates == 1, n, "exactly one ultimate");
        Check(c.firstUltimateAt >= 0 && c.firstUltimateAt < 0.1f, n, "ultimate on arrival");
        Check(Near(c.foughtAfterUltimate, 30.f, 0.2f), n, "fights its full 30 s after the ultimate", F("%.2f", c.foughtAfterUltimate).c_str());
        Check(c.departed, n, "leaves by the departure");
        Check(c.returns == 2, n, "sent away twice (the game's after the ultimate, undone; the mod's at the end)");
        // Posh Chocobo: its own Blueprint removes it at the end of the ultimate, before the game sends it away.
        for (const bool fighting : {true, false}) {
            Reset();
            Sim p;
            Ctrl k;
            k.cutscene = false;
            k.time = 30;
            int kept = 0, refused = 0;
            p.Run(k, 400.f, [&](Ctrl& x) {
                if (x.state != State::OnField || x.waitOnField < 2.f) return;
                if (p.d.KeepFromRemoval(&x, fighting)) ++kept;
                else { ++refused; x.prev = x.state; x.state = State::Gone; }
            });
            if (fighting) {
                Check(kept == 1 && refused == 0 && k.ultimates == 1 && p.g.orders == 1, n, "removes itself: kept, one ultimate, takes orders again");
                Check(Near(k.foughtAfterUltimate, 30.f, 0.2f) && k.departed, n, "removes itself: fights its full time, then departs");
                Check(!p.d.KeepFromRemoval(&k, true), n, "gone: not kept");
            } else Check(kept == 0 && refused == 1 && k.foughtAfterUltimate < 0.1f, n, "the fight is over: removed");
        }
        {
            Reset();
            Sim p;
            Ctrl k;
            int kept = 0;
            p.Run(k, 400.f, [&](Ctrl& x) { kept += x.state != State::Gone && p.d.KeepFromRemoval(&x, true); });
            Check(p.g.noted == 1 && p.g.woken == 1 && p.g.seats > 100, n, "a cut-scene summon's body is noted on arrival, woken once, its rider watched");
            Check(kept == 0 && p.g.orders == 0, n, "a cut-scene summon is never kept from removal; the game lets it take orders");
        }
        Check(s.g.barAsks == 1, n, "the HUD summon bar shown again once");
        Check(s.g.orders == 1, n, "takes orders again after the ultimate");
        Check(s.g.noted == 1 && s.g.woken == 0 && s.g.seats == 0, n, "its body was never put away: nothing to wake");
    }

    void OneShot()
    {
        Reset();
        Sim s;
        s.d.settings.stay = false;
        Ctrl c;
        s.Run(c);
        const char* n = "AfterUltimate=Leave (OG one-shot)";
        Check(c.ultimates == 1, n, "one ultimate");
        Check(c.firstUltimateAt < 0.1f, n, "ultimate on arrival");
        Check(c.foughtAfterUltimate < 0.1f, n, "no fighting after it");
        Check(c.removedByUltimate, n, "removed by its ultimate, as the game does");
        Check(s.g.barAsks == 0, n, "no HUD summon bar asked for (it leaves)");
    }

    void HeldThenPlayed()
    {
        Reset();
        Sim s;
        Ctrl c;
        c.holdCalls = 90;   // about 3 s
        s.Run(c);
        const char* n = "ultimate held 3 s";
        Check(c.ultimates == 1, n, "one ultimate");
        Check(Near(c.firstUltimateAt, 3.f, 0.15f), n, "ultimate once the game allows it", F("at %.2f", c.firstUltimateAt).c_str());
        Check(Near(c.foughtAfterUltimate, 60.f, 0.2f), n, "then its full time", F("%.2f", c.foughtAfterUltimate).c_str());
        Check(c.departed, n, "leaves by the departure");
    }

    void HeldTooLong()
    {
        Reset();
        Sim s;
        Ctrl c;
        c.holdCalls = 30 * 64;   // longer than its stay
        int orderless = 0;
        s.Run(c, 400.f, [&](Ctrl& k) { if (k.ultimates == 0 && k.clock > 2.1f && k.clock < 58.f && !W.allowed) ++orderless; });
        const char* n = "ultimate held for long";
        Check(c.ultimates == 1, n, "one ultimate");
        Check(orderless == 0, n, "it takes orders until its last ultimate");
        Check(c.firstUltimateAt > 55.f, n, "kept for the end", F("at %.2f", c.firstUltimateAt).c_str());
        Check(Near(c.fought, 64.f, 2.f), n, "about its whole time in the fight", F("%.2f", c.fought).c_str());
        Check(c.removedByUltimate, n, "removed by its ultimate, as the game does");
        Check(s.g.barAsks == 0, n, "the HUD summon bar is left to the game");
        {
            Reset();
            Sim s2;
            Ctrl d;
            d.holdCalls = 30 * 25;   // 25 s, for a party that keeps using commands
            d.holdReason = 0;
            s2.Run(d);
            Check(d.ultimates == 1 && Near(d.firstUltimateAt, 25.f, 1.f), n, "a busy party: in the first gap", F("at %.2f", d.firstUltimateAt).c_str());
            Check(Near(d.foughtAfterUltimate, 60.f, 0.3f) && d.departed, n, "a busy party: then its full time");
        }
        {
            Reset();
            Sim s2;
            Ctrl d;
            d.holdCalls = 30 * 25;   // its own attacks between the party's commands, as seen in the game
            d.holdReason = 1;
            s2.Run(d);
            Check(d.ultimates == 1 && Near(d.firstUltimateAt, 25.f, 1.f), n, "busy with its own attack: in the first gap", F("at %.2f", d.firstUltimateAt).c_str());
        }
        {
            Reset();
            Sim s2;
            Ctrl d;
            d.holdCalls = 30 * 70;   // longer than its stay
            d.holdReason = 0;
            s2.Run(d);
            Check(d.ultimates == 1 && d.removedByUltimate, n, "a party busy all its stay: the ultimate at the end, the game's way");
        }
        {
            Reset();
            Sim s2;
            Ctrl d;
            d.holdCalls = 30 * 20;   // limit breaks one after another
            d.holdReason = 7;
            s2.Run(d);
            Check(d.ultimates == 1 && Near(d.firstUltimateAt, 20.f, 1.f), n, "special moves: when they are over", F("at %.2f", d.firstUltimateAt).c_str());
            Check(Near(d.foughtAfterUltimate, 60.f, 0.3f) && d.departed, n, "special moves: then its full time");
        }
        {
            Reset();
            Sim s2;
            Ctrl d;
            d.holdCalls = 30 * 40;
            d.holdReason = 7;
            float at10 = -1.f, at30 = -1.f;
            int refused = 0;
            s2.Run(d, 400.f, [&](Ctrl& k) {
                if (at10 < 0 && k.clock > 10.f) at10 = k.time;
                if (at30 < 0 && k.clock > 30.f) at30 = k.time;
                if (k.state == State::Fight && k.ultimates == 0 && k.clock > 2.1f && !W.allowed) ++refused;
            });
            Check(refused == 0, n, "it takes orders while the ultimate is held");
            Check(Near(at10, 50.f, 0.3f) && Near(at30, 30.f, 0.3f), n, "the bar runs while the ultimate is held", F("%.2f at 10 s", at10).c_str());
        }
        {
            Reset();
            Sim s2;
            Ctrl d;
            d.holdCalls = 1 << 30;   // for ever
            d.holdReason = 7;
            s2.Run(d);
            Check(d.ultimates == 0 && d.departed && Near(d.fought, 75.f, 1.5f), n, "held for ever: it leaves", F("after %.2f", d.fought).c_str());
        }
    }

    void SummonerDown()
    {
        Reset();
        Sim s;
        Ctrl c;
        s.Run(c, 400.f, [](Ctrl& k) { W.summonerDown = k.ultimates > 0 && k.foughtAfterUltimate > 10.f; });
        const char* n = "summoner down after the ultimate";
        Check(c.ultimates == 1, n, "no second ultimate");
        Check(Near(c.foughtAfterUltimate, 10.f, 0.2f), n, "leaves at once", F("after %.2f", c.foughtAfterUltimate).c_str());
        Check(c.departed, n, "by the departure");
    }

    void Paused()
    {
        Reset();
        Sim s;
        Ctrl c;
        // 20 s of the Summon Abilities menu (AcceptingCommands) while it fights: the game doesn't count that time.
        s.Run(c, 400.f, [](Ctrl& k) {
            const bool menu = k.foughtAfterUltimate > 5.f && k.foughtAfterUltimate < 25.f;
            if (k.state == State::Fight && k.ultimates > 0)
                k.behavior = menu ? Behavior::AcceptingCommands : Behavior::BattleLoop;
        });
        const char* n = "time paused by the game for 20 s";
        Check(c.ultimates == 1, n, "one ultimate");
        Check(Near(c.foughtAfterUltimate, 80.f, 0.3f), n, "the pause is not counted", F("%.2f", c.foughtAfterUltimate).c_str());
        Check(c.departed, n, "leaves by the departure");
    }

    void Frozen()
    {
        Reset();
        Sim s;
        Ctrl c;
        s.Run(c, 400.f, [](Ctrl& k) { k.frozen = k.ultimates > 0 && k.foughtAfterUltimate > 5.f && k.foughtAfterUltimate < 15.f; });
        const char* n = "time frozen for 10 s";
        Check(c.ultimates == 1, n, "one ultimate");
        Check(Near(c.foughtAfterUltimate, 70.f, 0.3f), n, "frozen time not counted", F("%.2f", c.foughtAfterUltimate).c_str());
    }

    void Follower()
    {
        Reset();
        Sim s;
        Ctrl a, b;
        b.id = 2;
        b.type = 7;
        s.Arrive(a);
        s.Arrive(b);
        for (float t = 0; t < 400.f && (a.state != State::Gone || b.state != State::Gone); t += Dt) {
            if (a.state != State::Gone) s.Step(a);
            if (b.state != State::Gone) s.Step(b);
            W.nowMs += uint64_t(Dt * 1000);
        }
        const char* n = "two controllers arriving together";
        Check(a.ultimates + b.ultimates == 1, n, "one ultimate between them", F("(%g)", a.ultimates + b.ultimates).c_str());
        Check(a.departed && b.departed, n, "both leave by the departure");
        Check(b.fought > 50.f, n, "the second one fights its time", F("%.2f", b.fought).c_str());
    }

    void FollowerOutlivesLeader()
    {
        Reset();
        Sim s;
        Ctrl a, b;
        b.id = 2;
        b.time = 100;   // more time than the first one has left after its ultimate
        s.Arrive(a);
        s.Arrive(b);
        for (float t = 0; t < 400.f && (a.state != State::Gone || b.state != State::Gone); t += Dt) {
            if (a.state != State::Gone) s.Step(a);
            if (b.state != State::Gone) s.Step(b);
            W.nowMs += uint64_t(Dt * 1000);
        }
        const char* n = "a second controller that outlives the first";
        Check(a.ultimates + b.ultimates == 1, n, "still one ultimate between them", F("(%g)", a.ultimates + b.ultimates).c_str());
        Check(b.departed && !b.removedByUltimate, n, "the second one leaves by the departure");
        Check(Near(b.fought, 100.f, 0.3f), n, "after its own time", F("%.2f", b.fought).c_str());
    }

    void FollowerOneShot()
    {
        Reset();
        Sim s;
        s.d.settings.stay = false;
        Ctrl a, b;
        b.id = 2;
        s.Arrive(a);
        s.Arrive(b);
        for (float t = 0; t < 400.f && (a.state != State::Gone || b.state != State::Gone); t += Dt) {
            if (a.state != State::Gone) s.Step(a);
            if (b.state != State::Gone) s.Step(b);
            W.nowMs += uint64_t(Dt * 1000);
        }
        const char* n = "two controllers, AfterUltimate=Leave";
        Check(a.ultimates + b.ultimates == 1, n, "one ultimate between them");
        Check(a.removedByUltimate, n, "the first one is removed by its ultimate");
        Check(b.departed && b.fought < CutSceneSeconds + 1.f, n, "the second one leaves when it ends", F("after %.2f", b.fought).c_str());
    }

    void ScriptedFinishingBlow()
    {
        Reset();
        Sim s;
        Ctrl c;
        bool done = false;
        s.Run(c, 400.f, [&](Ctrl& k) {
            if (!done && k.ultimates == 1 && k.foughtAfterUltimate > 20.f) { k.time = 0; done = true; }   // SummonFinishingBlow
        });
        const char* n = "a story fight's finishing blow while it fights";
        Check(c.ultimates == 2, n, "the game's ultimate is played", F("(%g)", c.ultimates).c_str());
        Check(c.removedByUltimate, n, "then the game removes it, as without the mod");
    }

    void AddressReuse()
    {
        Reset();
        Sim s;
        Ctrl c;
        s.Run(c);
        // A new summon at the same address (a new object): its own ultimate first again.
        Ctrl fresh;
        fresh.id = 99;
        c = fresh;
        s.Run(c);
        const char* n = "a new summon at a reused address";
        Check(c.ultimates == 1 && c.firstUltimateAt < 0.1f, n, "ultimate on arrival again");
        Check(c.departed, n, "leaves by the departure");
        // The same address without "gone" (destroyed mid-fight) and a new id: still a fresh summon.
        Ctrl d;
        s.Arrive(d);
        for (int i = 0; i < 30 * 20; ++i) { s.Step(d); W.nowMs += 33; }   // into its 60 s after the ultimate
        Ctrl e;
        e.id = 7;
        d = e;   // destroyed without reaching state 6, a new one built in its place
        s.Run(d);
        Check(d.ultimates == 1 && d.firstUltimateAt < 0.1f, n, "a stale record does not carry over");
    }

    void DisabledMidway()
    {
        Reset();
        Sim s;
        Ctrl c;
        s.Run(c, 400.f, [&](Ctrl& k) { if (k.foughtAfterUltimate > 20.f) s.d.settings.enabled = false; });
        const char* n = "switched off while one is out";
        Check(c.ultimates == 1, n, "the one already out keeps its rule: no second ultimate");
        Check(c.departed, n, "leaves by the departure");
    }

    int LogCount(const char* text);

    void RestoreOptions()
    {
        Reset();
        Sim s;
        Ctrl c;
        s.Run(c);
        const char* n = "RestoreShow";
        Check(s.g.shows == 1, n, "shown once, when it comes back (the default)");
        Reset();
        Sim t;
        t.d.settings.restoreShow = false;
        Ctrl d;
        t.Run(d);
        Check(t.g.shows == 0, n, "off: not shown by the mod");
    }

    // The ultimate's cut-scene can leave the summon in the air (Titan, Odin): it is set down where it arrived.
    void SetDownAfterUltimate()
    {
        const char* n = "set down after the ultimate";
        const auto place = [](Ctrl& c, float cutX, float cutZ) {
            c.x = 100; c.y = 200; c.z = 1000; c.cutX = cutX; c.cutZ = cutZ;
        };
        {
            Reset();
            Sim s;
            Ctrl c;
            place(c, 1600, 840);
            s.Run(c);
            Check(s.g.puts == 1 && c.x == 100 && c.y == 200 && c.z == 1000, n, "8.4 m up: back where it arrived, once");
            Check(c.shownAt == 1000, n, "set down before it is shown");
            Check(LogCount("its ultimate left it 8.4 m up; set down where it arrived, 18.1 m away (now 0.0 m up)") == 1, n,
                  "logged");
            Check(Near(c.foughtAfterUltimate, 60.f, 0.2f), n, "and fights its full time");
        }
        {
            Reset();
            Sim s;
            Ctrl c;
            place(c, 1000, 10);
            s.Run(c);
            Check(s.g.puts == 0 && c.x == 1100, n, "on the ground elsewhere (Kujata): left there");
        }
        {
            Reset();
            Sim s;
            Ctrl c;
            place(c, 0, -400);
            s.Run(c);
            Check(s.g.puts == 1 && c.z == 1000, n, "under the ground: set back too");
        }
        {
            Reset();
            Sim s;
            Ctrl c;
            place(c, 1600, 840);
            bool moved = false;
            s.Run(c, 400.f, [&](Ctrl& k) {
                if (!moved && k.foughtAfterUltimate > 0.3f) { moved = true; k.x = 1700; k.z = 1840; }
            });
            Check(s.g.puts == 2 && c.z == 1000 && LogCount("set down again") == 1, n,
                  "the cut-scene's end moves it back up: set down once more");
        }
        {
            Reset();
            Sim s;
            Ctrl c;
            place(c, 1600, 840);
            s.Run(c, 400.f, [&](Ctrl& k) { if (k.foughtAfterUltimate > 0.3f) { k.x = 500; k.z = 1840; } });
            Check(s.g.puts == 1, n, "a jump of its own soon after is left alone");
        }
        {
            Reset();
            Sim s;
            s.d.settings.restorePlace = false;
            Ctrl c;
            place(c, 1600, 840);
            s.Run(c);
            Check(s.g.puts == 0 && c.z == 1840, n, "RestorePlace=0: left where the cut-scene ended");
        }
        {
            Reset();
            Sim s;
            Ctrl c;
            c.hasPawn = false;
            place(c, 1600, 840);
            s.Run(c);
            Check(s.g.puts == 0 && c.departed, n, "no character found: left alone, still fights and leaves");
        }
        {
            Reset();
            Sim s;
            Ctrl c;
            c.cutscene = false;
            place(c, 0, 0);
            s.Run(c);
            Check(s.g.puts == 0, n, "an ultimate on the field: it is where it was");
        }
    }

    // Trace looks: where the summon is and whether it is drawn, a few times while it fights, and a summary.
    void TraceLooks()
    {
        const char* n = "Trace looks";
        {
            Reset();
            Sim s;
            s.d.settings.trace = true;
            Ctrl c;
            // Drawn until the ultimate, then not drawn, 5 m away and 1 m up.
            s.Run(c, 400.f, [](Ctrl& k) {
                if (k.ultimates) { k.drawn = false; k.x = 300; k.y = 400; k.z = 100; }
            });
            Check(LogCount("look after ") == 6, n, "six looks in its 60 s after the ultimate (0, 2, 10, 25, 40, 55 s)",
                  F("(%g)", LogCount("look after ")).c_str());
            Check(LogCount("look after 0 s: not drawn, 5.1 m from where it arrived (1.0 m up)") == 1, n,
                  "the first: not drawn, how far from its arrival");
            Check(LogCount("look after 55 s") == 1, n, "the last at 55 s");
            Check(LogCount("gone (leaving); drawn in 0 of 6 looks") == 1, n, "summary when gone");
        }
        {
            Reset();
            Sim s;
            s.d.settings.trace = true;
            s.d.settings.trace = false;
            Ctrl c;
            s.Run(c);
            Check(s.g.sees == 0 && LogCount("look after ") == 0, n, "Trace=0: no looks");
        }
        {
            Reset();
            Sim s;
            s.d.settings.trace = true;
            s.d.settings.enabled = false;
            Ctrl c;
            s.Run(c);
            Check(LogCount("the game's way (Enabled=0)") == 1, n, "Enabled=0: logged as the game's way");
            Check(LogCount("look after ") == 6 && LogCount("gone (vanilla); drawn in 6 of 6 looks") == 1, n,
                  "Enabled=0: looked at as it fights, for comparison");
            Check(c.ultimates == 1 && Near(c.firstUltimateAt, 60.f, 0.2f), n, "Enabled=0: the game's way unchanged");
        }
        {
            Reset();
            Sim s;
            s.d.settings.trace = true;
            Ctrl c;
            s.Run(c, 400.f, [](Ctrl& k) { k.hasPawn = k.ultimates == 0; });
            Check(LogCount("look after 0 s: no pawn") == 1 && LogCount("drawn in") == 0, n, "no pawn: logged, no summary");
        }
    }

    // ---- The summon gauge. ----

    void GaugeRules()
    {
        const char* n = "gauge rule";
        Check(GaugePoints(Gauge::Normal, 3, 100, 1000) == 100, n, "Normal leaves the game's count");
        Check(GaugePoints(Gauge::Faster, 3, 100, 1000) == 300, n, "Faster multiplies it");
        Check(GaugePoints(Gauge::Faster, 3, 400, 1000) == 1000, n, "Faster stops at the maximum");
        Check(GaugePoints(Gauge::Faster, 3, 0, 1000) == 0, n, "Faster: nothing counted, nothing added");
        Check(GaugePoints(Gauge::Faster, 1, 100, 1000) == 100, n, "Faster x1 is the game's pace");
        Check(GaugePoints(Gauge::AtOnce, 3, 0, 1000) == 1000, n, "AtOnce fills it");
        Check(GaugePoints(Gauge::AtOnce, 3, 1200, 1000) == 1200 && GaugePoints(Gauge::Faster, 3, 1000, 1000) == 1000, n,
              "a full gauge is left as the game counted it");
        Check(GaugePoints(Gauge::AtOnce, 3, 5, 0) == 5 && GaugePoints(Gauge::AtOnce, 3, -1, 1000) == -1, n,
              "no maximum, or a negative count: left alone");
        Check(GaugePoints(Gauge::Faster, 100, 30000000, 2100000000) == 2100000000, n, "no overflow (3e9 points)");
    }

    // The game's gauge, as read from the executable: every frame it counts afresh (count += rate * dt; points =
    // whole count + the party's points), the mod's hook runs after that, and the caller makes the gauge ready once
    // points reach the maximum.
    struct GaugeGame
    {
        int32_t points = 0, max = 1000, party = 0;
        float rate = 1.f, count = 0, readyAt = -1, t = 0;
        void Frame(GaugeWatch<FakeGame>& w, const Settings& s, float dt)
        {
            count += rate * dt;
            points = int32_t(count) + party;
            points = w.Count(s, points, max, rate, dt);
            t += dt;
            if (readyAt < 0 && points >= max) readyAt = t;
            W.nowMs += uint64_t(dt * 1000);
        }
    };

    // Seconds until a summon is ready: `rate` points a second from time, plus `partyEvery10s` from actions every 10 s.
    float SecondsToReady(Gauge mode, float multiplier, float rate, int32_t partyEvery10s, bool trace = false)
    {
        FakeGame g;
        GaugeWatch<FakeGame> w{g};
        Settings s;
        s.gauge = mode;
        s.faster = multiplier;
        s.trace = trace;
        GaugeGame gg;
        gg.rate = rate;
        while (gg.readyAt < 0 && gg.t < 2000) {
            if (int((gg.t + Dt) / 10) != int(gg.t / 10)) gg.party += partyEvery10s;
            gg.Frame(w, s, Dt);
        }
        return gg.readyAt;
    }

    int LogCount(const char* text)
    {
        int k = 0;
        for (const auto& l : W.log) k += l.find(text) != std::string::npos;
        return k;
    }

    // The HUD summon bar: the game hides it when the arrival ultimate starts; the mod asks it to show it again when it
    // puts the summon back, and asks again for a few seconds if the game's own checks say "not now".
    void SummonBar()
    {
        const char* n = "HUD summon bar";
        {
            Reset();
            Sim s;
            Ctrl c;
            s.g.barCtrl = &c;
            s.g.barScript = {Bar::Refused, Bar::Refused, Bar::Refused, Bar::Shown};
            s.Run(c);
            Check(s.g.barAsks == 4, n, "not shown at first: asked again until shown", F("(%g asks)", s.g.barAsks).c_str());
            Check(Near(s.g.lastBarAskAt, 1.5f, 0.1f), n, "twice a second", F("(last at %.2f s)", s.g.lastBarAskAt).c_str());
            Check(LogCount("summon bar: shown after 1.") == 1, n, "logged when shown");
            Check(Near(c.foughtAfterUltimate, 60.f, 0.2f) && c.departed, n, "the summon's time is not changed by it");
        }
        {
            Reset();
            Sim s;
            Ctrl c;
            s.g.barCtrl = &c;
            s.g.barScript = {Bar::Refused};
            s.Run(c);
            Check(s.g.barAsks == 11, n, "never shown: asked for 5 s, then given up", F("(%g asks)", s.g.barAsks).c_str());
            Check(LogCount("still not shown; given up") == 1, n, "logged when given up");
            Check(Near(c.foughtAfterUltimate, 60.f, 0.2f) && c.departed, n, "the summon still fights its time and leaves");
        }
        {
            Reset();
            Sim s;
            Ctrl c;
            s.g.barScript = {Bar::OtherMode};
            s.Run(c);
            Check(s.g.barAsks == 1 && LogCount("another battle mode") == 1, n, "another battle mode: asked once, logged");
        }
        {
            Reset();
            Sim s;
            Ctrl c;
            s.g.barScript = {Bar::Unavailable};
            s.Run(c);
            Check(s.g.barAsks == 1 && LogCount("not available") == 1, n, "not available: asked once, logged");
        }
        {
            Reset();
            Sim s;
            s.d.settings.restoreBar = false;
            Ctrl c;
            s.Run(c);
            Check(s.g.barAsks == 0, n, "RestoreBar=0: not asked");
        }
        {
            Reset();
            Sim s;
            Ctrl a, b;
            b.id = 2;
            s.Arrive(a);
            s.Arrive(b);
            for (float t = 0; t < 400.f && (a.state != State::Gone || b.state != State::Gone); t += Dt) {
                if (a.state != State::Gone) s.Step(a);
                if (b.state != State::Gone) s.Step(b);
                W.nowMs += uint64_t(Dt * 1000);
            }
            Check(s.g.barAsks == 1, n, "two controllers: one request", F("(%g asks)", s.g.barAsks).c_str());
        }
    }

    void GaugeFill()
    {
        const char* n = "gauge fill";
        Reset();
        const float normal = SecondsToReady(Gauge::Normal, 3, 10, 0);
        const float faster = SecondsToReady(Gauge::Faster, 3, 10, 0);
        const float atOnce = SecondsToReady(Gauge::AtOnce, 3, 10, 0);
        Check(Near(normal, 100.f, 0.1f), n, "Normal: 1000 points at 10 a second take 100 s", F("%.2f", normal).c_str());
        Check(Near(faster, 33.4f, 0.1f), n, "Faster x3: a third of the time", F("%.2f", faster).c_str());
        Check(atOnce > 0 && atOnce <= Dt * 1.01f, n, "AtOnce: ready on the first frame", F("%.3f", atOnce).c_str());
        const float actionsNormal = SecondsToReady(Gauge::Normal, 3, 0, 100);
        const float actionsFaster = SecondsToReady(Gauge::Faster, 3, 0, 100);
        Check(Near(actionsNormal, 100.f, 0.1f) && Near(actionsFaster, 40.f, 0.1f), n,
              "points from actions count faster too", F("%.2f", actionsFaster).c_str());
        const float half = SecondsToReady(Gauge::Faster, 2.5f, 10, 0);
        Check(Near(half, 40.f, 0.1f), n, "FasterMultiplier=2.5", F("%.2f", half).c_str());

        // The log: one line when a gauge starts and one when it is full, per gauge; progress lines only with Trace.
        Reset();
        SecondsToReady(Gauge::Faster, 3, 10, 0);
        // Progress lines read "gauge: P of M after T s (the game's own count C)"; the full line has no "(the".
        Check(LogCount("gauge: filling (Faster x3)") == 1 && LogCount("gauge: full after 33.") == 1 &&
                  LogCount("(the game's own count") == 0, n, "Faster: start and full logged, no progress lines");
        Reset();
        SecondsToReady(Gauge::Normal, 3, 10, 0, true);
        Check(LogCount("gauge: filling (Normal)") == 1 && LogCount("gauge: full after 100.") == 1, n, "Normal: start and full logged");
        const int notes = LogCount("(the game's own count");
        Check(notes >= 9 && notes <= 10, n, "Trace: a progress line every 10 s", F("(%g lines)", notes).c_str());

        // Two fights in a row: the second gauge starts from 0 and is timed on its own.
        Reset();
        {
            FakeGame g;
            GaugeWatch<FakeGame> w{g};
            Settings s;
            s.gauge = Gauge::Faster;
            for (int fight = 0; fight < 2; ++fight) {
                GaugeGame gg;
                gg.rate = 10;
                while (gg.readyAt < 0 && gg.t < 200) gg.Frame(w, s, Dt);
                W.nowMs += 5000;   // the fight ends; the next one starts five seconds later
            }
            Check(LogCount("gauge: filling") == 2 && LogCount("gauge: full after 33.") == 2, n,
                  "a new fight is a new gauge, timed from its own start");
        }

        // A pause: the count stops (no frames) and the time is not counted.
        Reset();
        {
            FakeGame g;
            GaugeWatch<FakeGame> w{g};
            Settings s;
            GaugeGame gg;
            gg.rate = 10;
            while (gg.t < 50) gg.Frame(w, s, Dt);
            W.nowMs += 15000;   // paused for 15 s
            while (gg.readyAt < 0 && gg.t < 200) gg.Frame(w, s, Dt);
            Check(LogCount("gauge: filling") == 1 && LogCount("gauge: full after 100.") == 1, n,
                  "a pause shorter than 20 s is the same gauge, and not counted");
        }

        // The setting changes while a gauge fills (the file is re-read within two seconds).
        Reset();
        {
            FakeGame g;
            GaugeWatch<FakeGame> w{g};
            Settings s;
            GaugeGame gg;
            gg.rate = 10;
            while (gg.t < 20) gg.Frame(w, s, Dt);
            s.gauge = Gauge::AtOnce;
            gg.Frame(w, s, Dt);
            Check(gg.readyAt > 20 && gg.readyAt < 20.1f, n, "AtOnce chosen mid-gauge fills it at once", F("%.2f", gg.readyAt).c_str());
        }
    }

    // ---- The options. ----

    // Runs a summon and dismisses it `at` seconds into its arrival (its whole life, cut-scene included).
    void DismissAt(Sim& s, Ctrl& c, float at, bool quick = false)
    {
        bool asked = false;
        s.Run(c, 400.f, [&](Ctrl& k) {
            if (!asked && k.clock >= at) { asked = true; s.d.Dismiss(quick ? "swapped" : "dismissed", quick); }
        });
    }

    void Dismissal()
    {
        const char* n = "Dismiss Summon";
        {
            Reset();
            Sim s;
            Ctrl c;
            DismissAt(s, c, CutSceneSeconds + 20.f);
            Check(c.ultimates == 1 && c.departed && !c.removedByUltimate, n, "after its ultimate: leaves, with no second one");
            Check(Near(c.foughtAfterUltimate, 20.f, 0.5f), n, "at once", F("(fought %.2f s)", c.foughtAfterUltimate).c_str());
            Check(LogCount("dismissed") >= 1, n, "logged");
        }
        {
            Reset();
            Sim s;
            Ctrl c;
            DismissAt(s, c, CutSceneSeconds + 20.f, true);
            Check(c.ultimates == 1 && !c.departed && c.state == State::Gone, n, "swapped: removed at once, without a departure or a second ultimate");
            Check(s.g.removed == 1, n, "swapped: with the game's own removal, which tells the rest of the game");
            Check(Near(c.foughtAfterUltimate, 20.f, 0.5f), n, "swapped: at once", F("(fought %.2f s)", c.foughtAfterUltimate).c_str());
        }
        {
            Reset();
            Sim s;
            s.g.canRemove = false;
            Ctrl c;
            DismissAt(s, c, CutSceneSeconds + 20.f, true);
            Check(c.departed && c.ultimates == 1, n, "swapped, the game's removal not found: leaves by the departure");
        }
        {
            Reset();
            Sim s;
            Ctrl c;
            DismissAt(s, c, 5.f);
            Check(c.ultimates == 1 && c.departed, n, "during its ultimate: that plays out");
            Check(c.foughtAfterUltimate < 0.2f, n, "then it leaves", F("(fought %.2f s)", c.foughtAfterUltimate).c_str());
        }
        {
            Reset();
            Sim s;
            s.d.settings.enabled = false;
            Ctrl c;
            DismissAt(s, c, 30.f);
            Check(c.ultimates == 0 && c.departed, n, "Enabled=0: leaves, with no ultimate");
            Check(Near(c.fought, 30.f, 0.2f), n, "Enabled=0: at once", F("(fought %.2f s)", c.fought).c_str());
        }
        {
            Reset();
            Sim s;
            s.d.settings.enabled = false;
            s.d.settings.trace = false;
            Ctrl c;
            DismissAt(s, c, 30.f);
            Check(c.ultimates == 0 && c.departed && Near(c.fought, 30.f, 0.2f), n, "also with the trace off");
        }
        {   // the next summon is not dismissed too
            Reset();
            Sim s;
            Ctrl a, b;
            b.id = 2;
            DismissAt(s, a, CutSceneSeconds + 20.f);
            W.nowMs += 500;
            s.Run(b);
            Check(a.departed && b.ultimates == 1 && Near(b.foughtAfterUltimate, 60.f, 0.2f), n, "only the summon that is out",
                  F("(the next one fought %.2f s)", b.foughtAfterUltimate).c_str());
        }
        {   // dismissed during an ultimate that ends the summon (Enabled=0): the next one stays
            Reset();
            Sim s;
            s.d.settings.enabled = false;
            Ctrl a, b;
            b.id = 2;
            DismissAt(s, a, 63.f);
            s.Run(b);
            Check(a.removedByUltimate && b.ultimates == 1 && Near(b.fought, 60.f, 0.2f), n,
                  "a dismissal its ultimate overtook is forgotten", F("(the next one fought %.2f s)", b.fought).c_str());
        }
        {   // two controllers (a rider and its mount): both leave
            Reset();
            Sim s;
            Ctrl a, b;
            b.id = 2;
            s.Arrive(a);
            s.Arrive(b);
            bool asked = false;
            for (float t = 0; t < 400.f && (a.state != State::Gone || b.state != State::Gone); t += Dt) {
                if (!asked && a.foughtAfterUltimate > 10.f) { asked = true; s.d.Dismiss(); }
                if (a.state != State::Gone) s.Step(a);
                if (b.state != State::Gone) s.Step(b);
                W.nowMs += uint64_t(Dt * 1000);
            }
            Check(asked && a.departed && b.departed && a.ultimates == 1 && b.ultimates == 0, n, "two controllers: both leave");
            Check(Near(a.foughtAfterUltimate, 10.f, 0.3f), n, "at once", F("(%.2f s)", a.foughtAfterUltimate).c_str());
        }
        Check(std::wcscmp(DismissWords(nullptr).name, L"Dismiss Summon") == 0 &&
                  std::wcscmp(DismissWords(L"Yes").name, L"Dismiss Summon") == 0 &&
                  std::wcscmp(DismissWords(L"\u662F").name, L"Dismiss Summon") == 0, n, "English unless the game is in Japanese");
        Check(DismissWords(L"\u306F\u3044").name == DismissNameJa && DismissWords(L"\u306F\u3044").help == DismissHelpJa, n,
              "Japanese words in Japanese");
    }

    void AttackPace()
    {
        const char* n = "attack pace";
        int normal = 0, fast = 0, fastest = 0;
        for (Pace p : {Pace::Normal, Pace::Fast, Pace::Fastest}) {
            Reset();
            Sim s;
            s.d.settings.pace = p;
            Ctrl c;
            s.Run(c);
            (p == Pace::Normal ? normal : p == Pace::Fast ? fast : fastest) = c.attacks;
            Check(c.waitSets == (p == Pace::Normal ? 0 : 1), n, "set once, and not at all when Normal", PaceName(p));
            Check(c.ultimates == 1 && Near(c.foughtAfterUltimate, 60.f, 0.2f), n, "its time is not changed", PaceName(p));
        }
        // 60 s of fighting at one attack every 5, 2.5 and 0.5 s; the last one can fall just past the end
        Check(normal >= 11 && normal <= 12 && fast >= 22 && fast <= 24 && fastest >= 100 && fastest <= 120, n, "more attacks",
              (F("(%g", normal) + F(", %g", fast) + F(", %g)", fastest)).c_str());
        Reset();   // changed while a summon is out, and back
        Sim s;
        Ctrl c;
        s.Run(c, 400.f, [&](Ctrl& k) {
            s.d.settings.pace = k.foughtAfterUltimate > 10.f && k.foughtAfterUltimate < 20.f ? Pace::Fastest : Pace::Normal;
        });
        Check(c.wait == 5.f && c.waitSets == 2, n, "reaches a summon that is out, and goes back", F("(%g sets)", c.waitSets).c_str());
        Reset();   // a summon whose wait cannot be read (the group is off, or the row is gone)
        Sim s2;
        s2.d.settings.pace = Pace::Fast;
        Ctrl none;
        none.rowWait = 0;
        s2.Run(none);
        Check(none.waitSets == 0 && none.departed, n, "left alone when the game's wait is not known");
    }

    void CutScenes()
    {
        const char* n = "cut-scene now";
        Reset();
        Sim s;
        Ctrl c;
        float scene = 0, wrong = 0;
        s.Run(c, 400.f, [&](Ctrl& k) {
            const bool now = s.d.SceneNow();
            if (now) scene += Dt;
            if (now && k.state == State::Fight) wrong += Dt;
        });
        Check(Near(scene, CutSceneSeconds, 0.2f) && wrong == 0, n, "exactly while its ultimate plays", F("(%.2f s)", scene).c_str());
        Check(!s.d.SceneNow(), n, "not after it is gone");
        Reset();   // a battle that ends in the cut-scene: the controller is never ticked again
        Sim s2;
        Ctrl c2;
        s2.Run(c2, 3.f);
        const bool during = s2.d.SceneNow();
        W.nowMs += 5000;
        Check(during && !s2.d.SceneNow(), n, "forgotten when the summon is no longer ticked");
    }

    void MpCosts()
    {
        const char* n = "MP cost";
        Check(SummonMpCount == 15, n, "15 summons");
        int lo = 1000, hi = 0, lo97 = 1000, hi97 = 0;
        bool rows = true, order = true;
        for (int i = 0; i < SummonMpCount; ++i) {
            const SummonMp& m = SummonMps[i];
            lo = m.cost < lo ? m.cost : lo;
            hi = m.cost > hi ? m.cost : hi;
            lo97 = m.original < lo97 ? m.original : lo97;
            hi97 = m.original > hi97 ? m.original : hi97;
            order = order && (i == 0 || m.original >= SummonMps[i - 1].original) && m.original > m.cost;
            rows = rows && std::wcsncmp(m.spec, L"SU", 2) == 0;
            rows = rows && std::wcslen(m.row) == 19 && std::wcsncmp(m.row, L"M_SMN_", 6) == 0 && std::wcscmp(m.row + 9, L"_atk001_01") == 0;
            for (int k = 0; k < i; ++k)
                rows = rows && std::wcscmp(m.row, SummonMps[k].row) != 0 && std::wcscmp(m.spec, SummonMps[k].spec) != 0;
        }
        Check(lo == 10 && hi == 40 && rows, n, "10 to 40, each summon's own row");
        Check(lo97 == 14 && hi97 == 180 && order, n, "14 to 180 with the 1997 costs, in the same order");
        Check(SummonMps[3].Cost(MpCost::On) == 16 && SummonMps[3].Cost(MpCost::Original) == 32, n, "Shiva: 16, or 32 as in 1997");
        MpField change;   // the setting changes in the game, back and forth, then off
        Check(change.Value(0, 16, true) == 16 && change.Value(16, 32, true) == 32 && change.Value(32, 32, true) == 32 && change.Value(32, 16, true) == 16 &&
              change.Value(16, 32, true) == 32 && change.Value(32, 32, false) == 0 && change.Value(0, 16, true) == 16, n, "from one cost to the other and off");
        Check(change.Value(12, 32, true) == 12 && change.Value(12, 16, false) == 12, n, "another mod's cost after a change stays");
        MpField f;
        Check(f.Value(0, 16, true) == 16 && f.Value(16, 16, true) == 16 && f.Value(16, 16, false) == 0 && f.Value(0, 16, true) == 16, n,
              "put in, kept, taken out, put in again");
        Check(f.Value(0, 16, true) == 16, n, "the table loaded anew: put in again");
        MpField other;
        Check(other.Value(12, 16, true) == 12 && other.Value(12, 16, false) == 12, n, "another mod's cost stays");
        MpField late;
        late.Value(0, 16, true);
        Check(late.Value(12, 16, true) == 12 && late.Value(12, 16, false) == 12, n, "also one that comes later");
        MpField off;
        Check(off.Value(0, 16, false) == 0, n, "off: nothing is changed");
        Check(KeepPaid(true, 16, SummonMode::Out), n, "the summon came: its MP stays paid");
        Check(!KeepPaid(true, 16, SummonMode::Called) && !KeepPaid(true, 16, SummonMode::Ready), n, "the call was interrupted: the MP comes back");
        Check(!KeepPaid(false, 16, SummonMode::Out) && !KeepPaid(true, 0, SummonMode::Out), n, "another command, or a free one: the game's way");
    }

    void DamageLimits()
    {
        const char* n = "damage";
        Check(DamageCut(12000, 9999) && !DamageCut(9999, 9999) && !DamageCut(500, 500) && !DamageCut(120000, 99999), n,
              "only a hit the game cut to 9,999");
        Check(DamageUncut(12000) == 12000 && DamageUncut(250000) == 99999, n, "let through, up to 99,999");
    }

    void SummonRows()
    {
        const char* n = "a summon's rows";
        const auto of = [](const wchar_t* row) {
            int found = -1, count = 0;
            for (int i = 0; i < SummonMpCount; ++i)
                if (SameSummon(row, SummonMps[i].spec, SummonMps[i].name)) { found = i; ++count; }
            return count == 1 ? std::string(SummonMps[found].name) : std::string(count ? "several" : "none");
        };
        for (const auto& s : SummonMps) Check(of(s.spec) == s.name, n, s.name);
        Check(of(L"SU2015_01_Sleipnir_Extra") == "Odin" && of(L"SU2010_00_Odin_Standard") == "Odin", n, "another row of the same summon");
        Check(of(L"SU9999_00_Chocobo_Standard") == "none" && of(L"") == "none" && of(L"SU") == "none" && of(L"SU2015") == "none", n, "not one of ours");
    }

    // The game's summon manager, as far as FightWatch sees it.
    struct FakeFight
    {
        uint32_t mode = SummonMode::Gauge, last = 3;
        int32_t calls = 0;
        bool inFight = true, waits = true, startWorks = true;
        int starts = 0, agains = 0, busy = 0, fightReads = 0, finishes = 0;
        bool finishWorks = true;
        float ready = 0;             // how long a summon can still be called
        void Set(uint32_t m) { last = mode; mode = m; }
        float ReadyTime() { return ready; }
        void SetReadyTime(float t) { ready = t; }
        uint32_t SummonMode() { return mode; }
        bool used = false;           // the simulator's mark
        void ClearUsed() { used = false; }
        bool InFight() { ++fightReads; return inFight; }
        uint32_t LastSummonMode() { return last; }
        int32_t Calls() { return calls; }
        bool GaugeWaits() { return waits; }
        void StartGauge() { ++starts; if (startWorks && !used) waits = false; }
        // As in the game: Leaving lasts until someone says that the summon is gone.
        void FinishLeaving() { ++finishes; if (finishWorks && mode == SummonMode::Leaving) Set(SummonMode::Done); }
        Again StartAgain()
        {
            ++agains;
            calls = 0;
            if (busy > 0) { --busy; return Again::Busy; }
            waits = true;
            Set(SummonMode::Gauge);
            return Again::Started;
        }
        void Log(const char* fmt, ...)
        {
            char b[512];
            va_list a;
            va_start(a, fmt);
            std::vsnprintf(b, sizeof(b), fmt, a);
            va_end(a);
            W.log.push_back(b);
        }
    };

    void Fights()
    {
        const char* n = "fight options";
        struct Run
        {
            FakeFight g;
            FightWatch<FakeFight> w{g};
            Settings s;
            void For(float seconds) { for (float t = 0; t < seconds; t += Dt) w.Tick(s, Dt); }
        };
        {
            Reset();
            Run r;
            r.For(60);
            r.g.Set(SummonMode::Leaving);
            r.For(60);
            r.g.Set(SummonMode::Done);
            r.For(60);
            Check(r.g.starts == 0 && r.g.agains == 0 && r.g.finishes == 0 && r.g.fightReads == 0, n, "off by default: nothing is asked of the game");
        }
        {
            Reset();
            Run r;
            r.s.noStagger = true;
            r.For(0.1f);
            Check(r.g.starts == 1 && !r.g.waits, n, "NoStagger: the gauge starts at once");
            r.For(60);
            Check(r.g.starts == 1 && LogCount("without a stagger") == 1, n, "once");
        }
        {
            Reset();
            Run r;
            r.s.noStagger = true;
            r.g.startWorks = false;
            r.For(30);
            Check(r.g.starts >= 56 && r.g.starts <= 61, n, "the game says not yet: asked twice a second", F("(%g)", r.g.starts).c_str());
            Check(LogCount("say not yet") == 1, n, "and logged once");
            r.g.startWorks = true;
            r.For(1);
            Check(!r.g.waits, n, "then started");
        }
        {
            Reset();
            Run r;
            r.s.noStagger = true;
            r.g.inFight = false;
            r.For(10);
            Check(r.g.starts == 0, n, "not outside a fight");
        }
        {
            Reset();
            Run r;
            r.s.several = true;
            for (uint32_t m : {5u, 6u, 7u}) { r.g.Set(m); r.For(5); }
            Check(r.g.agains == 0, n, "SeveralSummons: nothing while a summon is out");
            r.g.calls = 1;
            r.g.Set(SummonMode::Leaving);
            r.g.busy = 3;
            r.For(1.2f);
            Check(r.g.finishes == 1 && r.g.mode == SummonMode::Done, n, "the game waits to hear that it is gone: told once");
            Check(r.g.agains == 0, n, "a moment after it is gone");
            r.For(5);
            Check(r.g.agains == 4 && r.g.mode == SummonMode::Gauge && r.g.calls == 0, n, "the gauge starts again when the HUD is ready",
                  F("(%g asks)", r.g.agains).c_str());
            r.For(30);
            Check(r.g.agains == 4 && r.g.starts == 0, n, "once; the stagger is still needed");
            // the second one is not called in time
            r.g.Set(SummonMode::Ready);
            r.For(60);
            r.g.calls = 1;
            r.g.Set(SummonMode::None);
            r.For(5);
            Check(r.g.agains == 5 && r.g.mode == SummonMode::Gauge, n, "also after one that was not called in time");
            r.g.Set(SummonMode::Ready);
            r.For(60);
            r.g.calls = 1;
            r.g.Set(SummonMode::None);
            r.g.Set(SummonMode::None);   // the game sets the mode twice
            r.For(5);
            Check(r.g.agains == 6 && r.g.mode == SummonMode::Gauge, n, "also when the game sets that mode twice");
        }
        {
            Reset();
            Run r;
            r.s.several = true;
            r.g.last = 0;
            r.g.mode = SummonMode::None;   // a party without summons, or a fight that allows none
            r.For(30);
            Check(r.g.agains == 0, n, "a fight without summons stays one");
            r.g.Set(SummonMode::Done);
            r.g.inFight = false;           // the fight is won
            r.For(30);
            Check(r.g.agains == 0, n, "not after the last enemy");
            r.g.Set(12);                   // the game's other summon mode
            r.g.inFight = true;
            r.For(30);
            Check(r.g.agains == 0, n, "the game's other summon mode is left alone");
        }
        // The simulator's next round: the course's one summon is used, so its gauge never starts. Seen in the game.
        for (const bool several : {false, true}) {
            Reset();
            Run r;
            r.s.several = several;
            r.s.noStagger = true;
            r.g.used = true;
            r.g.Set(SummonMode::Done);
            r.g.inFight = false;
            r.For(3);
            r.g.Set(3);
            r.For(0.1f);
            r.g.Set(SummonMode::Gauge);
            r.g.inFight = true;
            r.For(3);
            Check(r.g.waits == !several && r.g.used == !several, n, several ? "a new round's gauge starts" : "one summon a course without SeveralSummons");
            Check(r.g.agains == 0, n, "by the game's own start");
        }
        {
            Reset();
            Run r;
            r.s.several = r.s.noStagger = true;
            r.g.Set(SummonMode::Done);
            r.For(4);
            Check(r.g.agains == 1 && r.g.starts == 1 && !r.g.waits, n, "both: the gauge fills again by itself");
        }
    }

    // Summoning freely: the gauge is ready at once, stays ready, and is ready again as soon as a summon is gone.
    void Freely()
    {
        const char* n = "summon freely";
        struct Run
        {
            FakeFight g;
            FightWatch<FakeFight> w{g};
            Settings s;
            // The game's own part: a started gauge is full at the next look (At once), a ready one runs out.
            void For(float seconds)
            {
                for (float t = 0; t < seconds; t += Dt) {
                    if (g.mode == SummonMode::Gauge && !g.waits) { g.Set(SummonMode::Ready); g.ready = 30; }
                    else if (g.mode == SummonMode::Ready && (g.ready -= Dt) <= 0) { g.Set(SummonMode::None); ++g.calls; }
                    w.Tick(s, Dt);
                }
            }
        };
        Settings raw;
        raw.freely = true;
        const Settings s = Effective(raw);
        Check(s.gauge == Gauge::AtOnce && s.noStagger && s.several && s.freely && s.mpCost != MpCost::Off, n, "stands for the three gauge settings");
        raw.freely = false;
        raw.gauge = Gauge::Faster;
        Check(Effective(raw).gauge == Gauge::Faster && !Effective(raw).noStagger && !Effective(raw).several, n, "off: they decide");
        {
            Reset();
            Run r;
            r.s = s;
            r.For(0.2f);
            Check(r.g.mode == SummonMode::Ready, n, "a summon can be called as the fight starts");
            r.For(300);
            Check(r.g.mode == SummonMode::Ready && r.g.ready > 29.f && r.g.calls == 0 && r.g.agains == 0, n,
                  "and five minutes later: nothing runs down", F("(%g s left)", r.g.ready).c_str());
            r.g.Set(SummonMode::Called);
            r.For(3);
            r.g.calls = 1;
            r.g.Set(SummonMode::Out);
            r.For(60);
            Check(r.g.agains == 0 && r.g.finishes == 0, n, "nothing while a summon is out");
            r.g.Set(SummonMode::Leaving);
            r.g.busy = 2;
            r.For(0.9f);
            Check(r.g.agains == 3 && r.g.mode == SummonMode::Ready && r.g.calls == 0, n, "ready again within a moment of its end",
                  F("(%g asks)", r.g.agains).c_str());
        }
        {
            Reset();
            Run r;
            r.s = s;
            r.s.freely = false;   // the three settings by themselves: the time to call a summon runs out, then again
            r.For(0.2f);
            r.For(31);
            Check(r.g.calls == 1 && r.g.mode == SummonMode::None, n, "without it the time to summon runs out");
            r.For(3);
            Check(r.g.agains == 1 && r.g.mode == SummonMode::Ready, n, "and the gauge starts again");
        }
        {
            Reset();
            Run r;
            r.s = s;
            r.g.last = 0;
            r.g.mode = SummonMode::None;   // a party without summons, or a fight that allows none
            r.For(30);
            Check(r.g.agains == 0 && r.g.starts == 0, n, "a fight without summons stays one");
        }
    }

    // Another summon in place of the one that is out.
    struct FakeSwap
    {
        uint32_t mode = SummonMode::Out;
        bool battle = true, can = true, pay = true;
        int calls = 0;
        uint8_t member = 0xFF;
        uint64_t command = 0;
        uint32_t SummonMode() { return mode; }
        bool InBattle() { return battle; }
        bool CanSummon(uint8_t) { return can; }
        bool CanPay(uint8_t, uint64_t) { return pay; }
        void Call(uint8_t m, uint64_t c) { ++calls; member = m; command = c; }
        const char* SummonOf(uint64_t) { return "Ifrit"; }
        void Log(const char* fmt, ...)
        {
            char b[512];
            va_list a;
            va_start(a, fmt);
            std::vsnprintf(b, sizeof(b), fmt, a);
            va_end(a);
            W.log.push_back(b);
        }
    };

    void Swaps()
    {
        const char* n = "swap";
        struct Run
        {
            FakeSwap g;
            SwapWatch<FakeSwap> w{g};
            Run() { Reset(); }
            void For(float seconds) { for (float t = 0; t < seconds; t += Dt) w.Tick(Dt); }
            void In(uint32_t mode, float seconds) { g.mode = mode; For(seconds); }
            // The one that is out leaves, and the gauge is ready again.
            void Gone() { In(SummonMode::Leaving, 3); In(SummonMode::Done, 0.1f); In(10, 0.1f); In(SummonMode::Gauge, 1); }
        };
        {
            Run r;
            r.In(SummonMode::Ready, 30);
            Check(r.g.calls == 0 && !r.w.Asked(), n, "nothing by itself");
        }
        {
            Run r;
            r.w.Ask(2, 77);
            r.For(0.5f);
            r.Gone();
            Check(r.g.calls == 0 && r.w.Asked(), n, "waits for the last one to go and the gauge to be ready");
            r.In(SummonMode::Ready, 0.1f);
            Check(r.g.calls == 1 && r.g.member == 2 && r.g.command == 77, n, "then that party member calls that summon");
            r.For(30);
            Check(r.g.calls == 1 && !r.w.Asked(), n, "once");
        }
        {
            Run r;
            r.w.Ask(0, 77);
            r.In(SummonMode::Out, 25);   // the one that is out finishes its ultimate first
            r.Gone();
            r.In(SummonMode::Ready, 0.1f);
            Check(r.g.calls == 1, n, "however long the one that is out takes, within a minute");
        }
        {
            Run r;
            r.w.Ask(0, 77);
            r.In(SummonMode::Out, 61);
            Check(!r.w.Asked() && LogCount("did not leave") == 1, n, "given up when it never leaves");
        }
        {
            Run r;
            r.w.Ask(0, 77);
            r.Gone();
            r.g.pay = false;
            r.In(SummonMode::Ready, 5);
            Check(r.g.calls == 0 && r.w.Asked(), n, "waits a little for the ATB");
            r.g.pay = true;
            r.For(0.1f);
            Check(r.g.calls == 1, n, "and calls when there is enough");
        }
        {
            Run r;
            r.w.Ask(0, 77);
            r.Gone();
            r.g.pay = false;
            r.In(SummonMode::Ready, 20);
            Check(r.g.calls == 0 && !r.w.Asked() && LogCount("not enough ATB or MP") == 1, n, "not forever");
        }
        {
            Run r;
            r.w.Ask(0, 77);
            r.Gone();
            r.g.can = false;
            r.In(SummonMode::Ready, 20);
            Check(r.g.calls == 0 && !r.w.Asked() && LogCount("does not allow it") == 1, n, "never against the game's own check");
        }
        {
            Run r;
            r.w.Ask(0, 77);
            r.In(SummonMode::Leaving, 1);
            r.g.battle = false;
            r.For(1);
            r.g.battle = true;
            r.In(SummonMode::Ready, 5);
            Check(r.g.calls == 0 && LogCount("fight is over") == 1, n, "not in the next fight");
        }
        {
            Run r;
            r.w.Ask(0, 77);
            r.Gone();
            r.In(SummonMode::Called, 1);
            r.In(SummonMode::Out, 60);
            r.In(SummonMode::Ready, 5);
            Check(r.g.calls == 0 && LogCount("another summon was called") == 1, n, "dropped when another summon is called by hand");
        }
        {
            Run r;
            r.w.Ask(0, 77);
            r.w.Ask(3, 88);
            r.Gone();
            r.In(SummonMode::Ready, 5);
            Check(r.g.calls == 1 && r.g.member == 3 && r.g.command == 88, n, "the last choice counts");
            r.w.Ask(3, 88);
            r.w.Cancel("Dismiss Summon was chosen");
            r.For(5);
            Check(r.g.calls == 1, n, "taken back");
        }
    }

    // Summon materia in normal slots (slots.hpp).
    void NormalSlots()
    {
        const char* n = "normal slots";
        const Carried odin{10, 110, 4, 2, true}, ifrit{20, 120, 1, 0, false}, alexander{30, 130, 3, 2, false};
        const Carried all[] = {odin, ifrit, alexander};
        const auto any = [](const Carried&) { return true; };
        const auto none = [](const Carried&) { return false; };
        const auto small = [](const Carried& c) { return c.spec == 20; };
        Check(OwnChoice(all, 3, any) == 0, n, "the summon slot's comes first when the fight has room for it");
        Check(OwnChoice(all, 3, small) == 1, n, "else the first one there is room for");
        Check(OwnChoice(all, 3, none) == 0, n, "with room for none, the summon slot's, as the game has it");
        Check(OwnChoice(all, 0, any) == -1, n, "nothing carried, nothing chosen");
        Check(FindCarried(all, 3, 130) == all + 2 && !FindCarried(all, 3, 140) && !FindCarried(all, 3, 0), n, "found by its command");

        // The game counts the summon slot's level when that summon is called, and level 1 for any other.
        Arrival a = ArriveAs({4, 52}, 110, 110, all);
        Check(a.level == 4 && a.value == 52, n, "the summon slot's arrives as the game has it: its level is counted once");
        a = ArriveAs({1, 50}, 130, 110, all + 2);
        Check(a.level == 3 && a.value == 52, n, "one in a normal slot arrives with its own materia's level");
        a = ArriveAs({1, 50}, 130, 0, all + 2);
        Check(a.level == 3 && a.value == 52, n, "also with an empty summon slot");
        a = ArriveAs({1, 50}, 140, 110, nullptr);
        Check(a.level == 1 && a.value == 50, n, "a summon nobody's materia names (a story one) is left alone");

        // The copy of everyone's slots a change is worked out on.
        std::vector<uint8_t> change(Sockets::Members * Sockets::Step + 0x100, 0xFF);
        const auto put = [&](int member, uint32_t from, int slot, int32_t id) {
            std::memcpy(change.data() + member * Sockets::Step + from + 4 * slot, &id, 4);
        };
        Check(!Sockets::Holds(change.data(), 77) && !Sockets::Holds(change.data(), -1), n, "empty slots hold nothing");
        put(0, Sockets::Weapon, 7, 77);
        put(14, Sockets::Armour, 0, 78);
        Check(Sockets::Holds(change.data(), 77) && Sockets::Holds(change.data(), 78), n, "in a weapon slot, in an armour slot, anyone's");
        Check(!Sockets::Holds(change.data(), 79), n, "but not one that is in none");
        const int32_t ids[] = {5, 6, 7};
        Check(Has(ids, 3, 7) && !Has(ids, 2, 7) && !Has(ids, 0, 5), n, "listed or not");
    }

    // The summon materia's tab on a materia screen.
    void SummonTabs()
    {
        const char* n = "summon tab";
        struct Screen
        {
            std::vector<uint8_t> rowOf;
            std::map<uint8_t, std::vector<int32_t>> listsOf;
            std::map<uint8_t, IdList> lists;
            std::vector<int32_t> summonsOf;
            TabRow row{};
            IdList summons{};
            int grown = 0;
            Screen(std::vector<uint8_t> tabs, std::vector<int32_t> s, int32_t room) : rowOf(tabs), summonsOf(s)
            {
                const int32_t count = int32_t(rowOf.size());
                rowOf.resize(16);
                row = {rowOf.data(), count, room};
                summons = {summonsOf.data(), int32_t(summonsOf.size()), int32_t(summonsOf.size())};
                for (const uint8_t t : tabs) Put(t, t ? std::vector<int32_t>{t * 10} : std::vector<int32_t>{10, 20, 30});
            }
            void Put(uint8_t tab, std::vector<int32_t> ids)
            {
                auto& v = listsOf[tab] = ids;
                const int32_t count = int32_t(v.size());
                v.resize(32);
                lists[tab] = {v.data(), count, count};
            }
            bool Give()
            {
                return GiveSummonTab(row, summons, [&](uint8_t t) { return lists.count(t) ? &lists[t] : nullptr; },
                                     [&](uint8_t t) { Put(t, summonsOf); },
                                     [&](IdList& l, int32_t) { ++grown; l.max = l.count + 8; }, [&] { ++grown; row.max = 16; });
            }
            bool Is(uint8_t tab, std::vector<int32_t> ids)
            {
                const IdList& l = lists[tab];
                return std::vector<int32_t>(l.items, l.items + l.count) == ids;
            }
            bool Row(std::vector<uint8_t> tabs) { return std::vector<uint8_t>(row.items, row.items + row.count) == tabs; }
        };
        Screen s({0, 1, 2, 3, 4}, {70, 71}, 5);
        Check(s.Give() && s.Row({0, 1, 2, 3, 4, SummonTab}), n, "it is the last tab");
        Check(s.Is(SummonTab, {70, 71}) && s.Is(AllTab, {10, 20, 30, 70, 71}) && s.Is(1, {10}), n, "summon materia there and under All, nowhere else");
        Check(s.grown == 2, n, "room is made when there is none");
        Check(!s.Give() && s.Row({0, 1, 2, 3, 4, SummonTab}) && s.Is(AllTab, {10, 20, 30, 70, 71}), n, "once");
        Screen few({0, 2}, {70}, 16);
        Check(few.Give() && few.Row({0, 2, SummonTab}), n, "also when the party has materia of few types");
        Screen no({0, 1}, {}, 16);
        Check(!no.Give() && no.Row({0, 1}) && no.Is(AllTab, {10, 20, 30}), n, "no summon materia, no tab");
        Screen only({}, {70}, 16);
        Check(only.Give() && only.Row({AllTab, SummonTab}) && only.Is(AllTab, {70}) && only.Is(SummonTab, {70}), n, "summon materia only");
        Screen odd({1, 2}, {70}, 16);
        Check(!odd.Give() && odd.Row({1, 2}), n, "a screen without All is left alone");
        Screen bad({0, 1}, {70}, 1);
        Check(!bad.Give() && bad.row.count == 2, n, "a list that makes no sense is left alone");
    }

    void SettingsFile()
    {
        const char* n = "settings file";
        Settings s;
        std::string notes;
        ParseSettings("[Summons]\r\nEnabled = 0 ; off\r\nAfterUltimate=leave\nMaxWaitSeconds=4.5\n# c\nRestoreBehavior=5\n"
                      "RestoreShow=no\nRestorePlace=off\nRestoreBar=0\nTrace=false\nLog=0\nBogus=1\nMaxWaitSeconds=abc\n",
                      s, notes);
        Check(!s.enabled && !s.stay && s.restoreBehavior == 5 && !s.restoreShow && !s.restorePlace &&
                  !s.restoreBar && !s.trace && !s.log, n, "values read");
        Check(notes.find("Bogus=1") != std::string::npos && notes.find("MaxWaitSeconds") == std::string::npos, n,
              "bad lines named", notes.c_str());
        Settings d;
        std::string none;
        ParseSettings("", d, none);
        Check(d.enabled && d.stay && d.restoreBehavior == Behavior::BattleLoop && d.restoreBar && none.empty(), n, "defaults kept");
        Check(d.gauge == Gauge::Normal && d.faster == 3.f, n, "the gauge keeps the game's pace by default");

        Check(d.anySlot, n, "summon materia in any slot by default");
        Check(d.mpCost == MpCost::On && d.dismiss && !d.freely && !d.several && !d.noStagger && d.pace == Pace::Normal && !d.breakLimit, n,
              "MP cost and Dismiss Summon on, the other options off by default");
        Settings o;
        std::string no;
        ParseSettings("SummonsInAnySlot=0\nMPCost=0\nDismissCommand=false\nSummonFreely=1\nSeveralSummons=1\nNoStagger=true\nAttackPace=fastest\nBreakDamageLimit=1\n", o, no);
        Check(!o.anySlot && o.mpCost == MpCost::Off && !o.dismiss && o.freely && o.several && o.noStagger && o.pace == Pace::Fastest && o.breakLimit && no.empty(), n,
              "the options read", no.c_str());
        const struct { const char* text; MpCost want; } mps[] = {{"MPCost=1", MpCost::On}, {"MPCost=On", MpCost::On}, {"MPCost=1997 costs", MpCost::Original},
            {"MPCost=Original", MpCost::Original}, {"MPCost=1997", MpCost::Original}, {"MPCost=Off", MpCost::Off}, {"MPCost=0", MpCost::Off}};
        for (const auto& m : mps) {
            std::string why;
            ParseSettings(m.text, o, why);
            Check(o.mpCost == m.want && why.empty(), n, m.text);
        }
        std::string badMp;
        ParseSettings("MPCost=1997 costs\nMPCost=cheap\n", o, badMp);
        Check(o.mpCost == MpCost::Original && badMp.find("MPCost=cheap") != std::string::npos, n, "a bad MP cost is ignored and named");
        ParseSettings("AttackPace=Fast\nAttackPace=quick\n", o, no);
        Check(o.pace == Pace::Fast && no.find("AttackPace=quick") != std::string::npos, n, "a bad pace is ignored and named");

        Settings g1, g2, g3;
        std::string n1, n2, n3;
        ParseSettings("SummonGauge = At Once\nFasterMultiplier=2.5\n", g1, n1);
        Check(g1.gauge == Gauge::AtOnce && g1.faster == 2.5f && n1.empty(), n, "SummonGauge=At Once, FasterMultiplier=2.5", n1.c_str());
        ParseSettings("summongauge=FASTER\n", g2, n2);
        Check(g2.gauge == Gauge::Faster && n2.empty(), n, "SummonGauge=FASTER");
        ParseSettings("SummonGauge=quick\nFasterMultiplier=0.5\nFasterMultiplier=101\n", g3, n3);
        Check(g3.gauge == Gauge::Normal && g3.faster == 3.f, n, "bad gauge values ignored");
        Check(n3.find("SummonGauge=quick") != std::string::npos && n3.find("FasterMultiplier=0.5") != std::string::npos &&
                  n3.find("FasterMultiplier=101") != std::string::npos, n, "and named", n3.c_str());
#ifdef SHIPPED_INI
        // The file the release ships: every line understood, and the same values as the built-in defaults.
        std::ifstream f(SHIPPED_INI);
        const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        Settings shipped;
        std::string notes2;
        ParseSettings(text, shipped, notes2);
        const Settings def;
        Check(!text.empty(), n, "the shipped file is there", SHIPPED_INI);
        Check(notes2.empty(), n, "the shipped file has no ignored lines", notes2.c_str());
        Check(Describe(shipped) == Describe(def), n, "the shipped file matches the defaults", Describe(shipped).c_str());
#endif
    }
}

int main()
{
    Vanilla();
    CutSceneStay();
    OnFieldStay();
    OneShot();
    HeldThenPlayed();
    HeldTooLong();
    SummonerDown();
    Paused();
    Frozen();
    Follower();
    FollowerOutlivesLeader();
    FollowerOneShot();
    ScriptedFinishingBlow();
    AddressReuse();
    DisabledMidway();
    RestoreOptions();
    SetDownAfterUltimate();
    SummonBar();
    TraceLooks();
    GaugeRules();
    GaugeFill();
    Dismissal();
    AttackPace();
    CutScenes();
    MpCosts();
    DamageLimits();
    SummonRows();
    Fights();
    Freely();
    Swaps();
    NormalSlots();
    SummonTabs();
    SettingsFile();
    std::printf("%d checks, %d failed\n", checks, failures);
    if (failures) {
        std::printf("last log lines:\n");
        const size_t from = W.log.size() > 25 ? W.log.size() - 25 : 0;
        for (size_t i = from; i < W.log.size(); ++i) std::printf("  %s\n", W.log[i].c_str());
    }
    return failures ? 1 : 0;
}
