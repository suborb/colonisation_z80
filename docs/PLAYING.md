# Colonisation (ZX Spectrum Next prototype): how to play

Build: `make zxn` (needs z88dk on the PATH with ZCCCFG set, and `make assets` once for the art) -> `build/zxn/colonisation.nex`.
Run: `jnext build/zxn/colonisation.nex`, or copy the .nex to a Next.

You play **England** in the Amiga game's own New World (the save Colony04): its real map, resources, colonies, native villages and units. The computer's units (France,
Spain, the Netherlands, the natives) wander about at random. Very simple on purpose.

| Key | What it does |
|---|---|
| Space | select the next of your units that has movement left (the view follows it; a gold frame shows it) |
| W E / A D / Z X C  and Q | move the selected unit north, north-east / west, east / south-west, south, south-east, and north-west (the letters round S make a compass) |
| B | the selected colonist founds a colony where he stands; in one of your colonies, a colonist, soldier, pioneer, missionary, dragoon or scout settles there and hands in his muskets, tools or horses |
| T | end the turn |
| (nothing selected) the direction keys | move the map cursor (a white frame; the map scrolls when it nears the edge); the status line says what is under it |
| Enter | on a colony: open its colony screen (below). With a unit selected, Enter lets go of it and returns to the cursor |

On the colony screen (your own colonies; others can only be looked at):

| Key | What it does |
|---|---|
| Space | select the next colonist (gold frame or gold line; the top line says his job and what he makes) |
| a direction | send him to work that square; again: on to the next thing that grows there |
| T | send him indoors, to the next workshop that has a place (three to a building) |
| B | the next thing to build |
| Enter | close |

The left panel has the food left over each turn, turns to the next colonist, hammers, bells, rebels and what is being built (hammers so far / needed, and tools, red if short). In the
warehouse, white amounts are growing and red ones shrinking. After a turn the status line gives the most important news (+n: that many more things happened).

Rules (tools/game_ref.py is the reference; src/game.c the game):
- Movement is the game's own: diagonal steps, terrain costs from the unit and terrain tables, roads and rivers cheap, ships sail only on the open ocean (not inland lakes) and into
  coastal colonies, land units walk or step onto one of your ships to board it, a ship carries its passengers, other powers' and natives' squares are closed (no combat yet).
- A colonist (only colonists) founds a colony on land that is not mountain, arctic, a village or a colony.
- The colonies run on the original's economy (docs/RULES.md). Each colonist eats 2 food; 200 stored brings a new colonist, who appears as a unit; with none stored and too little made, one
  starves. Lumberjacks fell lumber, carpenters turn it into hammers, hammers (and tools) into buildings and units. Docks are needed to fish. A warehouse holds 100 of each good.
- **It starts slowly**, as the original does without immigration: a lone farmer takes about 50 to 70 turns to raise a colonist. Settle your soldiers and pioneers first.
- After you end a turn the computer's units move: each makes up to 3 random steps (a ship 4) under the same movement rules; land units stay near where they started (the natives
  within 2 squares, the European powers within 4), ships sail anywhere on the ocean, units aboard a ship stay aboard. Its squares are closed to you and yours to it (no combat yet), so a
  wandering brave or soldier can stand in your way. The random numbers are a fixed generator, so the same keys always give the same game (this is how it is tested).
- The game ends after 200 turns; the score is England's total population (shown on the status line).

Not in it yet: combat, native contact and trade, Europe (ships do not sail home), selling goods, immigration, taxes and founding fathers; the computer's colonies do not grow or found
new ones, and its units do not pursue anything.

## Checking it
`python3 tools/zxn_check.py` (the map's pixels in JNext), `tools/game_check.py [keys]` (plays a key sequence in JNext and on the Python reference and compares every unit and
colony; `economy` as the keys plays a game of settling and building), `tools/economy_check.py` (src/economy.c against tools/economy.py on random colonies, a few seconds), `tools/movement_check.py`, `tools/europe_check.py`.
