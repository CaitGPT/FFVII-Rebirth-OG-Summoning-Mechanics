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
