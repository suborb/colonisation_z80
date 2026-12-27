# Colonisation: game rules, sources and status

Working notes (2026-12-04). Sources, all in `poc/amiga/Colonization/Exe`:
`NamesENG.txt` numeric tables (extracted by `tools/rules.py` to `build/rules.json`), `PediaENG.txt` prose (read by `tools/pedia.py`),
`GameENG.txt` event texts, `Debug.txt` version notes. `colonization_data.asm` (the 1998 sketch) holds the same building rows.

## Established (table and prose agree)

| Rule | Value | Evidence |
|---|---|---|
| Colonist eats | 2 food per turn | Pedia CARGO0 |
| Storage per good | 100; warehouse 200; expansion +100 | Pedia BUILDING15/16 |
| Colony size | up to 32 colonists | Debug.txt, save format (32 job slots) |
| Expert farmer | +2 food on the square | Pedia JOB0 |
| Other experts/masters | twice the output | Pedia JOB1-15 |
| Preacher / statesman | crosses / liberty bells, firebrand/elder double | Pedia JOB16/17 |
| Printing press / newspaper | bells +50% / +100% | Pedia BUILDING19/20 |
| Stable | horse breeding doubled | Pedia BUILDING17 |
| Stockade / fort / fortress | defence +100% / +150% / +200% | Pedia BUILDING0-2 |
| Job table last column | the specialist's price in Europe, -1 = not for sale | Pedia + prices 600-2000 |
| Class table value | the price of that class of colonist in Europe | table (Petty Criminals 300 ... Educated Elite 2000) |
| Unit table moves/attack/defence/cargo | columns 2-5 | ships match the PC game |

## Table columns still unknown
- UNIT columns 6-10 (ships and wagon: 99; shipbuilding costs?; vision?).
- BUILDING column "c3" (3 stockade/fort/fortress, 1 armory..., 4 docks..., 2 town hall/church/capitol, 0 shops) and the last column (0/5/10/15/20 by tier).
- CARGO: nine numbers per good (Europe price parameters?).
- FATHERS (4 numbers each), TRIBES numbers, RESOURCE second number.

## Table vs Pedia disagreements (building "colonists" column vs Pedia population requirement)
Fort 3 vs 4; Drydock 4 vs 6; Weaver's shop, Tobacconist's shop, Rum distillery, Fur trading post, Blacksmith's shop 1 vs 4;
Fur factory 6 vs 8; Cathedral 16 vs 8; Capitol 16 (no Pedia number).
The other 16 buildings with a Pedia number agree. Which governs is undecided: the Pedia may describe the PC game and the table this Amiga build.

## Not yet known (needs a reference or an experiment)
Exact production per worker for processing buildings (house / shop / factory multipliers), the Europe market model and prices, taxes, immigration
(crosses needed), founding father effects (numbers), combat odds, native trade and attitude rules, AI behaviour, colony growth rate.
The saves can test static relations (jobs vs stock) but not dynamics: no pair of saves is a known one-turn step.

## Implemented: tools/economy.py (field jobs, food)
Reference Python for the colony economy, tagged KNOWN / ASSUMED in the code.
- KNOWN: terrain production tables (NamesENG), job -> good for field jobs 0-8, expert = specialty equals the job (verified on the saves), expert farmer +2 food,
  other experts x2, 2 food per colonist, storage 100, 32 colonists max.
- ASSUMED: a fisherman's fish counts as food; hills and mountains use their own table row instead of the base terrain; prime resource bonus 0 (unknown);
  plowing, roads and rivers not modelled; growth at 200 food costing 200 (PC game).
- Not here yet: processing jobs (distiller, weaver, tobacconist, fur trader, blacksmith, gunsmith, carpenter), crosses, bells, buildings and their multipliers,
  warehouse capacity (needs the building bytes), starvation, construction.
- Check against the saves (static plausibility, not dynamics): colonies with field workers and population >= 5 (81 of them): the AI powers' colonies make 1.6 times
  the food they eat (France, Spain, Netherlands), while the human player's England colonies make 0.46 of it, i.e. run deficits on their stores (expected mid-game).
  The unmodelled prime/plow/road bonuses would raise production, so the model is if anything low.
- Worked squares: bytes 112-119 are the squares N, E, S, W, NW, NE, SE, SW (verified: all 191 fishermen on water, no land worker on water).

## Implemented: tools/movement.py (adjacency, entering, cost, moves per turn, paths, Europe)
Python reference for movement, tagged KNOWN / ASSUMED in the code; checked by `tools/movement_check.py` against all saves.
- KNOWN, verified on every map: regions are **8-neighbour connected** (steps may be diagonal, even between two squares touching at a corner). The saved ocean and
  continent region numbers are reproduced exactly (21 regions per map, 0 differences) by flood fill over the visible map.
- KNOWN: ships cannot enter inland lakes (message SHIPLAKE); the navigable ocean is the water connected to the sea lane (2,826 of 2,856 water squares; the other 30 are the
  six lakes of sizes 19, 4, 3, 2, 1, 1); a ship that enters a sea lane square and moves east or west leaves for Europe (Pedia TERRAIN26); the sea-lane columns are the map's
  east and west edges; Magellan +1 naval movement (Pedia); colonies cannot be built at sea or on mountains; units cannot attack out of a ship (LANDFIRST).
- KNOWN: moves per turn = the unit table's moves column (colonist 1, scout 4, caravel 4 ... man-o-war 5); terrain move cost = the first number of each terrain row
  (plains 1, forests 2, hills 2, mountains 3, wetland and rain forest 3, marsh/swamp 2, ocean 1) - the user's 1998 sketch labels that column "move cost".
- ASSUMED (PC game): points counted in thirds; a step along a road or river costs 1/3; entering a colony costs 1/3; a unit with any points left may step even if the step
  costs more (it uses up what is left); a ship may enter its coastal colonies as a harbour; ships pay 1 point a square.
- Checks: all units in every save stand where the rules allow (ships on navigable ocean or in a coastal colony, land units on land or aboard a ship); e.g. caravel Jamestown to
  Boston = 7 steps, 2 turns; Boston to Buenos Aires 13 turns, 10 with Magellan; a scout covers 4 points a turn.
- Not done: native villages and foreign colonies as destinations (contact or combat, not moves), foreign units blocking (SHIPSLOW "progress slowed by presence of"), cargo and
  boarding, orders (sentry, fortify, go to, build road), pioneers (roads, plowing), terrain columns 2-4 of the terrain rows (ambush/defence?), ship damage and repair.

## Implemented: tools/europe.py (market data, recruiting, upkeep, fathers) - checked by tools/europe_check.py against all 43 distinct power blocks
KNOWN (verified or stated):
- **Powers block** (4 x 316 bytes, order England, France, Spain, Netherlands): gold = u32 at 0x2A (England 3,023 ... 25,511 in the mid-game saves; 0 at a game start);
  16 price bytes at 0x4C; 16 signed words after them = the global market balance, which starts at the cargo table's 8th number (12 of 16 goods match exactly in the two
  game-start saves; the four that differ are sugar, tobacco, cotton, furs - the goods the player sells).
- **Cargo table**: 4th number = maximum price (no price byte in any save exceeds it; sugar, tobacco, cotton, furs, ore, silver, tools, rum, cigars, cloth all reach it);
  9th = flag (1 for the eight colonial export goods, 2 for silver).
- **Building table last column = upkeep in gold per turn** (message UPKEEP: unpaid upkeep halves the buildings' efficiency): fort 10, fortress 15, capitol 20 ...
- Job table last column = the specialist's price at the docks (-1 not for sale); class table = colonist price by class (300 petty criminals ... 2000 educated elite).
- Founding fathers: Smith (factory 1.5, enables factories), Magellan (+1 naval move, shorter voyage), Hudson (furs +100%), La Salle (stockade at pop 3), Drake (privateers +50%),
  Jefferson (bells +50%), Pocahontas (tension and alarm), Bolivar (Sons of Liberty +20%), Penn (crosses +50%) (Pedia). Table = [category, a, b, c]; a, b, c unexplained.
- Rebels: colonies with Sons of Liberty >= 50% give each colonist +1 production, 100% give +2 (messages REBELMAJORITY etc.).
- Crown behaviour from messages: tax rises by a percentage on events (new war, royal wedding, Navigation Act, Stamp Act, using Crown resources) and falls on others (victory, the loss of a
  royal unit); a "tea party" (hold the party) throws goods into the sea and causes a boycott of that good; the King sometimes grants gold, offers a frigate or a galleon to carry treasure;
  Europe closes during the War of Independence except through custom houses.
PROBABLE (plausible, not verified): byte 0x19 of the block = Sons of Liberty %, byte 0x32 = tax rate (%).
ASSUMED: the Crown's tax is deducted from sale proceeds.
NOT KNOWN (the game files do not say; needs a reference): how prices change with trade (the formula behind the price byte, balance word and the cargo table's other columns),
the immigration (crosses needed) schedule and the 3 colonists offered at the docks, the amount each tax event changes, founding fathers' costs and when each appears
(table columns a, b, c), voyage length, ship purchase costs, the Royal University.
