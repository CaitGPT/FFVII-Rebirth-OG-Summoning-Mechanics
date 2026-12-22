// OG Summoning Mechanics: what the options beside the arrival ultimate decide (more summons in a fight, no stagger
// needed, summoning freely and swapping summons, MP cost, damage past 9,999, the Dismiss Summon command's words), apart
// from how the game is read, so tests can run it offline. The attack pace and the dismissal itself are in logic.hpp, with
// the summon they act on.
// option_sites.hpp finds the game code they use; dllmain.cpp joins the two.
#pragma once

#include <cstdint>
#include <cstdio>

#include "logic.hpp"

namespace OGSM
{
    // ---- MP cost. ----
    //
    // The 1997 game's costs, scaled to this one. Fitted on the 14 attack spells both games have, a spell that cost m
    // there costs about 2.378 * m^0.544 here (logarithmic least squares; spells here cost from 2 to 40). Each summon's
    // 1997 cost goes through that line; the summons the 1997 game didn't have get a cost near the ones of their rank.
    // docs/HOW-IT-WORKS.md has the working. The second number is the 1997 cost itself, for the setting that asks for it;
    // the four summons that game didn't have get one that keeps their place in the order.
    //
    // The game's row for calling a summon (BattleAbility, "M_SMN_<number>_atk001_01") has an MP field like a spell's,
    // set to 0. The mod puts the cost there, in memory, and the game charges it with the ATB.
    struct SummonMp
    {
        const wchar_t* row;    // the command that calls it (BattleAbility)
        const wchar_t* spec;   // the summon itself (BattleSummonSpec), as a party member's summon materia names it
        const char* name;
        int32_t cost;          // MPCost=On: at this game's scale
        int32_t original;      // MPCost=1997 costs: what it cost there (for mods that give this game's MP the 1997 scale)

        int32_t Cost(MpCost m) const { return m == MpCost::Original ? original : cost; }
    };
    constexpr SummonMp SummonMps[] = {
        {L"M_SMN_001_atk001_01", L"SU0001_00_Chocobo_Standard", "Chocobo & Moogle", 10, 14},
        {L"M_SMN_110_atk001_01", L"SU0006_04_Moogle_BardEnd2", "Moogle Trio", 10, 14},
        {L"M_SMN_108_atk001_01", L"SU0009_01_Hinachocobo_VariationEND2", "Posh Chocobo", 10, 14},
        {L"M_SMN_004_atk001_01", L"SU0002_00_Shiva_Standard", "Shiva", 16, 32},
        {L"M_SMN_003_atk001_01", L"SU0000_00_Ifrit_Standard", "Ifrit", 16, 34},
        {L"M_SMN_010_atk001_01", L"SU1000_00_Ramuh_Standard", "Ramuh", 18, 40},
        {L"M_SMN_101_atk001_01", L"SU2000_00_Titan_Standard", "Titan", 19, 46},
        {L"M_SMN_109_atk001_01", L"SU2070_00_Magicpot_StandardEND2", "Magic Pot", 22, 60},
        {L"M_SMN_005_atk001_01", L"SU0004_00_Leviathan_Standard", "Leviathan", 25, 78},
        {L"M_SMN_106_atk001_01", L"SU2015_00_Sleipnir_Standard", "Odin", 26, 80},
        {L"M_SMN_104_atk001_01", L"SU2020_00_Kjata_Standard", "Kujata", 31, 110},
        {L"M_SMN_103_atk001_01", L"SU2030_00_Alexander_Standard", "Alexander", 32, 120},
        {L"M_SMN_105_atk001_01", L"SU2050_00_NeoBahamut_Standard", "Bahamut Arisen", 35, 140},
        {L"M_SMN_107_atk001_01", L"SU2060_00_Gilgamesh_Standard", "Gilgamesh", 38, 160},
        {L"M_SMN_102_atk001_01", L"SU2040_00_Phoenix_Standard", "Phoenix", 40, 180},
    };
    constexpr int SummonMpCount = int(sizeof(SummonMps) / sizeof(SummonMps[0]));

    // The game gives an action's MP back when it ends before it is marked as carried out. A summon's arrival cuts the
    // caller's move short, so its call always ends that way; at the game's own cost of 0 that never showed. Once the
    // summon is out, the call was carried out and its MP stays paid. Before that (the caller was knocked out of the
    // move, and no summon comes) the game gives it back.
    inline bool KeepPaid(bool summonCall, int32_t paid, uint32_t mode);

    // Is this row name one of the same summon's as `spec`: the same code before the first "_" ("SU2015"), or the
    // summon's name between two of them?
    inline bool SameSummon(const wchar_t* row, const wchar_t* spec, const char* name)
    {
        int i = 0;
        while (row[i] && row[i] == spec[i] && row[i] != L'_') ++i;
        if (i > 2 && row[i] == L'_' && spec[i] == L'_') return true;
        for (const wchar_t* p = row; *p; ++p) {
            if (*p != L'_') continue;
            int k = 0;
            while (name[k] && p[1 + k] == static_cast<wchar_t>(name[k])) ++k;
            if (!name[k] && p[1 + k] == L'_') return true;
        }
        return false;
    }

    // One row's MP field. The game (or another mod's table) may have its own cost there: that one stays.
    struct MpField
    {
        bool seen = false;
        int32_t original = 0;
        int32_t put = 0;       // what the mod last left there: another of our costs when the setting has changed since

        // The value to leave in the field, which holds `now`. `cost`: ours; `on`: the MPCost setting.
        int32_t Value(int32_t now, int32_t cost, bool on)
        {
            if (!seen) { seen = true; original = now; }
            else if (now != original && now != cost && now != put) original = now;   // the table was loaded again or changed
            return put = on && original == 0 ? cost : original;
        }
    };

    // ---- Damage past 9,999. ----
    //
    // The game computes a hit's damage as a double and cuts it to 9,999 when a party member or a summon is involved,
    // or to 99,999 for the few hits it lets past that.
    constexpr double DamageLimit = 9999.0, DamageLimitHigh = 99999.0;

    // Is this a hit the option may change: cut by the game to 9,999?
    inline bool DamageCut(double before, double after) { return after == DamageLimit && before > DamageLimit; }
    // What a summon's cut hit does instead.
    inline double DamageUncut(double before) { return before < DamageLimitHigh ? before : DamageLimitHigh; }

    // ---- Several summons in a fight, and no stagger needed. ----
    //
    // The game's summon manager is in one "mode" at a time in a fight.
    namespace SummonMode
    {
        constexpr uint32_t None = 1,       // nothing (more) to call
                           Gauge = 4,      // the gauge fills, once the first stagger has started it
                           Ready = 5,      // a summon can be called, until the time for it runs out (then None)
                           Called = 6,     // a party member calls it
                           Out = 7,        // it is out, and its bar runs down
                           Leaving = 8,    // it has gone, but the game waits to be told so
                           Done = 9;       // the summon is gone: no other in this fight
    }

    inline bool KeepPaid(bool summonCall, int32_t paid, uint32_t mode)
    {
        return summonCall && paid > 0 && mode == SummonMode::Out;
    }

    enum class Again : uint8_t
    {
        Started,    // the gauge starts again
        Busy,       // the HUD is not done with the last summon yet
        NotNow,     // nothing to start again
    };

    // Runs after the game's own summon manager tick, once a frame. G reads the game (dllmain.cpp; a stand-in in the
    // tests): SummonMode(), LastSummonMode(), Calls() (summons called or passed up since the gauge started), InFight()
    // (in a battle with enemies left), GaugeWaits() (it waits for a stagger), StartGauge() (the game's "a stagger
    // happened", with all its other checks), StartAgain(), ClearUsed() (the
    // simulator's "this course has used its summon" mark), and ReadyTime() and SetReadyTime() (how long a summon can
    // still be called; 0 when that was not found).
    //
    // The game tells the manager "it leaves" and "it is gone" in one go. By the time its mode is Leaving it has missed
    // the second, and waits for it for the rest of the fight: nothing in the game needs more, as a fight has one summon.
    // FinishLeaving() tells it again, and the game then goes to Done by itself.
    //
    // Summoning freely (Effective: at once, no stagger, again and again) also asks more often, starts again as soon as
    // the last summon is gone, and keeps the time to call one from running out: nothing but a summon that is out uses
    // up its bar.
    template <class G>
    class FightWatch
    {
    public:
        static constexpr float Every = 0.5f;          // seconds between looks
        static constexpr float AfterSummon = 1.5f;    // after a summon is gone, before the gauge starts again
        static constexpr float GoneAfter = 0.25f;     // in Leaving, before the game is told that it is gone
        static constexpr float SlowNote = 15.f;
        static constexpr float FreeEvery = 0.1f;      // seconds between looks when summoning freely

        explicit FightWatch(G& game) : g(game) {}

        void Tick(const Settings& s, float dt)
        {
            const uint32_t mode = g.SummonMode();
            if (mode != lastMode) {
                before = lastMode;
                lastMode = mode;
                waited = next = 0;
                asks = 0;
                noted = false;
                held = 0;
            }
            if (s.freely && mode == SummonMode::Ready) {
                const float left = g.ReadyTime();
                if (!(held > 0)) held = left;
                else if (left < held) g.SetReadyTime(held);
                return;
            }
            if (s.several && mode == SummonMode::Leaving) {
                if (dt > 0 && dt < 1.f) waited += dt;
                if (waited < GoneAfter || waited < next) return;
                next = waited + SlowNote;
                g.FinishLeaving();
                return;
            }
            // A course of the Combat Simulator has one summon in all its rounds: once it is used, the next rounds' gauges never
            // start. With several summons they may.
            if (s.several && mode == SummonMode::Gauge && (course -= dt > 0 && dt < 1.f ? dt : 0) <= 0) {
                course = Every;
                g.ClearUsed();
            }
            const bool start = s.noStagger && mode == SummonMode::Gauge;
            // "None" is also the mode of a fight without summons; after "ready" it means that nobody called one in time.
            const bool passed = mode == SummonMode::None && g.Calls() > 0 &&
                                (before == SummonMode::Ready || g.LastSummonMode() == SummonMode::Ready);
            const bool again = s.several && (mode == SummonMode::Done || passed);
            if (!start && !again) return;
            if (dt > 0 && dt < 1.f) waited += dt;
            if (waited < next) return;
            next = waited + (s.freely ? FreeEvery : Every);
            if (start ? !g.GaugeWaits() : !s.freely && waited < AfterSummon) return;
            if (!g.InFight()) return;
            if (start) {
                g.StartGauge();
                ++asks;
                if (!g.GaugeWaits()) g.Log("gauge: started without a stagger (NoStagger)");
                else if (!noted && waited >= SlowNote) {
                    noted = true;
                    g.Log("gauge: asked to start without a stagger %d times; the game's other checks say not yet", asks);
                }
                return;
            }
            const Again a = g.StartAgain();
            ++asks;
            if (a == Again::Started)
                g.Log("another summon: the gauge starts again %.1f s after the last one (%s)", waited,
                      mode == SummonMode::Done ? "it is gone" : "it was not called in time");
            else if (!noted && waited >= SlowNote) {
                noted = true;
                g.Log("another summon: waiting (%s, %d asks)", a == Again::Busy ? "the HUD is busy" : "not now", asks);
            }
        }

    private:
        G& g;
        uint32_t lastMode = 0, before = 0;
        float waited = 0, next = 0, held = 0, course = 0;
        int asks = 0;
        bool noted = false;
    };

    // ---- Swapping summons. ----
    //
    // Another summon chosen while one is out: that one leaves first, as if dismissed (logic.hpp), and once the game can
    // call a summon again this asks for the new one, the way the game's own menu does. The party member then calls it
    // and pays for it as always. G: SummonMode(), InBattle(), CanSummon(member) (the game's own check), CanPay(member,
    // command) (its ATB and MP check), Call(member, command), SummonOf(command) (its name, for the log), Log().
    template <class G>
    class SwapWatch
    {
    public:
        static constexpr float GiveUp = 15.f;       // once the last one is gone: this long for the game to say yes
        static constexpr float GoneBy = 60.f;       // and this long for that one to go

        explicit SwapWatch(G& game) : g(game) {}

        bool Asked() const { return command != 0; }
        void Ask(uint8_t who, uint64_t what)
        {
            member = who;
            command = what;
            waited = gone = 0;
        }
        void Cancel(const char* why)
        {
            if (!command) return;
            g.Log("swap: %s is not called: %s", g.SummonOf(command), why);
            command = 0;
        }

        // Every frame, after the game's own summon manager tick.
        void Tick(float dt)
        {
            if (!command) return;
            if (dt > 0 && dt < 1.f) waited += dt;
            if (!g.InBattle()) { Cancel("the fight is over"); return; }
            const uint32_t mode = g.SummonMode();
            if (mode == SummonMode::Out || mode == SummonMode::Leaving) {
                gone = waited;
                if (waited >= GoneBy) Cancel("the summon that is out did not leave");
                return;
            }
            if (mode == SummonMode::Called) { Cancel("another summon was called"); return; }
            const bool ready = mode == SummonMode::Ready && g.CanSummon(member);
            if (ready && g.CanPay(member, command)) {
                const uint64_t what = command;
                command = 0;
                g.Call(member, what);
                g.Log("swap: party member %u calls %s, %.1f s after it was chosen (the last one was gone after %.1f s)",
                      member, g.SummonOf(what), waited, gone);
            } else if (waited - gone >= GiveUp) {
                Cancel(ready ? "not enough ATB or MP" : mode == SummonMode::Ready ? "the game does not allow it now"
                                                                                   : "the gauge is not ready");
            }
        }

    private:
        G& g;
        uint8_t member = 0;
        uint64_t command = 0;
        float waited = 0, gone = 0;
    };

    // ---- The commands the mod adds to the Summon Abilities list. ----
    //
    // After the summon's own abilities: with SummonFreely the party member's own summon, to call it in place of the one
    // that is out (the game's own command for it, with its words and cost); then Dismiss Summon.
    //
    // Dismiss Summon is a command row the game has but never shows (a backstep of the summons' own), under these words.
    // They follow the game's own for the same thing: "Dismiss Moogle" and its Japanese, and its summon help lines.
    struct Words
    {
        const wchar_t* name;
        const wchar_t* help;
    };
    inline constexpr wchar_t DismissName[] = L"Dismiss Summon", DismissHelp[] = L"Dismiss the summon.";
    inline constexpr wchar_t DismissNameJa[] = L"\u53EC\u559A\u7363\u3092\u5E30\u3059";
    inline constexpr wchar_t DismissHelpJa[] = L"\u53EC\u559A\u7363\u3092\u5E30\u3057\u307E\u3059\u3002";
    constexpr const wchar_t* DismissRow = L"SU2000_01_BackStep01";
    // The game's "Yes", in the player's language, tells the language (as in our other mods): Japanese here, else
    // English.
    constexpr const wchar_t* LanguageProbe = L"$menu_pause_0007_0001";
    inline bool IsKana(wchar_t ch) { return ch >= 0x3040 && ch <= 0x30FF; }
    inline Words DismissWords(const wchar_t* yes)
    {
        bool kana = false;
        for (const wchar_t* p = yes; p && *p; ++p) kana = kana || IsKana(*p);
        if (kana) return {DismissNameJa, DismissHelpJa};
        return {DismissName, DismissHelp};
    }
}
