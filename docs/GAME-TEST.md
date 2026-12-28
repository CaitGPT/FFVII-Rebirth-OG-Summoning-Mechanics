# Tests in the game

The mod was tested in the running game, version 1.005, through our harness, which plays with real button presses. A test
passed only when the screen showed the result. The mod's log and the game's own numbers (MP, damage, position) were
compared with it. The Steam copy ran only this mod, the harness's reader, our UE4SS fix, reLink and Simulator Upgrade, whose Custom Training
gives a fight against a chosen opponent. The Epic copy also ran our other mods.

## Results (2026-12-20 to 23)

| What | Steam | Epic |
| --- | --- | --- |
| Ultimate on arrival, then 60 seconds of fighting, then the summon leaves with no second ultimate | Titan, Odin, Leviathan, Gilgamesh, Alexander, Ifrit, Kujata, Shiva, Ramuh | Kujata, Leviathan |
| The same for the summons with their ultimate on the field, 30 seconds of fighting | Posh Chocobo, Magic Pot, Moogle Trio (1.0.1) | not tried |
| Walking after the ultimate (1.1.0), measured against the unmodded game; Odin and Ifrit also against a fast enemy with 84,000 HP. Alexander never walks, unmodded either | Odin, Gilgamesh, Ifrit, Leviathan, Alexander; Bahamut Arisen, Titan, Kujata, Phoenix, Shiva (1.1.1) | Odin, Ifrit (1.1.1) |
| `MPCost=1997 costs` (1.1.0) with Original-style MP Values and Spell Costs: shown, paid once and kept, grey when too dear, switched during a fight | Pass | not tried |
| The next round of a simulator course (Legendary Bout, `COL30_EXTRA_07`) after a summon in the round before (1.1.1): the gauge is full and the summon comes. In 1.1.0 the gauge never started | Pass | Pass |
| Swapping (1.1.1): the summon that is out leaves at once, the next is called 1.1 to 1.6 seconds after it is chosen | Odin, Gilgamesh, Leviathan, Ifrit | Odin, Gilgamesh, Leviathan, Posh Chocobo, Chocobo & Moogle |
| Ultimate held on arrival (1.1.2): Barret and Tifa were ordered to use abilities as the summon arrived, and a test build waited 2 seconds before it tried the ultimate. The game then held it for 1.2 seconds, with the limit set to 0.2, and it started in the first gap. The build before gave up | Kujata, Bahamut Arisen | not tried |
| Ultimate held for longer (1.1.3), with REBIRTH AI in the party's hands and a test build that pretends the game holds it. 1.1.2: an empty bar and a summon that stands still for as long. 1.1.3: 20 seconds, the bar runs, Summon Abilities can be ordered, the ultimate starts when the hold ends, then the full 60 seconds; for ever: it leaves 15 seconds after its time ran out, and another can be called. In play, two limit breaks in a row held it for 7.3 seconds | Ramuh | not tried |
| Leviathan carries out both its abilities when ordered (two ATB bars) | Pass | not tried |
| They take orders after the ultimate, and can be dismissed | Pass (1.0.1); swapped with Posh Chocobo only | not tried |
| The summon is visible and on the ground after its ultimate (the cut-scene leaves some of them up to 33 m in the air) | Pass | Pass |
| Summon materia in weapon and armour slots, from both materia screens, with the pad and the keyboard; the summon tab; summons in the All list | Pass | Pass (one screen, pad) |
| A materia moves out of its old slot, also from another party member, and the old slot is drawn empty | Pass | Pass |
| Each summon arrives at its own materia's level | Pass | Pass |
| MP cost: shown, taken once, and kept | Pass | Pass |
| Too little MP: the summon is grey, its cost red, and it can't be chosen | Pass | not tried |
| Dismiss Summon | Pass | Pass |
| Summon Freely, and swapping the summon that is out | Pass | Pass |
| Summon Freely: choosing the summon that is already out. It leaves, comes back about 16 seconds after the choice, does its ultimate again and stays its full time; ATB and MP are paid again | not tried | Leviathan |
| The release zip with its default settings: no Summon command before the first stagger, then one summon a fight | Pass (the same settings, before the release build) | Pass |
| `SeveralSummons`, `NoStagger` and `SummonGauge=Faster` without Summon Freely | Pass | not tried |
| `AttackPace`: Ifrit, the same opponent, 60 seconds | Normal 15 hits, 3,918 damage; Fastest 21 hits, 5,497 | not tried |
| `BreakDamageLimit` | A hit of 18,618 on the screen; with it off, 13,381 was cut to 9,999 | not tried |
| `Enabled`, `MPCost`, `DismissCommand` and `SummonsInAnySlot` off | As in the unmodded game | not tried |
| A battle in the open world (Junon, two Whymzeletts) | Pass | not tried |
| The game's save and load with summon materia in weapon slots | Pass | not tried |
| The mod removed with summon materia still in weapon slots | The save loads, and the materia come out normally | not tried |
| Settings page with reLink 2.0.3 | Pass | reLink not installed |

**Cost.** 0.03 to 0.1 ms of game time a second in the field and in menus, 0.2 to 0.8 ms a second in a fight. The longest single
frame was 8.6 ms, once, as an ultimate ended.

**Materia Loadouts 1.0.3** runs beside the mod. It saves a loadout with a summon materia in a weapon or armour slot, but
won't apply it: "Ifrit Materia can't go in that slot. Nothing was changed."

## Chocobo & Moogle, and the Abilities list (1.1.3, Steam, 2026-12-24)

- Chocobo & Moogle: ultimate on arrival, about a second after it (3 of 3 against an enemy that was standing), then a minute of fighting; the Moogle sits on the chocobo after the ultimate; Chocobo Kick, ordered twice, was carried out; it left on time.
- One call had no ultimate: the target, a passive training enemy, lay knocked down the whole time. The game starts no ultimate on such a target (reason 14), and the mod waits. A normal enemy gets up.
- Summon materia in weapon and armor slots add nothing to the Abilities list: all 21 rows read.

## 1.2.0, without UE4SS (2026-12-25 to 28)

The fights in the first table ran with UE4SS 3.0.1 installed beside the mod.

| What | Steam | Epic, with our other mods |
| --- | --- | --- |
| Start with 1.1.3 still installed: it is switched off, the notice asks for a second start | Pass | not tried |
| Start without UE4SS, to the title: every function found, the mod ready | Pass | not tried |
| Ultimate on arrival, then the summon stays, seen on the screen, with its rider seated | Odin, Chocobo & Moogle | Odin, Chocobo & Moogle |
| Swap | Pass (1.2 seconds) | Pass (1.0 second) |
| MP cost taken once; Dismiss Summon | Pass | MP only |
| Summon materia into and out of a weapon slot, through the summon tab | Pass | not tried |
| Summon Freely switched on while the game runs | Pass | not tried |
| Settings page with reLink 2.0.3: 11 settings; a change reaches the mod within 2 seconds | Pass | not tried |

Cost on Epic: up to 0.63 ms a second, longest frame 3.53 ms. On Steam the longest frame was 1.18 ms.

One fault found and fixed: the summon could not be seen after its ultimate (see the thread note in
[HOW-IT-WORKS.md](HOW-IT-WORKS.md)).

The finished zip, unpacked into the Steam game folder, with UE4SS switched off (2026-12-26, Combat Simulator, Titan):

| What | Result |
| --- | --- |
| Start and a save load: every function found, the mod ready | Pass |
| Chocobo & Moogle and Odin: ultimate on arrival, then they stay and attack, seen on the screen, rider seated | Pass |
| Swap from Chocobo & Moogle to Odin | Pass (1.2 seconds) |
| MP cost taken once: 10 and 26 | Pass |
| The bar runs out: Odin leaves without a second ultimate, and can be called again | Pass |
| Dismiss Summon | Pass |

Cost: up to 0.54 ms a second, longest frame 2.56 ms.

In tests of our other mods, a game load sometimes never finished (the screen stays black). The cause is a timing fault in the game's own mesh
loading. The mod now repairs it, and it did not come back.

On 27 December, with that repair and without UE4SS, beside our other mods, on Steam and Epic: the gauge fills, Odin arrives, does his ultimate first and
stays. The released file differs from that build in how reLink starts it and in its log. We started it on both stores, and on Steam also with reLink
2.2.0 and beside UE4SS 4.0.0, and did not call a summon again.

Not tested with 1.2.0: a summon beside UE4SS 4.0.0, reLink's start on Epic, Linux or Steam Deck, and the summons not named here.

## Not tested

- 1997 MP costs on Epic.
- The walking fix (1.1.0), measured, with Ramuh and Chocobo & Moogle.
- Other simulator courses with several rounds.
- Magic Pot and Moogle Trio from their own materia. A test build made Cloud's Posh Chocobo materia call them.
- Carbuncle, Cactuar and the original Chocobo Chick. The game has them switched off: Carbuncle never came when we called it.
- A summoner who is knocked out while the summon is out.
- Every summon, every party member and every story battle.
- Other mods that change summons.
- 1.1.2 and 1.1.3 on Epic.
- A wait of more than 2 seconds with the released 1.1.3 file. The long waits were tested in builds that differ in one thing: they
  let the summon fight from the first moment of the wait, not after 2 seconds. That could make the wait longer, because an attack
  has to end first.

## Faults found, all fixed

- A summon whose ultimate the game held stood still with an empty bar and took no orders (fixed in 1.1.3; reported by a player). With
  REBIRTH AI, two limit breaks in a row were enough. We had looked at when the ultimate starts, not at the summon while it waits.
- No summons after the first round of a simulator course (fixed in 1.1.1; reported by a player). We had tested single fights.
- A swap took 3 to 7 seconds, and the ATB could be spent meanwhile (fixed in 1.1.1; reported by a player).
- The large summons did not walk after their ultimate (fixed in 1.1.0; reported by a player). Our tests used an enemy that
  stands still, and the summons reached it from where they stood.
- The HUD's summon bar stayed away after the ultimate.
- The summon fought on, but could not be seen. The cut-scene had left it hidden.
- Titan hung 8 m in the air for his whole stay.
- In the simulator a second summon never came, and swapping was refused.
- A slot the mod emptied kept its red icon until the screen was opened again.
- Posh Chocobo took no orders after its ultimate (fixed in 1.0.1). The menu asks the summoner, not the summon, whether
  orders are allowed.
- Posh Chocobo left right after its ultimate. The owner's own test showed it: this summon removes itself, and the mod only
  watched for summons the game sends away.
- The MP came back 13 seconds after the call. The first test had read the MP straight after the call and passed it.
