# How we built OG Summoning Mechanics

The mod was built by an AI, Claude Opus 5.5 in Claude Code, with the channel owner setting the direction. Every build that
went into the game was tested there through our harness, which plays FF7 Rebirth with real button presses and reads
the screen and the game's state. This is the order things happened in, including what didn't work.

## Why

In the 1997 Final Fantasy VII a summon arrives, performs its attack and is gone. In Rebirth it arrives, fights beside
the party for a minute, and performs its best attack only when its time runs out. The owner asked for the big attack
first, and for the summon to stay and fight afterwards.

## The tools

| Tool | Used for |
| --- | --- |
| UE4SS 3.0.1 | Loading our C++ mod into the game and calling the game's functions |
| Our game harness | Loading saves, fighting, opening menus and taking screenshots in the real game |
| Simulator Upgrade's Custom Training | A fight we choose: one opponent that stands still, and a damage meter |
| Static reading of the game's code | Finding how a summon arrives, fights, attacks and leaves |
| A simulated summon | Running hundreds of summons offline before the game ran any |
| reLink | The settings page in the game's own menu |

## Letting the game do it

The game already knows how to play every ultimate, with its camera, its checks and its damage. It does so when a
summon's time reaches zero. So the mod does not start the ultimate itself. When a summon arrives, the mod notes how
much time it has and sets that time to zero. The game sees a summon whose time is up and plays the ultimate.

What the game does next is remove the summon. The mod steps in at that moment, puts the summon back to its fighting
state and gives it the time it arrived with. From then on the game counts from a fixed number that never reaches zero, the
mod keeps the real count, and when that runs out it asks the game to send the summon away. The game has a departure for
that, without an ultimate.

If the game holds an ultimate back, which it does during some boss moves, the mod waits ten seconds. After that the
summon fights first and keeps its ultimate for the end, as in the unmodded game.

## What the first test showed

The ultimate, the full minute of fighting and the departure worked at the first try. One thing was missing: the summon's bar
on the screen, which runs down while it fights. The game hides it when an ultimate starts, and nothing in the game ever
needs to show it again. The mod now sets the bar back to the state it had and calls the game's own function that shows it.

The first test also taught us how to test. A summon gauge only starts to fill at the fight's first stagger, so two of our
first fights never offered a summon at all. A training opponent that stands still, hit with basic attacks, gives one
every time.

## Paying with MP

In 1997 a summon cost MP. The old costs don't fit this game: the dearest cost 250 there, and the dearest spell here
costs 40. We took fourteen attack spells that both games have, compared their costs and fitted a curve through them. Each
summon's old cost goes through that curve. The order stays the same, and the results run from 10 MP to 40.

Calling a summon is a command like any other, with a row in the game's command table, and that row has a place for an MP
cost. It says zero. The mod writes the cost there, in memory, and the game takes the MP by itself. The Summon list was
never made to show a cost, so the mod has the game draw those rows the way it draws the spell list.

## Summoning freely

The owner then asked for summons at any time, as in 1997, with no gauge to fill. The game allows one summon in a fight,
after a stagger, for a limited time. All three rules are the game's own state, so the mod answers each in the game's terms:
it starts the gauge when the fight starts, fills it, and keeps the time to call a summon from running out.

Calling a summon while another is out should swap them. The game keeps one summon, one bar and one timer, so two can't
overlap. The swap is a command in the Summon Abilities list. Choosing it sends the first summon away, and as soon as it is gone
the party member calls the new one, with its ultimate and its full time. In our test that took three to eight seconds.

## What the second round of tests broke

Swapping passed every offline test and failed at once in the game. The question we asked the game, whether the party
member can pay, turned out to include whether they are free to act. A party member who has just opened the menu isn't. The mod
now asks when the summon is called, not when it is chosen.

Four more faults came out of that afternoon.

- In Chadley's simulator a second summon never came. The game marks the course as having used its summon. The mod clears the
  mark.
- After a summon left, the game waited for ever for a message it had already sent. It had never mattered before, as a fight
  has one summon. The mod sends the message again.
- Cloud's own Odin was missing from the list, because his materia names Odin in another way than the summon table does.
- The summon was invisible after its ultimate. It fought, and its damage counted, but the cut-scene had left it hidden. Our
  earlier tests had measured the damage and missed this. We now compare what is drawn with a fight without the mod.

After that Titan still hung 8 m above the ground, where his cut-scene had left him, and did nothing. Leviathan ends 33 m up. The mod now
notes where a summon arrives and sets it down there.

## Summon materia in any slot

In 1997 a summon materia went in any slot, as many as you had room for. Here each party member has one slot for one summon. The
owner wanted both: summon materia in weapon and armour slots, with the summon slot as an extra one, and a list of their own
in the menu.

We first gave a save such materia by editing a copy of it, to see what the game would do. It did more than expected. The
materia gave their stats, and the battle menu listed every summon. The summons came at level 1, and the materia menu had no
way to put a materia there. So most of the work was in the menu.

- The lists ask one function which materia to show. The mod adds the summon materia to its answer.
- The tabs are icons for the types of materia. The game has a red icon for summons and never shows it there. The mod adds a
  sixth tab that uses it.
- The game takes a materia out of its old slot when it goes into a new one, but does not look in the summon slot, since
  nothing could come from there. The mod looks in both directions.
- When a summon is called, the mod gives the game the level of that summon's own materia.

## What the last round of tests broke

The first moves in the menu worked, and looked wrong. The old slot was empty, but its red icon stayed. The mod now has the
screen draw its slots again.

The worse fault was one we had passed. Our MP test read the MP right after the call, and it had gone down by the right
amount. In a battle in the open world we looked again later, and it was all back. The game returns the MP of an action that is cut
short, and a summon's arrival always cuts the caller's move short. Nobody had seen it, because a summon costs nothing in the
unmodded game. The mod now keeps the MP paid once the summon is there.

The director then played the release build. The log of that session showed one more fault: Posh Chocobo left right after its
ultimate. The big summons end their ultimate in a cut-scene and the game takes them away. This one ends it on the field and
removes itself, by a function we had not looked at.

It stayed after that, and took no orders. We compared its data with an unmodded one's, looked for statuses, and reset the
fields that differed. Nothing helped, because we were looking at the wrong character. The menu asks the summoner whether
orders are allowed, and an ultimate on the field switches that off until the summon has gone. The game's own function turns
it on again. Magic Pot and Moogle Trio end their ultimates on the field too, so the same call covers them.

A later start of the game had no Custom Training at all. A start had hung, as this machine's starts sometimes do, and reLink had switched to
its safe mode and paused the archives. It says so in a window at the title. Our script had pressed the button that closes it.

## Try it yourself

The source is in this repository. `native/src/logic.hpp` has the decisions, apart from the game, so the tests can run them
without it. `tools/check_patterns.py` shows whether a game version still has the code the mod looks for.
