# OG Summoning Mechanics: player guide

## What you need

- FINAL FANTASY VII REBIRTH on Windows, version 1.005 (Steam or Epic Games).
- Nothing else. UE4SS isn't needed; it can stay installed for other mods.
- [reLink](https://www.nexusmods.com/finalfantasy7rebirth/mods/2635) if you want the settings in the game's menu. The mod
  works without it.

## Install

1. Close the game.
2. Extract the zip into your game folder, the one that contains `End`. It adds:
   - `End\Binaries\Win64\d3d9.dll`: the small file that starts our mods. All our mods made this way have the same one, so
     replace it if you are asked.
   - `End\Mods\OGSummoningMechanics`: the mod, its settings and its log.

Coming from 1.1.3 or older, which ran on UE4SS: extract over it. The first start switches the old version off and asks you to
start the game once more. The zip has the default settings, so note yours first. After the second start you can delete
`End\Binaries\Win64\ue4ss\Mods\OGSummoningMechanics`. Left there, it does nothing.

## In a battle

- **Summon** as usual. The list shows each summon's MP cost, and greys out one you can't pay for. The summon performs its
  ultimate as it arrives, fights until its time runs out, then leaves.
- **Summon Abilities**, which need one ATB charge to open, have Dismiss Summon at the end. The summon leaves at once, with no ultimate.
- With **Summon Freely** on, the summon gauge is full from the start and after every summon. While a summon is out, the
  Summon Abilities also list the party member's own summons. Choose one and the first summon leaves; the new one arrives a few
  seconds later. You can also choose the one that is out: it leaves, returns with its ultimate and starts its time again.

A greyed-out summon means one of these: not enough ATB or MP, a place too small for it, or a battle that doesn't
allow it.

## Summon materia in any slot

Open Materia & Equipment, choose a weapon or armour slot, and summon materia are under All with the rest, and in a tab of their
own, the last one. Equip as many as you have slots for. The summon slot still takes one more.

- A materia is in one place at a time. Putting it in another slot takes it out of the first.
- Every summon a party member carries is in their Summon list, and arrives at its own materia's level.

## Settings

With reLink: Options, Mods, OG Summoning Mechanics. Without it, edit
`End\Mods\OGSummoningMechanics\OGSummoningMechanics.ini`; every line is explained there and in the
[README](../README.md#settings). Changes take effect within two seconds, also in the middle of a battle.

For the 1997 game's way of summoning, turn on Summon Freely and set After the Ultimate to Leave.

To switch the whole mod off in reLink's list of mods you need reLink 2.1 or later. It counts from the next start; an older reLink doesn't stop the
mod.

## Uninstall

1. If you have summon materia in weapon or armour slots, take them out first. They cause no harm if they stay: the summon can
   still be called and arrives at level 1.
2. Delete `End\Mods\OGSummoningMechanics`. If no other mod in `End\Mods` has a file ending in `.mod.dll`, delete
   `End\Binaries\Win64\d3d9.dll` too.

## Troubleshooting

The mod writes `OGSummoningMechanics.log` in `End\Mods\OGSummoningMechanics\`.

- No log: the mod wasn't started. Check that `d3d9.dll` is beside `ff7rebirth_.exe`, and look for `RebirthStarter.log` in `End\Mods`.
- `... off: ...`: the mod did not find a part of the game it needs, so the settings named there have no effect. This is to be
  expected on a game version it doesn't know. Please open an issue with the log.
- If something else goes wrong, set `Trace=1` under `[Debug]`, do it again, and add the log to your report.

## Other mods

The mod replaces no game files. It can be installed with mods that change the summon tables. Materia Loadouts 1.0.3 works
beside it, but won't apply a loadout with summon materia in a weapon or armour slot. It
shares the game functions it hooks with other mods; an older mod that doesn't may switch itself off when ours was first.
