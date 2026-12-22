# OG Summoning Mechanics: player guide

## What you need

- FINAL FANTASY VII REBIRTH on Windows, version 1.005 (Steam or Epic Games).
- [RE-UE4SS FF7R](https://www.nexusmods.com/finalfantasy7rebirth/mods/267) (UE4SS 3.0.1) in `End\Binaries\Win64\ue4ss\`,
  with our [UE4SS fix](https://www.nexusmods.com/finalfantasy7rebirth/mods/2521) for 1.005.
- [reLink](https://www.nexusmods.com/finalfantasy7rebirth/mods/2635) if you want the settings in the game's menu. The mod
  works without it.

## Install

1. Close the game.
2. Extract the zip into your game folder, the one that contains `End`. It adds two folders:
   - `End\Binaries\Win64\ue4ss\Mods\OGSummoningMechanics`: the mod.
   - `End\Mods\OGSummoningMechanics`: its settings.

`mods.txt` needs no line.

## In a battle

- **Summon** as usual. The list shows each summon's MP cost, and greys out one you can't pay for. The summon performs its
  ultimate as it arrives, fights until its time runs out, then leaves.
- **Summon Abilities**, which need one ATB charge to open, have Dismiss Summon at the end. The summon leaves at once, with no ultimate.
- With **Summon Freely** on, the summon gauge is full from the start and after every summon. While a summon is out, the
  Summon Abilities also list the party member's own summons. Choose one and the first summon leaves; the new one arrives a few
  seconds later. You can also choose the one that is out: it leaves, returns with its ultimate and starts its time again.

Posh Chocobo is an exception. After its ultimate it takes no orders, so you can't dismiss or swap it for the 30 seconds it stays.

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

## Uninstall

1. If you have summon materia in weapon or armour slots, take them out first. They cause no harm if they stay: the summon can
   still be called and arrives at level 1.
2. Delete both `OGSummoningMechanics` folders.

## Troubleshooting

The mod writes `OGSummoningMechanics.log` in `End\Binaries\Win64\ue4ss\Mods\OGSummoningMechanics\`.

- No log: UE4SS is not running. Look for `UE4SS.log` in the `ue4ss` folder, and check the UE4SS fix.
- `... off: ...`: the mod did not find a part of the game it needs, so the settings named there have no effect. This is to be
  expected on a game version it doesn't know. Please open an issue with the log.
- If something else goes wrong, set `Trace=1` under `[Debug]`, do it again, and add the log to your report.

## Other mods

The mod replaces no game files. It can be installed with mods that change the summon tables. Materia Loadouts 1.0.3 works
beside it, but won't apply a loadout with summon materia in a weapon or armour slot. If
another mod changes the same functions, the one that starts second may switch itself off; the log says so.
