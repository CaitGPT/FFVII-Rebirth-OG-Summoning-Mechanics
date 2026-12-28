# Changelog

## 1.2.0

- Needs no UE4SS any more. A small file of ours beside the game's EXE (`d3d9.dll`, the same in all our mods made this way) starts it.
  UE4SS can stay installed for other mods.
- With reLink 2.1 or later, the mod can be switched off in Options > Mods, from the next start on. Without reLink it starts by itself as before.
- It works beside mods that hook the same game functions, whichever starts first.
- Everything is in `End\Mods\OGSummoningMechanics` now, the log too. The settings file stays where it was.
- The game's own loading can get stuck, rarely, on a black screen. The mod repairs that fault on game version 1.005.
- An installed 1.1.3 or older is switched off at the first start; that once, the game has to be started a second time.

## 1.1.3

- A summon that has to wait for its ultimate for more than 2 seconds fights in the meantime, takes orders, and its bar runs. Until now
  it stood still with an empty bar. Reported by lidaion143, with REBIRTH AI.
- It tries for as long as it stays, and does its ultimate as soon as the game allows it. The setting MaxWaitSeconds is gone.
- If the game never lets the ultimate start, the summon leaves 15 seconds after its time has run out. Until now it stayed, and no
  other summon could be called.
- Summon Attack Pace starts to count after the ultimate.

## 1.1.2

- A summon keeps trying to do its ultimate while the party is busy with commands, for as long as it stays, not for 10
  seconds. This should fix summons that skip their ultimate with REBIRTH AI, which has the party use commands by
  itself. Reported by lidaion143.

## 1.1.1

- In the Combat Simulator, summons can be called again in the next rounds of a course, such as a Legendary Bout, with
  Summon Freely or Several Summons per Battle on. Reported by Kiratsevendaboss.
- Swapping summons is quicker: the summon that is out leaves at once, and the next is called about 1 second after it is
  chosen, not 3 to 7. Reported by Kiratsevendaboss.

## 1.1.0

- Summons move again after their ultimate. The large ones attacked, but stayed on one spot. Reported by alv0000.
- Odin stays in the saddle. After his ultimate he could hover above his horse. Reported by alv0000.
- New choice for Summons Cost MP: 1997 costs. Calling a summon costs what it did in the 1997 game, from 14 MP (Chocobo &
  Moogle) to 180 (Phoenix). For mods that raise the party's MP to that game's scale, such as Original-style MP Values.
  Requested by MediatedYT.

## 1.0.1

- Posh Chocobo, Magic Pot and Moogle Trio take orders after their ultimate: their abilities, Dismiss Summon and swapping
  work for as long as they stay.

## 1.0.0

First release.

- A summon performs its ultimate on arrival, stays to fight for its full time, then leaves without a second ultimate.
- Calling a summon costs MP, 10 to 40, shown in the Summon list.
- Summon materia go in weapon and armour slots too, as many as are free. The summon slot is an extra one. The materia
  list has a tab for them, after the other types.
- Dismiss Summon, a new command among the Summon Abilities.
- Optional: summon at any time with no gauge, and swap the summon that is out for another; several summons per battle; no
  stagger needed; a faster summon gauge; more frequent attacks; summon damage past 9,999.
- A settings page in the game's menu with reLink, or a settings file without it.
- Game code found by byte patterns on the Steam and Epic builds.
