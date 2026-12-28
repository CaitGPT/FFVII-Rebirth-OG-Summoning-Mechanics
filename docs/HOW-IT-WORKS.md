# How OG Summoning Mechanics works

A summon performs its ultimate as soon as it arrives, stays to fight until its time runs out, and leaves without finishing
on the ultimate. [The options](#the-options) cover the rest: the MP cost, Dismiss Summon, summon materia in any slot, and when
and how often a summon can be called. Everything below was found by reading the game's executable (Steam and Epic, version 1.005)
and checked in the game ([GAME-TEST.md](GAME-TEST.md)).

## The game's summons

Every summon is driven by an AI controller of class `AEndBattleAISummonBaseController`, or one of its 16 native
subclasses. The reflected class shows its events (`OnBeginUltimateMagic`, `OnChangeBattleBehavior`), its behaviour
(`ESummonBattleBehavior`, kept on the Blackboard) and functions such as `SetAppear` and `WarpToCachedLocation`. The state
machine that decides when a summon attacks, performs its ultimate and leaves is native and not reflected: a state byte,
the previous state, the remaining time (a float) and a few flags, past the end of the reflected fields.

| State | Meaning |
| --- | --- |
| 7 | Fighting. Each frame the "time up" virtual counts the time down |
| 1, 2 | Cut-scene ultimate: start it, then wait for it to end |
| 5, 6 | Remove the summon, then gone |
| 8 | On-field ultimate: the Blueprint performs it, then after a wait the summon is sent away |
| 3, 4 | Sent away: the departure, then 5 and 6 |

Without the mod:

- The summon arrives (behaviour `eAppear`), then fights in state 7. The time does not count while the summon is
  taking commands (`eAcceptingCommands`), while the game's pause counters are set, or while a frozen flag is set.
- If the summoner is knocked out (and the party is not), the time is set to 0.
- At 0 the virtual checks whether the ultimate can play now, and records a reason when it cannot. When it can, it sets
  the behaviour to `eReturn` and starts either the cut-scene path (state 1, the summon is removed after the cut-scene)
  or the on-field path (state 8, `OnBeginUltimateMagic`, then `RequestReturn`).
- `RequestReturn` sets state 3 and the behaviour `eDoNothing`; the departure follows. It is what
  `UEndBattleAPI::RequestReturnSummon` calls, which story fights use to send a summon away.
- `UEndBattleAPI::SummonFinishingBlow` sets the time to 0, so the ultimate plays.

The controller's Tick runs the state machine (a switch on the state byte) whenever the behaviour is not `eAppear`.

## What the mod does

It hooks two of the base class's functions: the "time up" virtual and the Tick. All 17 controller classes use the base
"time up" (one overrides it and calls the base); the subclasses' Ticks call the base Tick (one has an empty Tick). For
each summon the mod keeps a record, keyed by the controller's address and its object index and name number, so an
object built later at the same address is a new summon.

1. **Arrival.** On the first "time up" call the mod notes the time the summon arrived with, then sets the time to 0
   before each call, so the game's own code starts the ultimate as soon as its checks allow. If they still don't
   after 2 seconds, the mod sets the time it has left after each call: at 0 the summon stands still with an empty bar,
   and the game refuses the party's orders to it (so the mod allows them again). Not sooner, because a summon that fights
   may start an attack, and the ultimate then waits for its end. It tries
   for as long as the summon stays, because party members' commands (reason 0), the summon's own attacks (1) and special
   moves such as limit breaks (7) can take turns for a long time. If the game never allows it, the ultimate comes at the
   end, as in the unmodded game. The game can hold that one too. After 15 seconds of that the mod sends the summon away.
2. **The ultimate** plays the game's way, cut-scene or on the field.
3. **Back to fighting.** When the game is about to remove the summon (state 5 after a cut-scene) or send it away (state
   3 after an on-field ultimate), the Tick hook puts it back. A summon can also end an on-field ultimate by removing itself, with a virtual next to
   `RequestReturn` (Posh Chocobo does), so the mod hooks that too, and lets it through once the battle is over. Back means state 7, the time it arrived with, behaviour
   `eBattleLoop` (`RestoreBehavior`). The cut-scene leaves the summon hidden, and where the cut-scene ended: Titan and
   Odin 8 m up in the air. So if its feet are more than 1.5 m above or below where they were on arrival, the mod puts
   it back there (`RestorePlace`), with `GetCharacterFeetLocation` and `SetCharacterLocation`, two functions of the
   game's AI controllers. Then it shows the summon with `SetAppear(true)` (`RestoreShow`) and has the game show the HUD's
   summon bar again (below). For a second it checks that the summon is not back in the air.
   The cut-scene does more than hide the summon. When it ends, the game puts the summon away with one function: hidden, no
   collision, and movement mode "none". The start of the ultimate has also asked for the mode "flying", and nothing takes
   that back. A summon in that state attacks but cannot walk. The mod calls the same function with "not away", and the two
   functions that take the requests back.
   Odin is two characters. The controller has Sleipnir; Odin is attached to the horse. The cut-scene leaves his capsule 2.2 m
   up and his mesh as far down, and if the game then resets one of them he hovers over the saddle, or sinks into the horse.
   The mod notes the sum of the two offsets on arrival and keeps it.
   After an ultimate on the field there is one more thing to undo. The Commands menu opens Summon Abilities only while a byte
   on the summoner is set. Every ultimate clears it. The game sets it again when a cut-scene ends, or when it removes the
   summon, which the mod prevents. So the mod makes the same call, and clears the summon's "remove me after this action"
   flag, or its first order would send it away.
4. **The countdown.** The game's "time up" still runs every frame, but from a fixed 1000 seconds, so it never reaches 0
   and never starts a second ultimate. The mod applies the step the game took to the summon's real time, so the
   game's pauses still apply.
5. **Leaving.** At 0, or at once if the summoner is knocked out, the mod calls `RequestReturn`: the departure, no
   ultimate.
6. If the game itself sets the time to 0 while the summon fights (a story fight's finishing blow), the mod leaves that
   summon to the game, which plays the ultimate.
7. A second controller that starts counting within 3 seconds of the first, while the first is still active, follows
   the first: no ultimate of its own, and it leaves at the end of its own time.

With `AfterUltimate=Leave` the mod stops after step 2: the game removes or sends away the summon after its ultimate,
as it would have after its time ran out.

## The summon gauge

A summon can be called once the battle's summon gauge is full. The game keeps the gauge in one object, which it
reaches through a global pointer: the points (an integer), the points a summon needs, the points a second from time
and a running count of those (two floats). While a gauge fills, a native function runs once a frame:

```
count += rate * frame time
points = (int)count + the points each party member's actions have added
```

and its only caller then switches the gauge to ready once the points reach what a summon needs. The rate is 1 point a
second unless a table sets `SummonPointToIncreaseOneSecond`; the points needed come from `SummonClearSummonPointLevel1`
to `3` (1000 if a table sets none). Which fights fill a gauge at all is decided before this function is called.

In the game (Steam 1.005, 2026-12-21) a gauge only starts to fill at the fight's first stagger: two fights with no
stagger never called the function at all. In a Combat Simulator fight with a level 70 party the gauge needed 200
points at 10 a second, so it was full 20 seconds after the stagger at `Normal`. After the summon has been called, a
second stagger in the same fight started no new gauge: one summon per fight.

The mod hooks that function and changes the points it has just counted, before the caller's check:

| `SummonGauge` | Points left in the gauge |
| --- | --- |
| `Normal` | as counted |
| `Faster` | `FasterMultiplier` times the count, up to what a summon needs |
| `AtOnce` | what a summon needs, on the first frame the gauge fills |

The game counts afresh from its own sources every frame, so the multiplier never compounds, and points from actions
are multiplied as well as points from time. Fights the game does not fill a gauge in are not touched. The log notes
when each gauge starts, when it is full and after how many seconds of filling (the frame time the game counted with,
so pauses do not count), and with `Trace` its progress every 10 seconds.

## The HUD summon bar

While a summon is out, the battle HUD shows a bar with its name on the right, which drains as its time runs. The game
keeps the bar's state in the summon manager (the object the gauge belongs to too), in a small state machine: a table
of states, each with an entry function and a tick function. When a summon appears, the controller's "appeared" event
moves the machine from "called" (14) to "appeared" (15), whose entry shows the bar; its tick moves on to "out" (16),
whose entry does nothing. When an ultimate starts, the controller's "ended" event moves the machine to 2, whose entry
hides the bar. Unmodded, the ultimate comes at the end, so the bar goes as the summon goes. With the mod, the ultimate
comes first: the game hides the bar then, and nothing in the game shows it again. That was the one failure of the
first game test.

So when the mod puts the summon back to fighting, it moves the machine back to "out" with the machine's own SetState
virtual (2's tick, and 16's entry and tick, do nothing, so the switch changes nothing else), then calls the game's
routine that shows the bar, the one the "appeared" entry calls. That routine has its own
checks (the game's mode, and a "shown" flag); if they say not now, the mod asks again twice a second for 5 seconds,
and logs the result either way. When the summon leaves, the game's own "ended" event moves the machine from "out" to 2
and hides the bar, as unmodded. The handlers use this machine in one of the manager's modes (7) and another, without
the bar, in mode 12; in any mode but 7 the mod leaves the bar alone and logs the mode. `RestoreBar=0` leaves it alone
too.

## The options

`native/src/options.hpp` decides, `native/src/option_sites.hpp` finds the game's code, and the hooks are in
`native/src/dllmain.cpp`. The code comes in four groups (fight, pace, damage, commands), found and checked separately: if
one is not as expected, only its own settings have no effect, and the log says which and why.

### Several summons, and no stagger needed

The summon manager is in one mode at a time in a fight: 4 while the gauge waits or fills, 5 when a summon can be called,
6 to 8 while one is called, out and gone, 1 when there is nothing to call. 9 ends the fight's summoning, but the game
does not get there by itself: it sends "it leaves" and "it is gone" to the manager together, and the manager, still in
mode 7 for the first, misses the second and stays in 8. The gauge has its own
state machine, which starts in state 11: waiting for the fight's first stagger. Our hook runs after the manager's own
tick, once a frame, and looks twice a second when a setting needs it.

- **`NoStagger`**: in mode 4 with the gauge in state 11, it calls the function the game calls when something that can
  start the gauge happens. That function makes its other checks itself (the enemies, a paused battle, the party's
  summons), so the gauge starts when they allow it.
- **`SeveralSummons`**: in mode 8 it tells the leaving machine "it is gone" again, and the game goes to mode 9. In mode 9,
  or mode 1 after 5 (a summon that was not called in time), 1.5 seconds later and with enemies left, it does what the
  game does when one of its own battle effects allows another summon: the calls made back to 0, the "spent" mark cleared,
  the note about it hidden, the HUD bar's machine idle, and mode 10, whose entry starts the gauge again. In a Combat
  Simulator battle the game also marks the course as having used its summon, and the gauge does not start while that is
  set; the mod clears it. A course's next round starts its own gauge with the mark still set, so the mod also clears it
  while a gauge waits (1.1.1). The new gauge waits for a stagger unless `NoStagger` is on. Mode 12, used by some story
  fights, is left alone.

### MP cost

The 1997 game's costs do not fit this game: Knights of the Round cost 250 MP there, and this game's dearest spell costs
40. We took the 14 attack spells both games have (Fire, Quake and Bio in three levels each, Demi in three, Comet in two)
and fitted a line through the logarithms of their costs: what costs `m` there costs about `2.378 * m^0.544` here. The fit
is loose (R² 0.49), since the two games price some families quite differently, but it keeps the order and the range.
Each summon's 1997 cost goes through it: Shiva's 32 becomes 16, Phoenix's 180 becomes 40. Bahamut Arisen uses Neo
Bahamut's 140. Four summons were not in the 1997 game: Moogle Trio and Posh Chocobo cost what Chocobo & Moogle costs, Magic
Pot 22 and Gilgamesh 38.

`MPCost=1997 costs` skips the fit and uses the old costs themselves, 14 to 180, for mods that raise MP to that game's scale.
Magic Pot (60) and Gilgamesh (160) get what the fit gives backwards from 22 and 38, rounded. The setting can change
during play, so the mod remembers the number it last wrote, or its own old cost would look like another mod's.

Calling a summon is a battle command, with a row in the game's command table (`BattleAbility`,
`M_SMN_<number>_atk001_01`). The row has an MP field, as a spell's has, set to 0. The mod writes the cost there, in
memory, once the table is loaded, and looks again every second. The game takes a command's MP and ATB in the same
function. A row that has a cost already keeps it.

The game also gives MP back. When an action ends before it is marked as carried out, a function adds the MP it took and
clears the note of it. A summon's arrival cuts the caller's move short, so every call ends that way, and the MP was back 13
seconds later. With the game's own cost of 0 nobody could see it. The mod hooks that function. If the action is a summon
call and the summon manager says the summon is out, the mod clears the note first, so the MP stays paid. If the caller was
interrupted and no summon came, the game gives the MP back as it would.

The Summon list was not made for MP: it greys a row only by ATB and shows no cost. Three hooks add both. The function
that answers "enough ATB?" for a row also asks the game's own "enough MP?" function, which the spell list uses. While a
Summon row is drawn, the function that writes a row's texts is asked for the layout the spell list uses, with the
cost to that party member (equipment can lower it) and whether they can pay it.

### Dismiss Summon

When the game has filled the Summon Abilities list, the mod adds an entry at its end, with the functions the game itself
uses to make, copy and free one. Its command is a row the game has but never shows (a backstep of the summons' own, with
no name, no cost and no target). The mod checks that the row is like that, then points its name and
help at our own texts. They follow the game's words for the same thing ("Dismiss Moogle"): English, and Japanese when the
game is in Japanese. When the command is used, the mod does not pass it on: the summon leaves the next time it counts its
time, by the departure it uses when its time runs out. During an ultimate the dismissal waits for its end.

### Summoning freely

`SummonFreely` is the three gauge settings at their most open (no stagger, again and again, full at once), plus two things
they don't do.

The first is time. A full gauge is not kept: the game gives you a while to call a summon, then takes the chance away. In
its "a summon can be called" mode the summon manager counts that time down and, at 0, goes to "nothing to call". The mod
writes the starting value back every frame, so the chance stays until it is used. The gauge on the HUD shows points, not
that time, and stays full. When a summon is gone, the gauge starts again as soon as the HUD's bar is idle, without the
1.5-second wait of `SeveralSummons`.

The second is the swap. The game refuses a summon while one is out in two places: its "can this party member summon?"
check, and the Commands menu, which shows Summon Abilities in place of Summon. Showing both there would add a row to a
menu made for a fixed set, so the swap is in the Summon Abilities list: after the summon's own abilities, before Dismiss
Summon, the mod adds the command that calls the party member's own summon. The member's own summon comes from
their summon materia, whose summon can have another row name than the table's (Cloud's Odin is `SU2010_00_Odin_Standard`
there, `SU2015` in the table), so the mod matches by the row's code or by the summon's name. The game gives its name, help
and ATB cost; the hooks that show the MP cost in the Summon list do the same here. It is grey without the ATB or MP, and where the game would
not allow that summon (the place is too small for it, or the battle excludes it).

The two summons never overlap. Choosing the command removes the first one with the game's own RemoveNow, which also tells the rest of
the game that it is gone; its departure would take 2 to 6 seconds, with the ATB not yet paid (before 1.1.1 it did). Once it is gone and the gauge is full again,
the mod asks the game's own "can this party member summon?" and "can they pay?" (the second also wants the party member
free to act, so it is asked now, not when the command is chosen), then puts the command in that party
member's queue with the function the menu uses. From there it is an ordinary call: the party member does the calling
move, pays the ATB and MP, and the new summon arrives with its ultimate and full time. If the game says no for 15 seconds,
the battle ends, or another summon is called first, the swap is dropped and the log says why.

### Attack pace

A summon waits a fixed time between the attacks it does by itself, from its row in the summon table
(`NormalAttackInterval`: 5 seconds, 8 for Kujata and Alexander). When it arrives, the game copies that to the controller
and to the AI's Blackboard (`CoolDownTime`). While it fights, the mod keeps both at half or a tenth of the row's value.

### Damage past 9,999

One function cuts every hit's damage: to 9,999 when a party member or a summon is involved, or to 99,999 for the hits the
game lets past that. The mod hooks it. When it has cut a hit to 9,999 and the attacker is a summon, or a summon's cut-scene is
playing, the mod puts back the damage from before, up to 99,999. MP damage is left alone. With `Trace` the log
has the first 60 hits that were cut, with the attacker's kind.

### Settings through reLink

[reLink](https://github.com/SkylerWallace/reLink) (Skyler Wallace) adds a Mods page to the game's Options menu, drawn with
the game's own widgets. A mod describes its settings in a `reFramework.json` beside its INI, and reLink edits the INI.
So the settings moved to `End\Mods\OGSummoningMechanics\`, where reLink looks, and the mod reads the file there, or in its own
folder if there is none. Nothing in the mod depends on reLink. `tests/manifest_test.py` checks the page against the INI,
the settings the mod reads and reLink's limits.

### Summon materia in normal slots

A weapon or armour slot can already hold a summon materia, as far as the game's rules go. Its materia code treats all kinds
alike: put one there and its command joins the Summon list, and its stats go to the party member. Only a few places know the
summon slot alone, and the mod sees to each (`native/src/slots.hpp` decides, `slot_sites.hpp` finds the code):

- **The materia screens** (Materia & Equipment, and the quick materia menu) work out their tabs when they open: "All", then
  one for each type of materia the party has, and the summon materia apart, for the summon slot. The mod runs just after:
  it adds the summon materia to the list under "All", and adds a last tab for them alone. The game's code has room for one
  tab more than it uses, for a type no materia is of, so the summon tab takes that number. One byte in each screen's
  drawing code says which icon it has; the mod points it to the summon materia's icon, and back when it is unloaded.
  The game's code also holds two screens without tabs, probably older ones. In those the summon materia join the one list.
- **One materia in two places.** The menus never offered it, so the game doesn't look for it. When a change puts a materia
  into a normal slot, the mod first empties the summon slot it was in; when one goes into a member's summon slot, the
  mod first empties the normal slot. These two checks stay on whatever the setting, since a save can hold such materia.
- **"The party member's summon."** Before it lets anyone summon, the game asks for the member's one summon, from the summon
  slot, and whether this fight has room for it. The mod answers with the first of their summons that fits: the summon slot's,
  then the weapon's, then the armour's. The Summon list greys each summon by its own size.
- **The level.** A summon arrives with its materia's level when that is the materia the game kept for the member, and with
  level 1 otherwise. For one in a normal slot the mod passes its own materia's level, and adds to the summon's level what
  the game's tables say that materia adds.

With `SummonFreely`, the Summon Abilities list all of the member's summons. They are hooked at the summon manager's first
tick rather than at the start, because our Materia Loadouts calls two of the same functions and compares their first bytes
with the game's when it starts.

If the mod is removed, a summon materia in a normal slot stays there, gives its command, arrives at level 1, and can be taken
out in the menu.

When the mod empties a slot, the screen doesn't know. The slot kept its red icon until the screen was opened again. The mod
now calls the screen's own functions that draw the summon slot and the weapon and armour slots: one set for Materia & Equipment, which shows
one party member, another for "Set for All", which shows everyone's. It keeps a reference to each open screen and checks in the
game's object table that it is still the same object before it calls them.

## Finding the code

The mod resolves everything when the game starts, from four byte patterns (`native/src/sites.hpp`): the "time up"
virtual, the Tick, `RequestReturn` and the function that ends `eAppear`. Each must match exactly once in `.text`. The
field offsets are read out of the matched instructions and checked against each other: the state byte as
`RequestReturn` writes it and as the Tick's switch reads it; the time where the summoner check zeroes it and where the
countdown reads, writes and compares it. `SetBattleBehavior`, the two "summoner knocked out" checks and the switch are
reached from there and checked too. Nothing depends on a per-build address.

On 1.005 the Steam and Epic builds differ only in where three of the functions are (by 0x10); the fields are the same:
state `+0xBD0`, previous state `+0xBD1`, time `+0xC30`, frozen `+0xC44`, reason `+0xD70`.

The gauge has two more patterns: the counting function, whole, and its caller's check that follows the call. The
global pointer and the gauge's four fields are read out of the counting function's instructions; the caller's check
must call that function, read the same global pointer and compare the same points field. On 1.005 the fields are the
same on Steam and Epic (points `+0xA0`, needed `+0xA4`, rate `+0xA8`, count `+0xAC`); the global pointer is 0x20
apart. If the gauge is not found as expected, the log says so, the gauge fills at the game's pace, and the rest of the
mod works.

The bar has four patterns, none of them hooked: the "appeared" and "ended" event handlers, whole; a check in the
ultimate's start that reads the summon manager's global pointer twice; and the "appeared" state's entry. From the
handlers come the mode field and value, the machine's offset, the three states and the machine's two virtual slots,
and the two handlers must agree; from the entry, the show routine, which must set the same flag it checks and reach
the battle HUD's bar routine. The first time the mod shows the bar in a game, it checks the running machine once: its
SetState and IsState virtuals have the expected shapes, its table holds the "appeared" entry the pattern found,
"appeared"'s tick moves to "out", "out"'s entry does nothing, and 2's entry calls a hide routine that clears the same
flag and reaches the same bar routine. If anything differs, the bar is left alone and the log says why. On 1.005 the
Steam and Epic builds differ only in where the two handlers are (by 0x10), the global pointer (0x20) and the flag
(0x40).

Two offline checks run against the executables: `tools/check_patterns.py` (Python, reading the file, including the
bar machine's table) and `tests/sites_test.cpp`, which runs the mod's own resolver over each executable mapped as a
read-only image, and its machine check over a stand-in machine built from the executable's own table and code.

Summon materia in normal slots has nineteen patterns of its own. The options have fifteen more (`native/src/option_sites.hpp`), each matching once on both builds; some forty
functions and fields are reached from them, and each function's shape is checked before it is used. On 1.005 the two builds
differ only in where some functions are (by 0x10) and the globals.

## The hooks

Since 1.2.0 the mod runs without UE4SS, on our Rebirth mod base: a small starter (`d3d9.dll`, beside the game's EXE) loads it, and the
base gives it hooks, objects and script calls. The base's `rb::Hook` writes a jump at each function's entry and chains onto a hook that
another mod has put there. To keep such hooks from disturbing the search, `native/src/find.hpp` maps a second, clean copy of the EXE from
disk, finds everything in it, and moves the addresses to the running game. The hooks go in on the first frame, before any battle, and
stay until the game closes.

The options' nine hooks use the same mechanism. The largest ones to run often are the manager's tick, once a frame (a few
reads; the enemies are listed only when a gauge is about to be started), and the grey check of the Summon list while it is
open. Once a second 16 command rows are looked up by name.

The summon hooks only run for summon controllers, once per frame each while a summon is out: a search of eight
records and a few field reads. The gauge hook runs once per frame while a gauge fills: three field reads, a
multiplication and at most a few log lines per fight. Showing the bar is a few calls into the game's own code once
per summon (up to ten more over 5 seconds if the game says not now). With `Trace`, the mod looks at each summon's pawn
six times in its stay: three reflected calls each. The settings file is read and the log written on a background
thread. The measured cost is in [GAME-TEST.md](GAME-TEST.md).

The game runs the summons' update on a thread of its own, not on the game thread. The base's script calls and name lookups
do nothing there, so the mod looks up what it needs on the first frame and calls the game's `ProcessEvent` directly.

## Tests

`tests/logic_test.cpp` runs the mod's decisions (`native/src/logic.hpp`) against a simulator of the controller, built
from the code described above: the countdown with its pauses and checks, both ultimate paths, `RequestReturn` and the
departure, and `SetBattleBehavior`'s rules. Its cases: the unmodded game; cut-scene and on-field summons; the one-shot
setting; an ultimate held for 3 seconds, for longer, and for ever; the summoner knocked out; the game's
pauses and the frozen flag; two controllers arriving together, one outliving the other, and with the one-shot setting;
a story fight's finishing blow; a new object at a reused address; switching the mod off while a summon is out; the
restore options; the HUD bar (shown once when the summon comes back, asked again while the game says not now and
given up after 5 seconds, left alone in another mode, when not found, with `RestoreBar=0`, for a one-shot or unmodded
summon; once for two controllers); the `Trace` looks; and the settings file, including the one the release ships. For the gauge it checks the rule itself
and simulates the game's count: 1000 points at 10 a second take 100 seconds at `Normal`, 33.4 at `Faster` x3 and one
frame at `AtOnce`; points from actions count faster too; a second fight is a new gauge; a pause is not counted; and a
change of setting while a gauge fills takes effect at once.

For the options: a dismissal while fighting, during the ultimate, with `Enabled=0`, for two controllers, and that it
does not reach the next summon; attacks counted at each pace, and a change while a summon is out; when a cut-scene is
playing; the MP field with the table loaded again and with another mod's cost; which damage is let through; and the fight
options against a stand-in manager: off by default, no stagger, the game saying not yet, a second summon with and without
one, outside a fight, after the last enemy, and the game's other summon mode. For summoning freely: ready as the fight starts
and still ready five minutes later, ready again after a summon, and the time running out without the setting. For the swap:
the wait for the first summon to go, one call by the right party member, too little ATB for a while and for good, the
game's refusal, the fight's end, another summon called by hand, a second choice and a cancelled one.
`tests/find_test.cpp` runs the search of `find.hpp` on an executable and checks every function the mod hooks: that it is code, that
its entry can be moved, and that the result is the same when other mods have already hooked the game.

## Choices and dead ends

- **Tables.** The summon tables (`BattleSummonSpec`, `BattleSummonConditions`) have nothing for the order of the
  ultimate, and a mod that replaces them conflicts with every other mod that does, Summon Easy and more Time to
  Choose among them. We change none, for the gauge either: its rate and the points needed are table values too.
- **The gauge's own functions.** `UEndBattleAPI::OverrideSummonPointToIncreaseOneSecond` sets the rate, but only the
  points from time, and the game resets the rate itself. Multiplying the count covers points from actions as well and
  needs no timing.
- **Lua.** UE4SS Lua hooks on this game's Blueprint events do not fire, and the state machine is native anyway.
- **Calling the ultimate ourselves.** Calling `OnBeginUltimateMagic` would skip the game's checks and its cut-scene
  path. Setting the time to 0 lets the game run its own ultimate, when its checks allow.
- **Ending the countdown through the game.** At 0 the game's own path is the ultimate, so the mod keeps the game's
  countdown away from 0 and sends the summon away itself.

- **A pak for the MP cost and the command.** A pak can only replace `BattleAbility` whole, which conflicts with every
  other mod that does, our own OG Enemy Skill among them. Two numbers and two texts in memory do not.
- **A Summon row beside Summon Abilities.** The Commands menu counts and lays out its rows for one or the other. The swap
  is in the Summon Abilities instead.
- **Two summons at once.** The game keeps one summon, one bar and one timer, so the first has to be gone before the next
  arrives.
- **The list's fifth place.** 0.3.0 answered for the Summon Abilities' unused fifth place to show Dismiss Summon. The swap
  needs a second entry, and Kujata has four abilities, so both are now added to the list's end.
- **`WarpToCachedLocation`.** It looked like the way to bring the summon down, and 0.4.1's first builds had it as an option.
  It only moves a summon the AI has just asked to move (`RequestWarpTo`), so after a cut-scene it does nothing.
- **A button to dismiss.** reLink has no key setting, and a hidden button needs learning. A command beside the Summon
  Abilities shows itself.
- **The game's own word.** The only plain "Dismiss" in the game's texts names an attack (its Japanese is "hook").

## Open questions

- A summoner who is knocked out has not been tried in the game.
- Materia Loadouts would need a change to apply loadouts with summon materia in weapon and armour slots.
