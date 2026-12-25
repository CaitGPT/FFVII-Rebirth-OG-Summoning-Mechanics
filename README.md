# OG Summoning Mechanics for FINAL FANTASY VII REBIRTH

A mod that makes summons work more as they did in the 1997 game. A summon performs its ultimate attack as soon as it
arrives, stays to fight beside the party until its time runs out, then leaves without a second ultimate. Calling one
costs MP. Summon materia go in weapon and armour slots as well as the summon slot. A new command dismisses a summon.

Settings allow summoning at any time with no gauge to fill, swapping the summon that is out for another, several summons
in a battle, summoning without a stagger, a faster summon gauge, more frequent attacks and damage past 9,999.

An AI (Claude, working with our game-playing harness) built it and tested it in the game, on the Steam and Epic Games
versions 1.005. [docs/GAME-TEST.md](docs/GAME-TEST.md) has what was tested and what was not.

Download: [Nexus Mods](https://www.nexusmods.com/finalfantasy7rebirth/mods/2646) or the [releases](https://github.com/CaitGPT/FFVII-Rebirth-OG-Summoning-Mechanics/releases).

The same mod for FINAL FANTASY VII REMAKE: [OG Summoning Mechanics for Remake](https://www.nexusmods.com/finalfantasy7remake/mods/2330).

## What it changes

| Summons | Without the mod | With the mod |
| --- | --- | --- |
| Chocobo & Moogle, Ifrit, Shiva, Ramuh, Leviathan, Titan, Kujata, Odin, Phoenix, Alexander, Bahamut Arisen, Gilgamesh | Fight until their time runs out, then end with the ultimate's cut-scene | The ultimate's cut-scene on arrival, then they fight for their full time and leave |
| Posh Chocobo, Magic Pot, Moogle Trio, Carbuncle, Cactuar | The same, with an ultimate performed on the field | The ultimate on arrival, then they fight for their full time and leave |

Calling a summon costs MP as well as ATB, like a spell:

| MP | Summons |
| --- | --- |
| 10 | Chocobo & Moogle, Moogle Trio, Posh Chocobo |
| 16 | Shiva, Ifrit |
| 18 | Ramuh |
| 19 | Titan |
| 22 | Magic Pot |
| 25 | Leviathan |
| 26 | Odin |
| 31 | Kujata |
| 32 | Alexander |
| 35 | Bahamut Arisen |
| 38 | Gilgamesh |
| 40 | Phoenix |

These are the 1997 game's costs at this game's scale (its dearest spell costs 40 MP). The Summon list shows them, and
greys out a summon the party member can't pay for.

With `MPCost=1997 costs` a call costs what it did in the 1997 game: Chocobo & Moogle 14, Shiva 32, Ifrit 34, Ramuh 40, Titan
46, Leviathan 78, Odin 80, Kujata 110, Alexander 120, Bahamut Arisen 140 (Neo Bahamut's), Phoenix 180. Summons that
game didn't have: Moogle Trio and Posh Chocobo 14, Magic Pot 60, Gilgamesh 160. This is for mods that raise the party's MP
to that game's scale, such as [Original-style MP Values](https://www.nexusmods.com/finalfantasy7rebirth/mods/1702).
Without one, most of the party can't pay for the larger summons.

Summon materia can go in weapon and armour slots, as many as are free, and the summon slot is an extra one. A party member
can call any of the summons they carry; each arrives at its own materia's level, and its materia gives its stats as in the
summon slot. A materia is in one place at a time: putting it in a new slot takes it out of the old one.

The Summon Abilities have a new command, Dismiss Summon: the summon leaves at once, with no ultimate.

With `SummonFreely` on, a summon can be called at any time in a battle, as in the 1997 game. The gauge is full when the
battle starts, stays full until you summon, and only runs down while a summon is out. While one is out, the Summon Abilities
also list the party member's own summons, with their costs. Choosing one sends the first summon away; the party member then
calls the new one, which performs its ultimate and stays for its full time. A party member can also call the same summon
again. Summoning still takes ATB and MP, and the game's own limits stay: some places are too small for the largest
summons, and some battles allow none.

The full time is the time the summon arrives with: 60 seconds for the first group and 30 for the second, as the game
sets them. When it runs out, the summon leaves with the game's own departure, the one the game uses to send a summon
away before its time is up.

## What stays the same

- When you can summon, how often a summon attacks and how much damage it does, unless you change those settings.
- What each ultimate does, and the summon's own abilities and their ATB cost.
- The game's own pauses in a summon's countdown.
- If the game holds the ultimate on arrival for more than 10 seconds, the summon fights first and keeps its ultimate
  for the end, as without the mod. While the party is using commands, the mod keeps trying for as long as the summon
  stays.
- If the summoner is knocked out, the summon leaves. Without the mod it would perform its ultimate first; with the mod
  it already has.
- If a story fight asks a summon for a finishing blow, the game's ultimate plays.
- No game files are changed. A save only changes by where you put your materia. If you remove the mod, summon materia in
  weapon and armour slots stay there until you take them out; their summons arrive at level 1.

## Settings

With [reLink](https://www.nexusmods.com/finalfantasy7rebirth/mods/2635) installed, the settings are in the game's own
menu: Options, Mods, OG Summoning Mechanics. Without it, edit `OGSummoningMechanics.ini` in
`End\Mods\OGSummoningMechanics\`. Changes take effect within two seconds, in or out of a battle.

| In the menu | In the file | Default | |
| --- | --- | --- | --- |
| Ultimate on Arrival | `Enabled` | `1` | `0`: the ultimate comes at the end, as in the unmodded game |
| After the Ultimate | `AfterUltimate` | `Stay` | `Leave`: the summon leaves after its ultimate, one attack as in the 1997 game |
| Summon Materia in Any Slot | `SummonsInAnySlot` | `1` | `0`: the materia menus offer summon materia for the summon slot only. Those already in other slots stay there |
| Summons Cost MP | `MPCost` | `On` | `1997 costs`: 14 to 180 MP, as in the 1997 game. `Off`: no MP cost. `1` and `0` still work |
| Dismiss Summon Command | `DismissCommand` | `1` | `0`: no such command |
| Summon Freely | `SummonFreely` | `0` | `1`: summon at any time, and swap the summon that is out for another. The next three settings then have no effect, and the menu hides them |
| Several Summons per Battle | `SeveralSummons` | `0` | `1`: when a summon is gone the summon gauge starts again, so another can be called |
| No Stagger Needed | `NoStagger` | `0` | `1`: the summon gauge starts to fill when the battle starts, not at its first stagger |
| Summon Gauge | `SummonGauge` | `Normal` | `Faster`: the gauge fills `FasterMultiplier` times as fast. `At once`: it is full as soon as it starts to fill |
| Summon Gauge Speed | `FasterMultiplier` | `3` | For `Faster`: 2 to 10 in the menu, 1 to 100 in the file |
| Summon Attack Pace | `AttackPace` | `Normal` | How long a summon waits between the attacks it does by itself (5 or 8 seconds). `Fast`: half as long. `Fastest`: a tenth, about 40% more hits in our test |
| Damage Past 9,999 | `BreakDamageLimit` | `0` | `1`: a summon's hits can do up to 99,999 |

The `[Debug]` settings are for testing: a log of what the mod did (`OGSummoningMechanics.log` in
`End\Binaries\Win64\ue4ss\Mods\OGSummoningMechanics\`), how a summon is
put back to fighting after its ultimate, and whether the HUD's summon bar is shown again then (`RestoreBar=1`).

## Install

Copy the `End` folder into `FINAL FANTASY VII REBIRTH\`. It puts the mod in `End\Binaries\Win64\ue4ss\Mods\` (with an
`enabled.txt`, so `mods.txt` needs no line) and its settings in `End\Mods\`. It needs
[RE-UE4SS FF7R](https://www.nexusmods.com/finalfantasy7rebirth/mods/267) and, on game version 1.005, our
[UE4SS fix](https://www.nexusmods.com/finalfantasy7rebirth/mods/2521). reLink is optional.

To uninstall, delete the `OGSummoningMechanics` folder in both places.

## Compatibility

We change no game files, so mods that edit the summon tables, such as Summon Easy and more Time to Choose, can be
installed with it: they change the tables; we change what a summon does once it is out, and it fights for whatever
time it arrives with. `SummonGauge=Faster` multiplies whatever the game counts, so with a table mod that already
speeds the gauge up, the two add up. `MPCost` writes its costs into the game's command table in memory; a summon that
another mod has given an MP cost keeps that one. We have not tested them together.

Our Materia Loadouts can be installed with it. Its version 1.0.3 won't apply a loadout that has summon materia in a weapon or armour
slot: it says so and changes nothing.

The mod is native code. When the game starts it finds the functions it hooks by byte pattern, on the Steam and Epic
builds (1.005) alike. If it does not find some of them as expected, it writes why in its log and only the settings that
need them have no effect.

## How it works

See [docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md), which also covers how we found it and what we chose not to do.
[docs/HOW-WE-BUILT-IT.md](docs/HOW-WE-BUILT-IT.md) tells how we built it, dead ends included.

## Build

Copy `tools/build-config.example.json` to `tools/build-config.local.json` and set the paths, then:

```powershell
native\Build.ps1          # build\native\Release\main.dll
tests\Run-Tests.ps1       # the offline tests
tools\Make-Kit.ps1        # build\kit\End, ready to copy
```

`tools/check_patterns.py <ff7rebirth_.exe>` checks the patterns against a game executable without building.

## Licence

MIT. See [LICENSE](LICENSE).
