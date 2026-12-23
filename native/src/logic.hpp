// OG Summoning Mechanics: what the mod decides, apart from how it reads the game, so tests can run it offline.
//
// The game, per summon (see sites.hpp for the states):
//   arrive -> fight (state 7, time counts down) -> time 0 -> ultimate -> removed or sent away.
// With the mod:
//   arrive -> the time is set to 0 at once, so the game itself starts the ultimate (cut-scene or on-field);
//   when the game is about to take the summon away afterwards, the mod puts it back to fighting with the time it
//   arrived with, and has the game show the HUD summon bar again (the game hides it when an ultimate starts); when
//   that time runs out, the mod sends it away the way RequestReturnSummon does, with no second ultimate.
// The game's own checks decide whether the ultimate can play yet. Until then the summon
// fights, with its bar running. If they never allow it, the ultimate comes at the end, as in the unmodded game.
//
// G is the game adapter: the real one reads the controller's memory (dllmain.cpp), the test one simulates it
// (tests/logic_test.cpp). Everything here runs inside the game's own calls, on the thread that ticks the summon.
#pragma once

#include <cstdarg>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace OGSM
{
    // The game's summon state machine (AEndBattleAISummonBaseController, native).
    namespace State
    {
        constexpr uint8_t Start = 1, CutScene = 2, Return = 3, Departing = 4, Remove = 5, Gone = 6, Fight = 7,
                          OnField = 8, Move = 9;
    }
    // ESummonBattleBehavior (reflected).
    namespace Behavior
    {
        constexpr uint8_t Appear = 0, ReadyToFight = 1, BattleLoop = 2, CommandExecute = 3, Hide = 4,
                          ResetLocation = 5, Return = 6, DoNothing = 7, AcceptingCommands = 8, MoveToAnother = 9;
    }

    inline const char* SummonName(uint8_t type)   // EEndBattleSummonType
    {
        static const char* names[] = {"Ifrit", "Chocobo & Moogle", "Shiva", "Debu Chocobo", "Leviathan", "Bahamut",
                                      "Titan", "Odin", "Kujata", "Alexander", "Phoenix", "Bahamut Arisen",
                                      "Carbuncle", "Cactuar", "Chocobo Chick", "Ramuh", "Gilgamesh", "Magic Pot",
                                      "Chocobo Chick (Rebirth)", "Moogle Trio"};
        return type < sizeof(names) / sizeof(names[0]) ? names[type] : "summon";
    }

    enum class Phase : uint8_t
    {
        Vanilla,    // left to the game
        Forcing,    // arrived: the ultimate is tried every frame until the game starts it
        Ultimate,   // the ultimate is playing; put back to fighting when it ends
        After,      // fighting after its ultimate; leaves when the time runs out
        OneShot,    // AfterUltimate=Leave: the game takes it away after the ultimate
        Leaving,    // sent away by the mod
        Follower,   // a second controller of the same summon (a rider, a child): follows the first one
        GaveUp,     // the ultimate was held too long: fights first, ultimate at the end (the game's way)
    };
    inline const char* PhaseName(Phase p)
    {
        static const char* names[] = {"vanilla", "forcing", "ultimate", "after", "one-shot", "leaving", "follower", "gave-up"};
        return names[unsigned(p)];
    }

    // How fast the summon gauge fills (the battle's summon points; sites.hpp). While a gauge fills, the game counts
    // once a frame: points = the whole points from time (1 a second unless a table sets another rate) + what each
    // party member's actions have added. A summon can be called once points reach the maximum (from the game's
    // SummonClearSummonPointLevel1-3 values).
    enum class Gauge : uint8_t
    {
        Normal,     // the game's own pace
        Faster,     // Settings::faster times the game's count, time and actions alike
        AtOnce,     // full as soon as the game starts to fill it
    };
    inline const char* GaugeName(Gauge g)
    {
        static const char* names[] = {"Normal", "Faster", "AtOnce"};
        return names[unsigned(g)];
    }

    // The points to leave in the gauge after the game's own count this frame (`points` of `max`). The game counts
    // afresh from its own sources every frame, so applying this every frame never compounds.
    inline int32_t GaugePoints(Gauge mode, float multiplier, int32_t points, int32_t max)
    {
        if (max <= 0 || points < 0 || points >= max) return points;
        if (mode == Gauge::AtOnce) return max;
        if (mode == Gauge::Faster && points > 0 && multiplier > 1.f) {
            const double p = double(points) * double(multiplier);
            return p >= double(max) ? max : int32_t(p);
        }
        return points;
    }

    // How long a summon waits between its own attacks (options.hpp).
    // What calling a summon costs.
    enum class MpCost : uint8_t { Off, On, Original };
    inline const char* MpCostName(MpCost m) { return m == MpCost::Off ? "Off" : m == MpCost::On ? "On" : "1997 costs"; }

    enum class Pace : uint8_t
    {
        Normal,     // the game's wait (5 or 8 seconds, from its summon table)
        Fast,       // half of it
        Fastest,    // next to none
    };
    inline const char* PaceName(Pace p)
    {
        static const char* names[] = {"Normal", "Fast", "Fastest"};
        return names[unsigned(p)];
    }
    // The wait for a summon whose table row says `game` seconds. The game copies the row's wait to the summon and to its
    // AI's memory when it arrives; the AI reads it there before every attack.
    inline float PaceSeconds(Pace p, float game)
    {
        if (!(game > 0)) return game;
        switch (p) {
        case Pace::Fast: return game * 0.5f;
        case Pace::Fastest: return game * 0.1f;
        default: return game;
        }
    }

    // What the request to show the HUD summon bar again came to (the game adapter's ShowBar). The game hides the bar
    // when a summon's ultimate starts and shows it only when a summon appears, so after the arrival ultimate the mod
    // asks the game to show it again (sites.hpp).
    enum class Bar : uint8_t
    {
        Shown,        // the game shows it
        Refused,      // the game's show routine did not show it now; asked again for a few seconds
        OtherMode,    // the summons are in a battle mode without this bar: left alone
        OtherState,   // the bar's state is not the one the ultimate leaves: left alone
        Unavailable,  // not found at start, or not as expected: left alone
    };
    inline const char* BarName(Bar b)
    {
        static const char* names[] = {"shown", "not shown yet", "another battle mode, left alone",
                                      "not in the state the ultimate leaves, left alone", "not available, left alone"};
        return names[unsigned(b)];
    }

    struct Settings
    {
        Gauge gauge = Gauge::Normal;  // how fast the summon gauge fills
        float faster = 3.f;           // Gauge::Faster: this many times the game's pace
        bool noStagger = false;       // the gauge starts to fill without waiting for a stagger
        bool several = false;         // when a summon is gone the gauge starts again, so another can be called
        bool freely = false;          // summon whenever you like: no gauge to fill, and a summon that is out can be swapped
        bool anySlot = true;          // summon materia go in weapon and armour slots too (slots.hpp)
        MpCost mpCost = MpCost::On;   // calling a summon costs MP: at this game's scale, or as much as in 1997
        bool dismiss = true;          // a Dismiss Summon command among the Summon Abilities
        Pace pace = Pace::Normal;     // how often a summon attacks by itself
        bool breakLimit = false;      // a summon's hits can go past 9,999
        bool enabled = true;          // ultimate on arrival
        bool stay = true;             // after the ultimate: stay and fight (true), or leave at once (OG one-shot)
        uint8_t restoreBehavior = Behavior::BattleLoop;
        bool restoreShow = true;      // call SetAppear(true) when putting the summon back: the cut-scene leaves it hidden
        bool restorePlace = true;     // set the summon down where it arrived when its ultimate leaves it in the air
        bool restoreBar = true;       // show the HUD summon bar again when putting the summon back
        bool trace = false;           // log every state change of every summon controller
        bool log = true;              // write OGSummoningMechanics.log
    };

    // What the settings come to: summoning freely is the three gauge settings at their most open, whatever they say.
    inline Settings Effective(Settings s)
    {
        if (s.freely) {
            s.gauge = Gauge::AtOnce;
            s.noStagger = s.several = true;
        }
        return s;
    }

    // Where a summon is and whether the game drew it lately (logged with Trace): to tell a summon that fights out of
    // sight from one that is not there.
    struct Sight
    {
        bool ok = false;        // its pawn was found
        bool drawn = false;     // the game drew it in the last fraction of a second (AActor::WasRecentlyRendered)
        int8_t hidden = -1;     // the actor's own hidden flag (AActor::bHidden): 1 hidden, 0 not, -1 unknown
        float x = 0, y = 0, z = 0;
    };

    // Where a summon stands (its feet), as the game's own GetCharacterFeetLocation and SetCharacterLocation have it.
    struct Place
    {
        bool ok = false;
        float x = 0, y = 0, z = 0;
    };
    inline float Distance(const Place& a, const Place& b)
    {
        const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    struct Record
    {
        void* ctrl = nullptr;
        uint64_t id = 0;
        Phase phase = Phase::Vanilla;
        float full = 0;               // the time it arrived with
        float waited = 0;             // how long the arrival ultimate has been held
        float lastHeldLog = -1;
        uint8_t ultimateFrom = 0;     // the state the game went to when the ultimate started (1 cut-scene, 8 on-field)
        uint8_t type = 0xFF;
        uint64_t lastTick = 0;        // G::Now() at its last Tick
        bool used = false;
        bool barRetry = false;        // the HUD bar was not shown at the restore: asked again while it fights
        float barWaited = 0, barNext = 0;
        int barAsks = 0;
        Sight arrived;                // where it arrived (Trace)
        Place ground, left;           // where its feet were when it arrived, and where the ultimate left them
        bool settling = false;        // just set down: looked at again in case the cut-scene's end moves it back
        float settled = 0;
        float seenWaited = 0, seenNext = 0;
        int seen = 0, drawn = 0;      // Trace looks, and how many found it drawn
        bool scene = false;           // its cut-scene is playing (its ultimate)
        float paced = 0;              // the attack wait AttackPace gave it; 0: the game's
        float ended = 0;              // seconds its last ultimate has been held, with no time left
    };

    template <class G>
    class Director
    {
    public:
        static constexpr int Slots = 8;
        static constexpr float Pad = 1000.f;          // the time the game counts from, so it never ends it itself
        static constexpr uint64_t LeaderStaleMs = 3000;

        static constexpr uint64_t DismissMs = 60000;      // a dismissal waits this long for an ultimate to finish
        static constexpr uint64_t DismissGraceMs = 1000;  // and this long for the summon's rider or child to follow

        explicit Director(G& game) : g(game) {}
        Settings settings;

        // The Dismiss Summon command, or another summon called in its place: the summon that is out leaves the next
        // time it fights (at once, unless its ultimate is playing), the way it does when its time runs out: with no
        // ultimate. `quick`: with no departure either, the way the game removes one after its cut-scene. The departure
        // takes 2 to 6 seconds, and a party member's ATB for the next summon could be spent in the meantime.
        void Dismiss(const char* why = "dismissed", bool quick = false)
        {
            dismissQuick = quick;
            dismissUntil = g.Now() + DismissMs;
            dismissWhy = why;
            g.Log("%s: the summon leaves", why);
        }

        // Is a summon's ultimate cut-scene playing? Whoever the game names as the attacker, a hit is the summon's then.
        bool SceneNow()
        {
            for (const Record& r : slots)
                if (r.used && r.scene && g.Now() - r.lastTick < LeaderStaleMs) return true;
            return false;
        }

        // The game's TimeUp virtual (state 7, once per frame). `orig(c, dt)` runs the game's own.
        template <class Orig>
        bool TimeUp(void* c, float dt, Orig&& orig)
        {
            Record* r = Find(c);
            if (!r) {
                if (!settings.enabled) {
                    // Kept so it can be dismissed, and to log where it is (Trace), to compare with the mod's summons.
                    r = Add(c, Phase::Vanilla);
                    if (settings.trace) r->arrived = g.See(c);
                    g.Log("%p %s: arrived with %.1f s; the game's way (Enabled=0)", c, SummonName(r->type), g.Time(c));
                }
                else {
                    r = Arrive(c);
                    if (!r) return orig(c, dt);
                }
            }
            if (DismissAsked() && !g.Frozen(c)) {
                if (const uint64_t grace = g.Now() + DismissGraceMs; dismissUntil > grace) dismissUntil = grace;
                Leave(c, r, dismissWhy, dismissQuick);
                return false;
            }
            switch (r->phase) {
            case Phase::Forcing: return Force(c, r, dt, orig);
            case Phase::After: return CountDown(c, r, dt, orig, true);
            case Phase::GaveUp: return LastUltimate(c, r, dt, orig);
            case Phase::Vanilla:
                if (settings.trace) Watch(c, r, dt);
                return orig(c, dt);
            case Phase::Follower: {
                // It does what the first one does: the game's way if that one is left to the game (or went before
                // its ultimate); otherwise no ultimate of its own, and no end to its time until that one's ultimate
                // is over.
                Record* lead = Leader();
                if (lead ? lead->phase == Phase::GaveUp || lead->phase == Phase::Vanilla : !ultimateDone)
                    return orig(c, dt);
                if (ultimateDone && !settings.stay) {
                    Leave(c, r, "the ultimate is over");
                    return false;
                }
                return CountDown(c, r, dt, orig, ultimateDone);
            }
            default: return orig(c, dt);
            }
        }

        // The game's summon Tick (runs the state machine). `orig(c, dt)` runs the game's own.
        template <class Orig>
        void Tick(void* c, float dt, Orig&& orig)
        {
            const uint8_t s0 = g.State(c);
            orig(c, dt);
            const uint8_t s1 = g.State(c);
            Record* r = Find(c);
            if (r) r->lastTick = g.Now();
            if (s1 != s0 && settings.trace)
                g.Log("%p %s: state %u -> %u, time %.2f, reason %u%s%s", c, SummonName(g.Type(c)), s0, s1, g.Time(c),
                      g.Reason(c), r ? ", " : "", r ? PhaseName(r->phase) : "");
            if (!r) return;
            r->scene = s1 == State::Start || s1 == State::CutScene;   // a record exists from its first fighting frame
            // Not before the arrival ultimate: a summon that attacks all the time keeps it waiting.
            if (s1 == State::Fight && r->phase != Phase::Forcing) KeepPace(c, r);
            if (s1 != s0 && r->phase == Phase::Ultimate) {
                // Cut-scene ultimate: 1 -> 2 -> 5 (the game removes the summon next). On-field ultimate: 8, then the
                // game sends it away (3).
                const bool over = r->ultimateFrom == State::OnField ? s1 == State::Return : s1 == State::Remove;
                if (over) Restore(c, r);
            } else if (s1 != s0 && r->phase == Phase::OneShot && (s1 == State::Remove || s1 == State::Return)) {
                ultimateDone = true;
            }
            // The departure ends in a callback outside the Tick (4 -> 5 -> 6), so "gone" is checked on every Tick.
            if (g.State(c) == State::Gone) {
                if (r->seen)
                    g.Log("%p %s gone (%s); drawn in %d of %d looks", c, SummonName(r->type), PhaseName(r->phase),
                          r->drawn, r->seen);
                else
                    g.Log("%p %s gone (%s)", c, SummonName(r->type), PhaseName(r->phase));
                Erase(r);
                dismissUntil = 0;   // a dismissal still waiting was for this one
            }
        }

        // The game is about to remove a summon at once. Some summons with an on-field ultimate (Posh Chocobo) end it that way
        // themselves, without being sent away first. True: it is back to fighting, and must not be removed. Any other
        // removal, and every one once the fight is over (`fighting`), is the game's.
        bool KeepFromRemoval(void* c, bool fighting)
        {
            Record* r = Find(c);
            if (!r || !fighting || r->phase != Phase::Ultimate || r->ultimateFrom != State::OnField ||
                g.State(c) != State::OnField)
                return false;
            Restore(c, r);
            return true;
        }

        // For tests and the log.
        const Record* Get(void* c) { return Find(c); }
        bool UltimateDone() const { return ultimateDone; }

    private:
        G& g;
        Record slots[Slots];
        void* leader = nullptr;
        uint64_t leaderId = 0;
        bool ultimateDone = false;
        uint64_t dismissUntil = 0;
        const char* dismissWhy = "dismissed";
        bool dismissQuick = false;

        // The AttackPace setting: the summon's attack wait, checked every frame it fights so a change of the setting
        // reaches a summon that is out. Left alone while the setting is Normal and was so all along.
        void KeepPace(void* c, Record* r)
        {
            if (settings.pace == Pace::Normal && !(r->paced > 0)) return;
            const float game = g.RowWait(c), want = PaceSeconds(settings.pace, game);
            if (!(want > 0) || g.Wait(c) == want) return;
            g.SetWait(c, want);
            if (want != r->paced)
                g.Log("%p %s: %.2f s between its attacks (the game's: %.2f s)", c, SummonName(r->type), want, game);
            r->paced = settings.pace == Pace::Normal ? 0 : want;
        }

        bool DismissAsked() { return dismissUntil && g.Now() < dismissUntil; }

        Record* Find(void* c)
        {
            for (Record& r : slots)
                if (r.used && r.ctrl == c) {
                    if (r.id == g.Id(c)) return &r;
                    g.Log("%p: a new object at a known address; the old record is dropped", c);
                    Erase(&r);   // the old object is gone; this is another one at the same address
                    return nullptr;
                }
            return nullptr;
        }

        Record* Leader()
        {
            if (!leader) return nullptr;
            for (Record& r : slots)
                if (r.used && r.ctrl == leader && r.id == leaderId) return &r;
            return nullptr;
        }

        Record* Add(void* c, Phase p)
        {
            Record* slot = nullptr;
            for (Record& r : slots)
                if (!r.used) { slot = &r; break; }
            if (!slot) {   // full: reuse the one that ticked longest ago
                slot = &slots[0];
                for (Record& r : slots)
                    if (r.lastTick < slot->lastTick) slot = &r;
                Erase(slot);
            }
            *slot = Record{};
            slot->used = true;
            slot->ctrl = c;
            slot->id = g.Id(c);
            slot->phase = p;
            slot->type = g.Type(c);
            slot->lastTick = g.Now();
            return slot;
        }

        void Erase(Record* r)
        {
            if (r->ctrl == leader && r->id == leaderId) { leader = nullptr; leaderId = 0; }
            *r = Record{};
        }

        Record* Arrive(void* c)
        {
            const float t = g.Time(c);
            const uint8_t type = g.Type(c);
            if (g.UltimateBegun(c) || !(t > 0)) {
                g.Log("%p %s: arrived with its ultimate begun or no time (%.2f); left to the game", c, SummonName(type), t);
                return Add(c, Phase::Vanilla);
            }
            Record* lead = Leader();
            if (lead && g.Now() - lead->lastTick < LeaderStaleMs) {
                Record* r = Add(c, Phase::Follower);
                r->full = t;
                g.Log("%p %s: arrived beside %p %s; it follows that one", c, SummonName(type), leader, SummonName(lead->type));
                return r;
            }
            Record* r = Add(c, Phase::Forcing);
            r->full = t;
            if (settings.trace) r->arrived = g.See(c);
            if (settings.restorePlace) r->ground = g.Feet(c);
            g.NoteBody(c);
            leader = c;
            leaderId = r->id;
            ultimateDone = false;
            dismissUntil = 0;   // a dismissal is for the summon before this one
            g.Log("%p %s: arrived with %.1f s; ultimate first", c, SummonName(type), t);
            return r;
        }

        static constexpr float Quiet = 2.f;
        template <class Orig>
        bool Force(void* c, Record* r, float dt, Orig&& orig)
        {
            // The game can hold it for a long time: party members using commands (reason 0) and the summon's own attacks (1)
            // take turns, above all with a mod that has the party use commands all the time, and limit breaks (7) come one
            // after another. So the mod tries for as long as the summon stays.
            if (r->waited >= r->full - 1.f) {
                g.SetTime(c, 1.f);
                r->phase = Phase::GaveUp;
                g.Log("%p %s: the game held the ultimate for %.1f s (reason %u), all its stay; at the end, then",
                      c, SummonName(r->type), r->waited, g.Reason(c));
                return orig(c, dt);
            }
            if (dt > 0) r->waited += dt;
            // At 0 the summon starts no attack of its own, which would keep the ultimate waiting until it is over; but its
            // bar is empty and it takes no orders. Most waits are over in a second. After Quiet the time is 0 only while
            // the game looks at it, and the summon fights.
            g.SetTime(c, 0.f);
            const bool result = orig(c, dt);
            const uint8_t s = g.State(c);
            if (s == State::Fight && r->waited > Quiet) {
                g.SetTime(c, r->full - r->waited > 1.f ? r->full - r->waited : 1.f);
                g.AllowOrders();   // at 0 the game has just refused the party's orders to it
            }
            if (s != State::Fight) {
                r->ultimateFrom = s;
                r->phase = settings.stay ? Phase::Ultimate : Phase::OneShot;
                g.Log("%p %s: ultimate started (%s) after %.2f s", c, SummonName(r->type),
                      s == State::OnField ? "on the field" : s == State::Start ? "cut-scene" : "state ?", r->waited);
            } else if (r->waited - r->lastHeldLog >= (r->waited < 5.f ? 1.f : 5.f)) {
                r->lastHeldLog = r->waited;
                g.Log("%p %s: ultimate held by the game (reason %u)", c, SummonName(r->type), g.Reason(c));
            }
            return result;
        }

        // The ultimate at the end, the game's way. The game can hold this one too, and the summon then stands there with an
        // empty bar, and no other can be called. If that goes on, it leaves.
        static constexpr float LastWait = 15.f;
        template <class Orig>
        bool LastUltimate(void* c, Record* r, float dt, Orig&& orig)
        {
            if (settings.trace) Watch(c, r, dt);
            const bool result = orig(c, dt);
            if (g.State(c) != State::Fight || g.Time(c) > 0 || g.Frozen(c)) {
                r->ended = 0;
                return result;
            }
            if (dt > 0) r->ended += dt;
            if (r->ended < LastWait) return result;
            g.Log("%p %s: the game held its last ultimate for %.0f s (reason %u)", c, SummonName(r->type), r->ended,
                  g.Reason(c));
            Leave(c, r, "its time ran out");
            return false;
        }

        // The game counts the time (its pauses, its frozen flag) but never ends it: the mod ends it, and sends the
        // summon away instead of a second ultimate. `expire` false: count, but don't end it (a follower waiting
        // for the leader's ultimate).
        template <class Orig>
        bool CountDown(void* c, Record* r, float dt, Orig&& orig, bool expire)
        {
            if (expire && g.SummonerDown() && !g.Frozen(c)) {
                Leave(c, r, "its summoner is down");
                return false;
            }
            const float t = g.Time(c);
            if (!(t > 0)) {
                // The mod never leaves the time at 0 here; the game's own scripts do (a story fight's finishing
                // blow, SummonFinishingBlow). That is the game asking for the ultimate: it gets it.
                r->phase = Phase::Vanilla;
                g.Log("%p %s: the game set its time to 0 (a scripted finishing blow); its ultimate, the game's way", c,
                      SummonName(r->type));
                return orig(c, dt);
            }
            // The game counts from a fixed value, so the step it takes is exact whatever the summon's time is.
            g.SetTime(c, Pad);
            const bool result = orig(c, dt);
            const float now = t - (Pad - g.Time(c));
            if (g.State(c) != State::Fight) {   // not expected: the game left state 7 by itself
                g.SetTime(c, now > 0 ? now : 0.f);
                g.Log("%p %s: the game moved it to state %u during the countdown; left to the game", c,
                      SummonName(r->type), g.State(c));
                r->phase = Phase::Vanilla;
                return result;
            }
            if (now <= 0) {
                if (!expire) { g.SetTime(c, 0.01f); return result; }
                g.SetTime(c, 0.f);
                Leave(c, r, "its time ran out");
                return false;
            }
            g.SetTime(c, now);
            if (r->barRetry) RetryBar(c, r, dt);
            if (r->settling) Settle(c, r, dt);
            if (r->ultimateFrom != State::OnField) g.KeepSeats(c);
            if (settings.trace) Watch(c, r, dt);
            return result;
        }

        // Trace: where the summon is and whether the game drew it lately, as it fights (after its ultimate, or the
        // game's way): at once, after 2 s and 10 s, then every 15 s; and how often it was drawn, when it is gone.
        static constexpr float SeeFirst = 2.f, SeeThen = 10.f, SeeEvery = 15.f;
        void Watch(void* c, Record* r, float dt)
        {
            if (dt > 0 && dt < 1.f) r->seenWaited += dt;
            if (r->seenWaited < r->seenNext) return;
            r->seenNext = r->seenNext < SeeFirst ? SeeFirst : r->seenNext < SeeThen ? SeeThen : r->seenNext + SeeEvery;
            const Sight s = g.See(c);
            if (!s.ok) {
                g.Log("%p %s: look after %.0f s: no pawn", c, SummonName(r->type), r->seenWaited);
                return;
            }
            ++r->seen;
            r->drawn += s.drawn;
            const char* hidden = s.hidden < 0 ? "" : s.hidden ? ", hidden flag set" : ", hidden flag clear";
            if (r->arrived.ok) {
                const float dx = s.x - r->arrived.x, dy = s.y - r->arrived.y, dz = s.z - r->arrived.z;
                g.Log("%p %s: look after %.0f s: %s%s, %.1f m from where it arrived (%.1f m up)", c, SummonName(r->type),
                      r->seenWaited, s.drawn ? "drawn" : "not drawn", hidden,
                      std::sqrt(dx * dx + dy * dy + dz * dz) / 100.f, dz / 100.f);
            } else {
                g.Log("%p %s: look after %.0f s: %s%s", c, SummonName(r->type), r->seenWaited,
                      s.drawn ? "drawn" : "not drawn", hidden);
            }
        }

        // The game did not show the bar at the restore (its own checks said not now): ask again twice a second for a
        // few seconds. Asking again does no harm: the game's routine does nothing while the bar is shown.
        static constexpr float BarRetrySeconds = 5.f, BarRetryEvery = 0.5f;
        void RetryBar(void* c, Record* r, float dt)
        {
            if (dt > 0 && dt < 1.f) r->barWaited += dt;
            if (r->barWaited < r->barNext) return;
            r->barNext += BarRetryEvery;
            const Bar b = g.ShowBar();
            ++r->barAsks;
            if (b == Bar::Refused && r->barWaited < BarRetrySeconds) return;
            r->barRetry = false;
            g.Log("%p %s: summon bar: %s after %.1f s (%d asks)", c, SummonName(r->type),
                  b == Bar::Refused ? "still not shown; given up" : BarName(b), r->barWaited, r->barAsks);
        }

        // An ultimate's cut-scene leaves the summon where the cut-scene ended: Titan and Odin 8 m up in the air, where
        // Titan then stays and does nothing. It goes back to where it arrived, whatever height that is (some summons
        // fly), unless it is at about that height anyway: then it goes on from where it is.
        static constexpr float OffGround = 150.f, SettleSeconds = 1.f;
        void SetDown(void* c, Record* r)
        {
            if (!r->ground.ok) return;
            r->left = g.Feet(c);
            if (!r->left.ok || std::fabs(r->left.z - r->ground.z) <= OffGround) return;
            g.PutAt(c, r->ground);
            r->settling = true;
            r->settled = 0;
            const Place now = g.Feet(c);
            g.Log("%p %s: its ultimate left it %.1f m up; set down where it arrived, %.1f m away (now %.1f m up)", c,
                  SummonName(r->type), (r->left.z - r->ground.z) / 100.f, Distance(r->left, r->ground) / 100.f,
                  (now.z - r->ground.z) / 100.f);
        }

        // Set down once more if it is back where the ultimate left it (and only then: its own attacks may jump).
        void Settle(void* c, Record* r, float dt)
        {
            if (dt > 0 && dt < 1.f) r->settled += dt;
            if (r->settled >= SettleSeconds) r->settling = false;
            const Place now = g.Feet(c);
            if (!now.ok || Distance(now, r->left) > 50.f) return;
            g.PutAt(c, r->ground);
            r->settling = false;
            g.Log("%p %s: back in the air after %.2f s; set down again", c, SummonName(r->type), r->settled);
        }

        void Leave(void* c, Record* r, const char* why, bool quick = false)
        {
            r->phase = Phase::Leaving;
            g.Log("%p %s: %s; it leaves (no second ultimate)", c, SummonName(r->type), why);
            if (!quick || !g.RemoveNow(c)) g.RequestReturn(c);
        }

        void Restore(void* c, Record* r)
        {
            const uint8_t was = g.State(c);
            g.SetState(c, State::Fight);
            g.SetTime(c, r->full);
            const bool changed = g.SetBehavior(c, settings.restoreBehavior);
            SetDown(c, r);   // before it is shown
            if (r->ultimateFrom != State::OnField) g.WakeBody(c);   // the cut-scene has put it away: it could attack, but not walk
            if (settings.restoreShow) g.Show(c);
            // The game lets the party give orders again after a cut-scene ultimate, but not after one on the field.
            if (r->ultimateFrom == State::OnField) g.TakeOrders(c);
            r->phase = Phase::After;
            ultimateDone = true;
            g.Log("%p %s: ultimate over (state %u); back to fighting with %.1f s, behaviour %u %s%s", c,
                  SummonName(r->type), was, r->full, settings.restoreBehavior, changed ? "set" : "unchanged",
                  settings.restoreShow ? ", shown" : "");
            if (settings.restoreBar) {
                const Bar b = g.ShowBar();
                r->barAsks = 1;
                r->barWaited = 0;
                r->barNext = BarRetryEvery;
                r->barRetry = b == Bar::Refused;
                g.Log("%p %s: summon bar: %s%s", c, SummonName(r->type), BarName(b),
                      r->barRetry ? "; asking again for a few seconds" : "");
            }
        }
    };

    // Runs inside the game's gauge count, once a frame while a summon gauge fills: applies Settings::gauge and logs a
    // few lines per gauge (when it starts, every 10 s of filling with Trace, and when it is full, with how long it
    // took). The time is the frame time the game counted with, so pauses are not counted.
    template <class G>
    class GaugeWatch
    {
    public:
        static constexpr uint64_t NewGaugeGapMs = 20000;   // no count for this long: the next count is a new gauge
        static constexpr float NoteSeconds = 10.f;

        explicit GaugeWatch(G& game) : g(game) {}

        // `points` of `max`: the game's count this frame and what a summon needs; `rate`: points a second from time.
        // Returns the points to leave in the gauge.
        int32_t Count(const Settings& s, int32_t points, int32_t max, float rate, float dt)
        {
            const uint64_t now = g.Now();
            if (!counting || points < last || now - lastMs > NewGaugeGapMs) {
                counting = true;
                full = false;
                seconds = 0;
                nextNote = NoteSeconds;
                g.Log("gauge: filling (%s): %d of %d points, %.2f a second from time", Mode(s), points, max, rate);
            }
            last = points;
            lastMs = now;
            if (dt > 0 && dt < 1.f) seconds += dt;
            const int32_t out = GaugePoints(s.gauge, s.faster, points, max);
            if (!full && max > 0 && out >= max) {
                full = true;
                g.Log("gauge: full after %.1f s (%s; the game's own count %d of %d)", seconds, Mode(s), points, max);
            } else if (!full && s.trace && seconds >= nextNote) {
                nextNote += NoteSeconds;
                g.Log("gauge: %d of %d after %.0f s (the game's own count %d)", out, max, seconds, points);
            }
            return out;
        }

    private:
        G& g;
        bool counting = false, full = false;
        int32_t last = 0;
        uint64_t lastMs = 0;
        float seconds = 0, nextNote = NoteSeconds;
        char mode[32]{};

        const char* Mode(const Settings& s)
        {
            if (s.gauge != Gauge::Faster) return GaugeName(s.gauge);
            std::snprintf(mode, sizeof(mode), "Faster x%g", s.faster);
            return mode;
        }
    };
}
