// OG Summoning Mechanics: summon materia in normal slots, apart from how the game is read, so tests can run it offline.
//
// The game treats a summon materia in a weapon or armour slot like any other: it adds its command to the Summon list and
// its stats to the party member. Three things still know only the summon slot, and the mod sees to those:
//   the materia screens, which list summon materia for the summon slot only;
//   "the party member's summon", which the game's checks before and in a fight ask for: one, from the summon slot;
//   the level a summon arrives with, which is the summon slot's materia's when that is the one called, else 1.
// And the same materia must not be in the summon slot and in a normal slot at once: the game never expects it.
// slot_sites.hpp finds the game code; dllmain.cpp joins the two.
#pragma once

#include <cstdint>

namespace OGSM
{
    constexpr int SocketsEach = 8;                        // the slots a weapon or a piece of armour can have
    constexpr int CarriedMax = 1 + 2 * SocketsEach;       // the summon slot, the weapon's and the armour's

    // A summon materia a party member carries.
    struct Carried
    {
        uint64_t spec = 0;       // the summon it names (BattleSummonSpec)
        uint64_t command = 0;    // the command it gives at its level (BattleAbility)
        int32_t level = 0;       // the materia's
        int32_t value = 0;       // what that level adds to the summon's own level
        bool slot = false;       // in the summon slot
    };

    // Which of them is "the party member's summon", where the game asks for one: the first this fight has room for, the
    // summon slot's before the others; the first of all when none has. -1: none.
    template <class Fits>
    int OwnChoice(const Carried* c, int n, Fits fits)
    {
        for (int i = 0; i < n; ++i)
            if (fits(c[i])) return i;
        return n > 0 ? 0 : -1;
    }

    inline const Carried* FindCarried(const Carried* c, int n, uint64_t command)
    {
        for (int i = 0; command && i < n; ++i)
            if (c[i].command == command) return c + i;
        return nullptr;
    }

    // How a summon arrives: the materia level, and the summon's own level (which the materia's level raises).
    struct Arrival
    {
        int32_t level;
        int32_t value;
    };
    // `slotCommand`: the command of the materia the game keeps as the party member's; it has used that one's level when
    // it is the command that was chosen, and none otherwise.
    inline Arrival ArriveAs(Arrival game, uint64_t command, uint64_t slotCommand, const Carried* c)
    {
        if (!c || command == slotCommand) return game;
        return {c->level, game.value + c->value};
    }

    // The game's lists: of materia (their numbers), and of a materia screen's tabs.
    template <class T>
    struct GameList
    {
        T* items;
        int32_t count, max;
    };
    using IdList = GameList<int32_t>;
    using TabRow = GameList<uint8_t>;
    template <class T>
    bool Sane(const GameList<T>& l) { return l.count >= 0 && l.count <= l.max && l.max <= 0x4000 && (l.items || !l.count); }

    // The tabs: all materia, then one for each type but summons (1 to 4). The game has room for one more, 5, for a type
    // no materia is of; it is the summon materia's here.
    constexpr uint8_t AllTab = 0, SummonTab = 5, SummonIcon = 4, UnusedIcon = 5;

    inline bool Has(const int32_t* ids, int32_t n, int32_t id)
    {
        for (int32_t i = 0; i < n; ++i)
            if (ids[i] == id) return true;
        return false;
    }

    // Puts the summon materia in a list that has none of them yet. `grow(list, how many it had)` makes room.
    template <class Grow>
    void ListAlso(IdList& all, const IdList& summons, Grow grow)
    {
        if (!Sane(all) || !Sane(summons)) return;
        for (int32_t i = 0; i < summons.count; ++i) {
            const int32_t id = summons.items[i];
            if (Has(all.items, all.count, id)) continue;
            const int32_t at = all.count++;
            if (all.count > all.max) grow(all, at);
            all.items[at] = id;
        }
    }

    // A materia screen has worked out its tabs: gives it the summon materia's, the last one, and puts them under "All"
    // too. `find(tab)`: that tab's list, or null; `add(tab)`: gives it one with the summon materia in it; `growRow()`.
    template <class Find, class Add, class Grow, class GrowRow>
    bool GiveSummonTab(TabRow& row, const IdList& summons, Find find, Add add, Grow grow, GrowRow growRow)
    {
        if (!Sane(row) || !Sane(summons) || !summons.count) return false;
        for (int32_t i = 0; i < row.count; ++i)
            if (row.items[i] >= SummonTab) return false;
        const auto append = [&](uint8_t tab) {
            const int32_t at = row.count++;
            if (row.count > row.max) growRow();
            row.items[at] = tab;
        };
        if (row.count) {
            IdList* all = row.items[0] == AllTab ? find(AllTab) : nullptr;
            if (!all) return false;
            ListAlso(*all, summons, grow);
        } else {                                          // the party has no other materia
            add(AllTab);
            append(AllTab);
        }
        add(SummonTab);
        append(SummonTab);
        return true;
    }

    // The game works out a change of slots on a copy of every party member's (SocketsRefresh's argument).
    namespace Sockets
    {
        constexpr int Members = 0xF;
        constexpr uint32_t Step = 0xC0, Weapon = 0x88, Armour = 0x38;
        // Is this materia in a normal slot of anyone's?
        inline bool Holds(const uint8_t* change, int32_t id)
        {
            for (int m = 0; id != -1 && m < Members; ++m) {
                const uint8_t* at = change + m * Step;
                if (Has(reinterpret_cast<const int32_t*>(at + Weapon), SocketsEach, id) ||
                    Has(reinterpret_cast<const int32_t*>(at + Armour), SocketsEach, id))
                    return true;
            }
            return false;
        }
    }
}
