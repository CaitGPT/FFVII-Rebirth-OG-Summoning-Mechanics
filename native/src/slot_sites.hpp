// OG Summoning Mechanics: where the game code for summon materia in normal slots is (slots.hpp), found by byte patterns
// when the game starts, like option_sites.hpp and tested the same way.
#pragma once

#include <Windows.h>

#include "option_sites.hpp"

namespace OGSM::Sites
{
    constexpr Site SlotPatterns[] = {
        // The materia menu: a weapon or armour slot was chosen (menu), so its list opens. With the menu's fields.
        {"MenuPress", "48 89 5C 24 20 55 56 57 41 54 41 55 41 56 41 57 48 8B EC B8 60 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 81 D8 04 00 00 48 8B D9 48 63 91 90 04 00 00 44 8A 24 02 8A 81 10 04 00 00 3C 09"},
        // In its refresh: empty the list of materia, then the list of summon materia ...
        {"MenuLists", "4C 8D BE ?? ?? ?? ?? 89 86 A0 04 00 00 89 86 A4 04 00 00 49 8B CF 33 D2 C5 F8 77 E8 ?? ?? ?? ?? 4C 8D B6 ?? ?? ?? ?? 33 D2"},
        // ... and each materia the party has goes in the one or the other, by its type.
        {"MenuSplit", "80 B8 ?? ?? ?? ?? 04 75 20 49 63 7E 08 8D 47 01 41 89 46 08 41 3B 46 0C 7E 0A 8B D7 49 8B CE E8 ?? ?? ?? ?? 49 8B 06 EB 1E 49 63 7F 08 8D 47 01 41 89 47 08 41 3B 47 0C 7E 0A 8B D7 49 8B CF E8 ?? ?? ?? ?? 49 8B 07 44 89 24 B8 48 83 C3 04"},
        // The same three in the other materia menu, the one that shows the whole party's slots.
        {"PartyMenuPress", "40 55 53 56 57 41 54 41 55 41 56 41 57 48 8B EC B8 68 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 8A 81 C8 03 00 00 48 8B F9"},
        {"PartyMenuLists", "48 8D 8F ?? ?? ?? ?? 33 D2 E8 ?? ?? ?? ?? 4C 8D AF ?? ?? ?? ?? 33 D2 49 8B CD E8 ?? ?? ?? ??"},
        {"PartyMenuSplit", "80 B8 ?? ?? ?? ?? 04 75 24 49 63 74 24 08 8D 46 01 41 89 44 24 08 41 3B 44 24 0C 7E 0A 8B D6 49 8B CC E8 ?? ?? ?? ?? 49 8B 04 24 EB 1F 49 63 75 08 8D 46 01 41 89 45 08 41 3B 45 0C 7E 0A 8B D6 49 8B CD E8 ?? ?? ?? ?? 49 8B 45 00 48 83 C3 04 44 89 34 B0 49 3B DF"},
        // The screens with tabs, where the player chooses materia by type: Materia & Equipment, and the quick materia menu
        // (UEndNewQuickMateriaMenu). Each works out its tabs when it opens: which there are, the list of each, and the summon materia
        // apart.
        {"EquipTabs", "40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 A8 B8 58 01 00 00 E8 ?? ?? ?? ?? 48 2B E0 4C 8D A1 ?? ?? ?? ?? 33 F6 41 8B 44 24 0C 48 8B F9 4C 89 65 D8 41 89 74 24 08 85 C0 0F 88 ?? ?? ?? ?? 48 8D 9F ?? ?? ?? ?? 8B 43 08 3B 43 34 0F 85 ?? ?? ?? ?? 48 8D 8F ?? ?? ?? ?? 33 D2"},
        {"QuickTabs", "40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 F8 B8 08 01 00 00 E8 ?? ?? ?? ?? 48 2B E0 4C 8D A1 ?? ?? ?? ?? 33 F6 41 8B 44 24 0C 48 8B F9 4C 89 65 C8 41 89 74 24 08 85 C0 79 08 49 8B CC E8 ?? ?? ?? ?? 48 8D 9F ?? ?? ?? ?? 8B 43 08 3B 43 34"},
        // A tab is drawn: "All" as a word, the others with a materia type's icon.
        {"EquipTabIcon", "48 8B 86 ?? ?? ?? ?? 0F B6 14 07 84 D2 75 38 48 8B 8B D0 03 00 00 48 85 C9 74 0B 48 8B 01 B2 03 FF 90 88 02 00 00 48 8B 8B E0 03 00 00 48 85 C9 0F 84 ?? ?? ?? ?? 48 8B 01 B2 01 FF 90 88 02 00 00 90 E9 ?? ?? ?? ?? 8B CA 40 B7 06 83 E9 01 74 28"},
        {"QuickTabIcon", "48 8B 86 ?? ?? ?? ?? 0F B6 14 07 84 D2 75 34 48 8B 8B D0 03 00 00 48 85 C9 74 0B 48 8B 01 B2 03 FF 90 88 02 00 00 48 8B 8B E0 03 00 00 48 85 C9 0F 84 ?? ?? ?? ?? 48 8B 01 B2 01 FF 90 88 02 00 00 EB 77 8B CA 40 B7 06 83 E9 01 74 28"},
        // Drawing a party member's slots again in Materia & Equipment: the summon slot (menu, member), the others (menu,
        // member, 0 weapon or 1 armour), and "the party member shown = members[index]" ...
        {"EquipPip", "48 89 5C 24 08 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 40 8A FA 48 8B D9 E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 40 8A D7 48 8D 4C 24 40 E8 ?? ?? ?? ?? 48 8B 54 24 40 48 85 D2 0F 84 ?? ?? ?? ?? 4C 8D 4C 24 40 C6 44 24 40 00 4C 8D 44 24 48 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 85 C0 74 7C B2 01 48 8B 8B ?? ?? ?? ?? 48 85 C9 74 63 84 D2 0F 84 ?? ?? ?? ?? 48 8B 91 ?? ?? ?? ?? 48 85 D2 74 4F 48 8B 8A ?? ?? ?? ?? 48 85 C9 74 43 48 8B 89 ?? ?? ?? ?? 48 85 C9 74 0B 8A 90 ?? ?? ?? ??"},
        {"EquipSockets", "48 89 5C 24 18 55 56 57 41 56 41 57 48 8B EC B8 80 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 F0 48 8B D9 41 8A F0 8A CA 44 8A F2 E8 ?? ?? ?? ?? 48 8B F8 48 85 C0 74 23 40 84 F6 0F 85 ?? ?? ?? ?? 44 8B 80 ?? ?? ?? ?? 48 8D 8B ?? ?? ?? ?? 48 8B 90 ?? ?? ?? ??"},
        {"EquipMember", "48 63 81 ?? ?? ?? ?? 89 91 ?? ?? ?? ?? 48 8B 89 ?? ?? ?? ?? 40 8A 34 08 48 63 C2 40 8A 3C 08 40 8A CF"},
        // ... and in the whole party's screen: the summon slot, and the end of a change that two party members are part of,
        // "SlotsOf(&row, member); Draw(menu, member, 1 weapon or 2 armour, row)".
        {"QuickPip", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 56 41 57 B8 40 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 44 8A FA 48 8B D9 E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 41 8A D7 48 8D 4C 24 20 E8 ?? ?? ?? ?? 4C 8B 74 24 28 48 8B 83 ?? ?? ?? ?? 4D 85 F6 0F 84 ?? ?? ?? ?? 48 85 C0 0F 84 ?? ?? ?? ?? 33 FF 39 B8 ?? ?? ?? ?? 0F 8E ?? ?? ?? ?? 33 F6 8B D7 48 8B C8 E8 ?? ?? ?? ?? 48 8B E8 48 85 C0 0F 84 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B 4D 10 48 8B D0"},
        {"QuickRows", "8A 57 10 48 8D 4C 24 40 48 8B 1F E8 ?? ?? ?? ?? 8A 57 10 41 B0 01 48 8B CB 4C 8B 08 E8 ?? ?? ?? ?? 8A 57 10 48 8D 4C 24 40 48 8B 1F E8 ?? ?? ?? ?? 8A 57 10 41 B0 02 48 8B CB 4C 8B 08 E8 ?? ?? ?? ?? 8A 57 11 48 8D 4C 24 40 48 8B 1F E8 ?? ?? ?? ?? 8A 57 11 41 B0 01 48 8B CB 4C 8B 08 E8 ?? ?? ?? ??"},
        // In "put this materia in that slot" (party member, slot, materia or -1), for a weapon and for armour.
        {"WeaponSet", "83 FB FF 0F 95 C1 FE C9 80 E1 02 88 4C 24 20 48 8D 4C 24 20 E8 ?? ?? ?? ?? 48 8D 4C 24 20 40 88 74 24 21 E8 ?? ?? ?? ??"},
        {"ArmourSet", "B9 03 00 00 00 83 FB FF 8D 41 FE 0F 45 C8 88 4C 24 20 48 8D 4C 24 20 E8 ?? ?? ?? ?? 48 8D 4C 24 20 40 88 74 24 21 E8 ?? ?? ?? ??"},
        // A change of slots, worked out on a copy: "work out the party's stats from it", just before it is made.
        {"SocketsRefresh", "48 89 5C 24 08 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B F9 32 DB 8A D3 48 8B CF E8 ?? ?? ?? ?? 48 8B D0 48 8B CF E8 ?? ?? ?? ?? FE C3 80 FB 0F 72 E4 48 8B 5C 24 30 48 83 C4 20 5F C3"},
        // In making it: the copy goes to each party member's record (weapon and armour slots; see Sockets).
        {"SocketsCommit", "4C 8D 8F 88 00 00 00 41 BA 0F 00 00 00 48 83 EF 80 41 BB C0 00 00 00 41 8A 51 98 80 FA 10 74 49 44 8A C6 C5 F8 77 E8 ?? ?? ?? ?? 4C 8B C0 48 85 C0 74 36 48 8B CF E8 ?? ?? ?? ?? 84 C0 74 0E C4 C1 7C 10 01 C4 C1 7C 11 80 ?? ?? ?? ?? 49 8D 49 A8 C5 F8 77 E8 ?? ?? ?? ?? 84 C0 74 0C C4 C1 7C 10 41 B0 C4 C1 7C 11 40 ??"},
        // Puts a materia in a party member's summon slot (party manager, member, materia).
        {"SummonEquip", "48 89 5C 24 20 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 30 FF FF FF B8 D0 01 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 C8 00 00 00 45 33 ED"},
        // Empties a party member's summon slot (member).
        {"SummonRemove", "B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 8A D1 E8 ?? ?? ?? ?? 48 85 C0 74 08 48 8B C8 E8 ?? ?? ?? ?? 48 83 C4 28"},
        // What a materia does at its level: "type = types[level - 1](materia)" ...
        {"MateriaEffect", "4C 8D 35 ?? ?? ?? ?? 48 8D 35 ?? ?? ?? ?? 48 63 DF 48 8D 4C 24 28 49 8B 84 DE ?? ?? ?? ?? FF D0 0F B6 D0 44 8B C0"},
        // ... and for a summon: "command = names[2 * (level - 1)](materia); that level; value = values[...](materia)".
        {"MateriaSummon", "48 03 DB 48 8B 04 DE 48 85 C0 0F 84 ?? ?? ?? ?? 48 8D 55 88 48 8D 4C 24 28 FF D0 48 8B 45 88 49 89 45 ?? 49 8B 84 DE ?? ?? ?? ?? 45 89 BD ?? ?? ?? ?? 48 85 C0 0F 84 ?? ?? ?? ?? 48 8D 4C 24 28 FF D0 C5 FA 2C C0 41 89 85 ?? ?? ?? ??"},
        // A summon is called: "level = 1; if (the member's materia gives this command) { own level += its value; level =
        // its level }", and a little further on "StartSummon(manager, summon, character, level, name, own level)".
        {"SummonLevel", "49 8B CE C7 44 24 54 01 00 00 00 E8 ?? ?? ?? ?? 8A C8 E8 ?? ?? ?? ?? 48 85 C0 74 1A 48 39 78 ?? 75 14 03 98 ?? ?? ?? ?? 8B 88 ?? ?? ?? ?? 89 5C 24 78 89 4C 24 54"},
    };
    enum SlotIndex { MenuPress, MenuLists, MenuSplit, PartyMenuPress, PartyMenuLists, PartyMenuSplit, EquipTabs, QuickTabs,
                     EquipTabIcon, QuickTabIcon,
                     EquipPip, EquipSockets, EquipMember, QuickPip, QuickRows, WeaponSet, ArmourSet,
                     SocketsRefresh, SocketsCommit, SummonEquip, SummonRemove, MateriaEffect, MateriaSummon, SummonLevel, SlotCount };
    static_assert(std::size(SlotPatterns) == SlotCount);

    // In MenuPress and PartyMenuPress: "Sort(menu, order, &its list of materia)".
    constexpr const char* MenuPressList = "4C 8D B3 ?? ?? ?? ?? 4D 8B C6 48 8B CB E8 ?? ?? ?? ??";
    constexpr const char* PartyMenuPressList = "4C 8D 87 ?? ?? ?? ?? 48 8B CF E8 ?? ?? ?? ??";
    // Makes room in a list of 32-bit numbers (list, how many it had).
    constexpr const char* GrowShape = "48 89 5C 24 08 48 89 74 24 10 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 63 79 08 48 8B D9 33 F6";
    // In EquipTabs: "find the list of tab 4" (lists, out index, tab) and "add it" (lists, out index, {&tab, &its list}).
    constexpr const char* TabFindCall = "41 B0 04 48 8D 55 B0 48 8B CB E8 ?? ?? ?? ?? 83 38 FF";
    constexpr const char* TabAddCall = "C6 85 A0 00 00 00 04 48 8B CB 44 89 30 48 8D 85 A0 00 00 00 48 89 45 00 48 8D 44 24 68 48 89 45 08 E8 ?? ?? ?? ??";
    constexpr const char* TabFindShape = "8B 41 08 4C 8B D2 45 0F B6 D8 3B 41 34 74 39 4C 8B 49 40 48 8D 41 38 48 63 51 48 4D 85 C9 4C 0F 44 C8 48 FF CA 49 23 D3 41 8B 04 91 83 F8 FF 74 17 4C 8B 01 48 63 D0 48 C1 E2 05 46 38 1C 02";
    constexpr const char* TabAddShape = "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 41 56 B8 40 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B FA 4D 8B F0 48 8D 54 24 30 48 8B F1 E8 ?? ?? ?? ?? 48 8B 5C 24 38 48 85 DB 74 1D 49 8B 06 48 8D 4B 08 4D 8B 46 08 44 8A 08 44 88 0B E8 ?? ?? ?? ?? C7 43 18 FF FF FF FF";
    // Its end: "make room in the row of tabs", then the same for the list of summon materia.
    constexpr const char* TabRowGrowCall = "49 8B CC E8 ?? ?? ?? ?? E9 ?? ?? ?? ?? 8B D7 49 8B CC E8 ?? ?? ?? ??";
    constexpr const char* TabRowGrowShape = "48 89 5C 24 08 48 89 74 24 10 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 63 79 08 8D 50 E4 33 F6";
    constexpr const char* QuickTabsSummons = "48 8D 8F ?? ?? ?? ?? 33 D2 48 89 4D 50 E8 ?? ?? ?? ??";
    // The icons by tab, at the end of EquipTabIcon and QuickTabIcon: 6, else 5, 3, 2, 1, 0 for tabs 5, 4, 3, 2, 1.
    constexpr const char* TabIcons = "40 B7 05 EB 12 40 B7 03 EB 0D 40 B7 02 EB 08 40 B7 01 EB 03 40 32 FF";
    // What QuickRows draws with. It also notes the party member in the menu.
    constexpr const char* QuickRowShape = "48 89 5C 24 18 48 89 74 24 20 57 41 54 41 55 41 56 41 57 B8 E0 19 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 ?? ?? ?? ?? 41 83 CD FF 0F B6 FA 45 33 E4 40 88 7C 24 30 49 8B D9 48 8B F1 4D 85 C9 0F 84 ?? ?? ?? ?? 41 80 F8 01 0F 85 ?? ?? ?? ??";
    constexpr const char* QuickRowNotes = "40 38 BE ?? ?? ?? ?? 74 07 40 88 BE ?? ?? ?? ??";
    constexpr uint32_t TabListSize = 32, TabListAt = 8;  // a tab's entry among the lists, and its list in it
    // WeaponSet and ArmourSet start like this, SlotSetEntry bytes before their patterns' places.
    constexpr const char* SlotSetShape = "48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 55 48 8D A8 ?? ?? ?? ?? B8 60 0C 00 00 E8 ?? ?? ?? ?? 48 2B E0";
    constexpr uint32_t SlotSetEntry = 0x57;
    // The materia in a party member's summon slot, as its table row's name (out, member). OwnSummon starts with it.
    constexpr const char* OwnMateriaShape = "48 89 5C 24 08 57 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 05 ?? ?? ?? ?? 48 8B D9 0F B6 FA 48 85 C0 0F 84 ?? ?? ?? ?? 48 83 B8 ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? E8 ?? ?? ?? ?? 40 80 FF 0F 73 4F 3C 04 73 4B 0F B6 C8 48 6B D1 0F 48 8D 0D ?? ?? ?? ?? 48 03 D7 48 C1 E2 08 48 03 D1 74 31 8B 92 ?? ?? ?? ?? 83 FA FF 74 26 44 8A C0 E8 ?? ?? ?? ?? 48 85 C0 74 19 8B 50 04 48 8B CB E8 ?? ?? ?? ??";
    // The rest of OwnSummon: that materia's table row, and the summon it names.
    constexpr const char* OwnSummonRest = "48 8D 4C 24 58 E8 ?? ?? ?? ?? 48 8B 54 24 58 4C 8D 4C 24 50 4C 8D 44 24 20 C6 44 24 50 00 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 85 C0 74 22 80 B8 ?? ?? ?? ?? 04 75 19 48 8B 80 ?? ?? ?? ?? 89 03";
    // In SummonLevel's function: "if (!StartSummon(...))".
    constexpr const char* StartSummonCall = "48 8B CB E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 45 33 C9";
    constexpr const char* StartSummonShape = "48 89 5C 24 08 48 89 74 24 10 55 57 41 54 41 56 41 57 48 8D 6C 24 D9 B8 B0 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 3D ?? ?? ?? ?? 45 33 E4 45 8B F9";
    // Each entry of the names and values tables: "if (the row's list has more than <index>) ...".
    constexpr const char* TableEntryShape = "48 8B 49 08 83 79 ?? ?? 7F";
    constexpr int MateriaLevels = 5;                     // the tables have two entries for each
    constexpr uint8_t MateriaSets = 4, SummonMateria = 4;
    // A materia's record (32 bytes): its table key, level and owner (a party member, or 0x10 for nobody).
    constexpr uint32_t MateriaKey = 4, MateriaLevel = 0x10, MateriaOwner = 0x11;

    struct SlotFound
    {
        uintptr_t press[2]{};                            // the two menus
        uint32_t all[2]{}, summons[2]{};                 // and their lists: other materia, summon materia
        uintptr_t tabs[2]{};                             // the two screens with tabs
        uint32_t tabRow[2]{}, tabLists[2]{}, tabSummons[2]{};   // their tabs, each tab's list, the summon materia
        uintptr_t tabIcon[2]{};                          // the byte that says which icon the unused tab has
        uintptr_t tabFind = 0, tabAdd = 0, tabRowGrow = 0;
        uintptr_t pip[2]{};                              // they draw a party member's summon slot again
        uintptr_t sockets = 0;                           // and the others: in the first screen,
        uintptr_t row = 0, weaponRow = 0, armourRow = 0; // and in the second
        uint32_t shown = 0, members0 = 0, noted = 0;     // the party member shown: an index, the list; the one noted
        uintptr_t grow = 0;
        uintptr_t weaponSet = 0, armourSet = 0, refresh = 0, equip = 0, remove = 0;
        uintptr_t setOf = 0, members = 0, recordOf = 0, keyName = 0, materiaRow = 0, materiaTable = 0;
        uint32_t slot = 0, weapon = 0, armour = 0;       // a party member's record: the summon slot and the others
        uint32_t type = 0, spec = 0;                     // a materia's table row
        uintptr_t names = 0, values = 0;
        uintptr_t start = 0, memberOf = 0, slotOf = 0;   // slotOf: what the game keeps of a member's summon materia
        uint32_t slotCommand = 0, slotLevel = 0, slotValue = 0;
    };

    // Is there a call of `to` in [from, from + span)?
    inline bool CallsTo(uintptr_t from, size_t span, uintptr_t to)
    {
        for (uintptr_t p = from; p < from + span; ++p)
            if (U8(p) == 0xE8 && Rel32(p, 1, 5) == to) return true;
        return false;
    }

    inline std::string ResolveSlots(uintptr_t base, const SwapFound& swap, SlotFound& f)
    {
        uintptr_t at[SlotCount]{};
        for (int i = 0; i < SlotCount; ++i) {
            int count = 0;
            at[i] = FindGuarded(base, SlotPatterns[i].pattern, &count);
            if (!at[i]) return std::string("pattern ") + SlotPatterns[i].name + " (" + std::to_string(count) + " matches)";
        }

        f.press[0] = at[MenuPress];
        f.press[1] = at[PartyMenuPress];
        f.all[0] = U32(at[MenuLists] + 3);
        f.summons[0] = U32(at[MenuLists] + 35);
        f.all[1] = U32(at[PartyMenuLists] + 17);
        f.summons[1] = U32(at[PartyMenuLists] + 3);
        const uintptr_t sorts[2] = {Scan::FirstIn(f.press[0], 0x200, MenuPressList), Scan::FirstIn(f.press[1], 0x500, PartyMenuPressList)};
        for (int i = 0; i < 2; ++i)
            if (!sorts[i] || U32(sorts[i] + 3) != f.all[i] || f.all[i] == f.summons[i] || f.all[i] > 0x1000 || f.summons[i] > 0x1000)
                return "a materia menu keeps its lists in other fields";
        f.grow = Rel32(at[MenuSplit] + 31, 1, 5);
        if (Rel32(at[MenuSplit] + 63, 1, 5) != f.grow || Rel32(at[PartyMenuSplit] + 34, 1, 5) != f.grow ||
            Rel32(at[PartyMenuSplit] + 67, 1, 5) != f.grow || !Scan::At(f.grow, GrowShape))
            return "the materia menus' lists grow another way";

        for (int i = 0; i < 2; ++i) {
            const uintptr_t t = f.tabs[i] = at[EquipTabs + i], icon = at[EquipTabIcon + i], icons = Scan::FirstIn(icon, 0xA0, TabIcons);
            f.tabRow[i] = U32(t + 34);
            f.tabLists[i] = U32(t + (i ? 72 : 68));
            const uintptr_t summons = i ? Scan::FirstIn(t, 0x100, QuickTabsSummons) : t + 84;
            f.tabSummons[i] = summons ? U32(summons + 3) : 0;
            if (!icons || U32(icon + 3) != f.tabRow[i] || f.tabLists[i] != f.tabRow[i] + 16 || f.tabSummons[i] <= f.tabLists[i] ||
                f.tabSummons[i] > 0x1000)
                return "a materia screen keeps its tabs in other fields";
            f.tabIcon[i] = icons + 2;
        }
        const uintptr_t find = Scan::FirstIn(f.tabs[0], 0x600, TabFindCall), add = Scan::FirstIn(f.tabs[0], 0x600, TabAddCall),
                        rowGrow = Scan::FirstIn(f.tabs[0], 0x600, TabRowGrowCall);
        f.tabFind = find ? Rel32(find + 10, 1, 5) : 0;
        f.tabAdd = add ? Rel32(add + 33, 1, 5) : 0;
        f.tabRowGrow = rowGrow ? Rel32(rowGrow + 3, 1, 5) : 0;
        if (!f.tabFind || !f.tabAdd || !f.tabRowGrow || !Scan::At(f.tabFind, TabFindShape) || !Scan::At(f.tabAdd, TabAddShape) ||
            !Scan::At(f.tabRowGrow, TabRowGrowShape) || Rel32(rowGrow + 18, 1, 5) != f.grow)
            return "the materia screens' tabs are made another way";

        f.pip[0] = at[EquipPip];
        f.pip[1] = at[QuickPip];
        f.sockets = at[EquipSockets];
        f.shown = U32(at[EquipMember] + 3);
        f.members0 = U32(at[EquipMember] + 16);
        const uintptr_t rows = at[QuickRows];
        f.weaponRow = Rel32(rows + 11, 1, 5);
        f.row = Rel32(rows + 28, 1, 5);
        f.armourRow = Rel32(rows + 44, 1, 5);
        const uintptr_t notes = Scan::At(f.row, QuickRowShape) ? Scan::FirstIn(f.row, 0x400, QuickRowNotes) : 0;
        f.noted = notes ? U32(notes + 3) : 0;
        if (!notes || U32(notes + 12) != f.noted || U32(at[EquipMember] + 9) != f.shown || Rel32(rows + 61, 1, 5) != f.row ||
            f.shown > 0x1000 || f.members0 > 0x1000 || f.noted > 0x1000)
            return "the materia screens draw their slots another way";

        f.weaponSet = at[WeaponSet] - SlotSetEntry;
        f.armourSet = at[ArmourSet] - SlotSetEntry;
        f.refresh = at[SocketsRefresh];
        if (!Scan::At(f.weaponSet, SlotSetShape) || !Scan::At(f.armourSet, SlotSetShape) ||
            !CallsTo(at[WeaponSet], 0x80, f.refresh) || !CallsTo(at[ArmourSet], 0x80, f.refresh))
            return "a slot is filled another way";
        f.weapon = U32(at[SocketsCommit] + 73);
        f.armour = U8(at[SocketsCommit] + 104);
        f.equip = at[SummonEquip];
        f.remove = at[SummonRemove];

        if (!Scan::At(swap.ownSummon + 18, OwnSummonRest)) return "OwnSummon is not as expected";
        const uintptr_t own = Rel32(swap.ownSummon + 23, 1, 5), rest = swap.ownSummon + 18;
        if (!Scan::At(own, OwnMateriaShape)) return "OwnMateria is not as expected";
        f.setOf = Rel32(own + 55, 1, 5);
        f.members = Rel32(own + 77, 3, 7);
        f.slot = U32(own + 98);
        f.recordOf = Rel32(own + 110, 1, 5);
        f.keyName = Rel32(own + 126, 1, 5);
        f.materiaTable = Rel32(rest + 30, 3, 7);
        f.materiaRow = Rel32(rest + 37, 1, 5);
        f.type = U32(rest + 49);
        f.spec = U32(rest + 59);
        if (f.type != U32(at[MenuSplit] + 2) || f.type != U32(at[PartyMenuSplit] + 2)) return "a materia's type is in another field";
        for (const uint32_t v : {f.slot, f.weapon, f.armour})
            if (v < 4 || v > 0x100 - 4 || v % 4) return "a party member's slots are in other fields";

        if (Rel32(at[MateriaEffect], 3, 7) != base || at[MateriaSummon] - at[MateriaEffect] > 0x800) return "a materia's effect is found another way";
        f.names = Rel32(at[MateriaEffect] + 7, 3, 7);
        f.values = base + U32(at[MateriaSummon] + 39);
        if (f.values != f.names + 2 * MateriaLevels * 8 || U32(at[MateriaEffect] + 26) != f.values + 2 * MateriaLevels * 8 - base)
            return "a materia's levels are not as expected";

        const uintptr_t level = at[SummonLevel], call = Scan::FirstIn(level, 0xC0, StartSummonCall);
        f.memberOf = Rel32(level + 11, 1, 5);
        f.slotOf = Rel32(level + 18, 1, 5);
        f.slotCommand = U8(level + 31);
        f.slotValue = U32(level + 36);
        f.slotLevel = U32(level + 42);
        if (f.slotCommand != U8(at[MateriaSummon] + 34) || f.slotLevel != U32(at[MateriaSummon] + 46) ||
            f.slotValue != U32(at[MateriaSummon] + 73))
            return "a summon's level is kept in other fields";
        f.start = call ? Rel32(call + 3, 1, 5) : 0;
        if (!Scan::At(f.start, StartSummonShape)) return "StartSummon is not as expected";
        return "";
    }

    inline std::string Describe(uintptr_t base, const SlotFound& f)
    {
        char b[1200];
        auto r = [&](uintptr_t va) { return (unsigned long long)(va ? va - base : 0); };
        std::snprintf(b, sizeof(b), "materia menus +0x%llx (lists +0x%x, +0x%x) and +0x%llx (+0x%x, +0x%x), with tabs +0x%llx "
                                    "(+0x%x, +0x%x, +0x%x, icon +0x%llx) and +0x%llx (+0x%x, +0x%x, +0x%x, icon +0x%llx), drawn by "
                                    "+0x%llx, +0x%llx (+0x%x, +0x%x) and +0x%llx, +0x%llx (+0x%llx, +0x%llx, +0x%x), TabFind "
                                    "+0x%llx, TabAdd +0x%llx, TabRowGrow +0x%llx, Grow +0x%llx, WeaponSet "
                                    "+0x%llx, ArmourSet +0x%llx, Refresh +0x%llx, Equip +0x%llx, Remove +0x%llx, SetOf +0x%llx, members "
                                    "+0x%llx (+0x%x, +0x%x, +0x%x), RecordOf +0x%llx, KeyName +0x%llx, MateriaRow +0x%llx, names +0x%llx, "
                                    "Start +0x%llx, MemberOf +0x%llx, SlotOf +0x%llx",
                      r(f.press[0]), f.all[0], f.summons[0], r(f.press[1]), f.all[1], f.summons[1],
                      r(f.tabs[0]), f.tabRow[0], f.tabLists[0], f.tabSummons[0], r(f.tabIcon[0]), r(f.tabs[1]), f.tabRow[1],
                      f.tabLists[1], f.tabSummons[1], r(f.tabIcon[1]),
                      r(f.pip[0]), r(f.sockets), f.shown, f.members0, r(f.pip[1]), r(f.row), r(f.weaponRow), r(f.armourRow), f.noted,
                      r(f.tabFind), r(f.tabAdd), r(f.tabRowGrow), r(f.grow), r(f.weaponSet),
                      r(f.armourSet), r(f.refresh), r(f.equip), r(f.remove), r(f.setOf), r(f.members), f.slot, f.weapon, f.armour,
                      r(f.recordOf), r(f.keyName), r(f.materiaRow), r(f.names), r(f.start), r(f.memberOf), r(f.slotOf));
        return b;
    }
}
