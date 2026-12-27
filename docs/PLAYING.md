# Colonisation (ZX Spectrum Next prototype): how to play

Build: `make zxn` (needs z88dk on the PATH with ZCCCFG set, and `make assets` once for the art) -> `build/zxn/colonisation.nex`.
Run: `jnext build/zxn/colonisation.nex`, or copy the .nex to a Next.

You play **England** in the Amiga game's own New World (the save Colony04): its real map, resources, colonies, native villages and units. The computer's units (France,
Spain, the Netherlands, the natives) wander about at random. Very simple on purpose.

| Key | What it does |
|---|---|
| Space | select the next of your units that has movement left (the view follows it; a gold frame shows it) |
| W E / A D / Z X C  and Q | move the selected unit north, north-east / west, east / south-west, south, south-east, and north-west (the letters round S make a compass) |
| B | the selected colonist founds a colony where he stands |
| T | end the turn |
| (nothing selected) the direction keys | move the map cursor (a white frame; the map scrolls when it nears the edge); the status line says what is under it |
| Enter | on a colony: open its colony screen: the land round it with a colonist on each square worked, the buildings it has (the Amiga's pictures) with the colonists who work in them, the 16 goods in its warehouse, what it is building, and the food made / eaten / store / turns to grow; Enter again or Space closes it. With a unit selected, Enter lets go of it and returns to the cursor |

Rules (tools/game_ref.py is the reference; src/game.c the game):
- Movement is the game's own: diagonal steps, terrain costs from the unit and terrain tables, roads and rivers cheap, ships sail only on the open ocean (not inland lakes) and into
  coastal colonies, land units walk or step onto one of your ships to board it, a ship carries its passengers, other powers' and natives' squares are closed (no combat yet).
- A colonist (only colonists) founds a colony on land that is not mountain, arctic, a village or a colony.
- Each turn a colony's colonists work the best of its 8 neighbouring squares for food (the game's farming/fishing tables), eat 2 each, and the surplus is stored; at 40 a colonist
  is added and a new colonist unit appears to send out; an empty store starves one. **Game balance, not the original's:** +2 food per working colonist, standing in for plowing,
  prime resources and experts which are not modelled, and the growth threshold of 40.
- After you end a turn the computer's units move: each makes up to 3 random steps (a ship 4) under the same movement rules; land units stay near where they started (the natives
  within 2 squares, the European powers within 4), ships sail anywhere on the ocean, units aboard a ship stay aboard. Its squares are closed to you and yours to it (no combat yet), so a
  wandering brave or soldier can stand in your way. The random numbers are a fixed generator, so the same keys always give the same game (this is how it is tested).
- The game ends after 60 turns; the score is England's total population (shown on the status line).

Not in it yet: combat, native contact and trade, Europe (ships do not sail home), buildings and other goods, taxes and founding fathers; the computer's colonies do not grow or found
new ones, and its units do not pursue anything.

## Checking it
`python3 tools/zxn_check.py` (the map's pixels in JNext), `tools/game_check.py [keys]` (plays a key sequence in JNext and on the Python reference and compares every unit and
colony), `tools/movement_check.py`, `tools/europe_check.py`.
