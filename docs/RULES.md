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
- UNIT columns 6, 9, 10 (7 and 8 are the building cost: see tools/economy.py).
- BUILDING column "c3" (3 stockade/fort/fortress, 1 armory..., 4 docks..., 2 town hall/church/capitol, 0 shops) and the last column (0/5/10/15/20 by tier).
- FATHERS (4 numbers each), TRIBES numbers, RESOURCE second number.

## Table vs Pedia disagreements (building "colonists" column vs Pedia population requirement)
Fort 3 vs 4; Drydock 4 vs 6; Weaver's shop, Tobacconist's shop, Rum distillery, Fur trading post, Blacksmith's shop 1 vs 4;
Fur factory 6 vs 8; Cathedral 16 vs 8; Capitol 16 (no Pedia number).
The other 16 buildings with a Pedia number agree. Which governs is undecided: the Pedia may describe the PC game and the table this Amiga build.

## Not yet known (needs a reference or an experiment)
AI behaviour. (OpenCol may answer these too: it did for the colony economy and Europe.)

## The Amiga game itself, for one turn: tools/save_pair_check.py
**Colony04.sav and Colony09.sav are the same game at turn 0 and turn 1.** A turn of our reference on the first gives the second exactly for every colony whose orders are the same in both
(11 of 38; 18 had their orders changed, 9 French ones had not had their turn) and for England's 16 prices, their drift, the world's sales, crosses and crosses needed. It is one early
turn with nothing traded: selling, tax, recruiting and later turns still rest on the Windows version.
The pair also corrected the prime resources: wetland and rain forests hold minerals (two colonies mined silver there), scrub an oasis, boreal and broadleaf game, mixed beaver, conifer
and tropical timber.

## Implemented: tools/economy.py = src/economy.c (the colony economy)
The Python is the reference, every rule tagged with its source: TABLE (the Amiga tables), SAVE (verified on the saves), WINDOWS (read from the OpenCol decompilation of the
Windows version, https://github.com/OpenCol/win-port: rules only, no code; it has no licence) or PORT (our choice). **The Amiga program itself has not been read**, so a
WINDOWS rule may differ on the Amiga (but see the save pair above). `tools/economy_check.py` compares the C with the Python on random colonies: that proves they agree, not that the rules are the Amiga's.
- In: field yields (terrain, prime resources, rivers, roads, experts, converts, fishing by distance from the shore, docks), the town's own square, the shops at three levels, lumber
  mill, church, cathedral, press, newspaper, raw materials running short, horses, warehouse limits, growth at 200 food, famine, construction with hammers and tools, units
  built, Sons of Liberty and their bonus, the Tory penalty (Conquistador, the save's level).
- Settled by the reference: unit col7 x32 = hammers (at least 39), col8 x10 = tools; building tools x10. Save record: 149 warehouse level, 194 and 198 (u32) the bells and
  what they are measured against (0 <= bells <= that in all 387 records), 0x1c bit 0x40 = on the ocean (all 387 agree).
- Differences on purpose: the last colonist does not starve; a finished building clears the order; the warehouse limit is exact (the original lets 1 ton over); a pioneer from the save is taken to have 100 tools (all of them do).
- AMIGA (hunk 93 +$1F8): no more wagon trains than towns: one that is finished waits, with its hammers, and it is told (@NOMOREWAGONS).
- AMIGA (hunk 84 +$1F98), the town's own square: 3 food on open land, 2 in woods, hills and mountains, 1 in desert and scrub; 2 more with an oasis, wheat or game, 1 more if plowed. The best other good but lumber,
  with its resource and river. A rebel majority and unanimity add 1 each to both. Discoverer adds 2 food and 1 of the other good, Explorer 1 food; the other levels nothing.
- AMIGA (hunk 84 +$1926): the eight squares, written out from the listing and compared with ours in 480000 cases: the same. The shops (+$1D4A) have been read, and agree. A convert makes 1 more in the fields, but only where he makes something.
- AMIGA (hunk 84 +$248E): a fortified unit that fights, of another European power or the King's, keeps a town from working the land square it stands on, at war or not; whoever worked there finds something else to do. So does a
  fortified pioneer of the player's, beside their towns. hunk 83 +$5A6A: a soldier of a computer power who has nothing better to do, and is alone on his square beside another nation's town, stays there and fortifies; he thinks
  again each turn. PORT: one who has an enemy's town or his home to go to marches first. src/block.c, and keeps_land() in tools/combat.py.
- Schools: TABLE (the JOB table's third column, @NOTEACHER ... @UNIV3, @TRAIN...): which school a trade needs, how many teachers, who becomes what. GUIDE (the official strategy guide, pp. 49-50, and players' tests, as told on
  https://civilization.fandom.com/wiki/Education_(Col)): 4, 6 or 8 turns; the first in the town's list is taught; rebels do not teach faster, though the game's text says so; only sugar, tobacco, cotton and furs are learned on the job.
  MANUAL: Clear Specialty; no leaving below 3 people with a stockade. PORT: the odds of learning on the job (about 1 in 50 a turn, 1 in 256 for criminals and servants, half that if there is such an expert anywhere); the last colonist stays.
- MANUAL: silver, ore and mineral deposits are used up by mining. SAVE: a silver mine is left as a depleted one, of the others nothing. PORT: 1 chance in 512 a turn for each ton mined.
- Not in: upkeep; the natives' land: see tools/land.py below; the computer's colonies: see rivals below.

- MANUAL, TABLE (@BUYME0, @BUYME1): gold completes what a town is building; a dialog tells the price and the treasury, and offers it only when there is enough. PORT, as no file gives the price: 10 gold and 2 more a level of
  difficulty for each missing hammer, twice that when there is none yet, and Europe's price for each missing ton of tools; the town gets them at once and has the building at the end of the turn. (buy() in tools/game_ref.py, buy_item() in src/colony.c)
- TABLE (hunk 93 +$C3C to +$1D3A): what is told of a town: Sons of Liberty at every ten per cent, 50 and 100 per cent reached or lost, an inefficient government (10 Tories, less the difficulty), a raw material of which there is
  nothing at all, food for less than 4 turns, another 100 tons of a good. PORT: lines in the list of news instead of a box each; new cargoes only of goods made to be sold; shortages once while they last.
- TABLE (@COLONYOPTIONS): each kind can be switched off. The two options for labels are left out: the town's screen has none.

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
  boarding, orders (sentry, fortify, go to), terrain column 4 of the terrain rows (its value to the computer?), ship damage and repair.

## Implemented: tools/europe.py = src/europe.c (the market, immigration, docks, voyages, taxes)
The rules and their sources are in the Python, tagged as in economy.py. `tools/play_check.py` proves the C agrees with it, not that the rules are the Amiga's.
- CARGO columns: start price from-to, lowest, highest, what a buyer pays on top, how readily the price rises and falls (hundreds of drift), drift per turn, and the shift that makes a
  sale count for more. Europe pays price - 1.
- A power's 316 bytes: tax at 1, the three recruits 2-4, how many were hired 6, Sons of Liberty 0x19, gold u32 0x2A, crosses and crosses needed 0x2E and 0x30, the square ships come back to
  0x32-0x33 (it is not the tax, as was thought), prices 0x4C, drift 0x5C, tons sold 0xFC (i32 each). The world's sales: 16 words at 0x7A of the file.
- In: prices, sales and purchases, tax on sales and the King's changes to it, crosses and emigrants, recruiting, buying ships and guns, training, voyages, holds, what people are trained as.
- Tax rises can be refused: the good and town offered, the tons lost, the bells, the boycott (word at 0x20 of the power's block, by the Windows layout; 0 in every save looked at) and
  the back taxes (500 x the asking price) are the Windows version's.
- Differences on purpose: the King asks after the colonies' turn, not before it; a party cannot ring more bells than the town can count; our random numbers; loading is up to 100 tons at a time; people go
  ashore when their ship enters a town; the other powers do not trade.
- The King's wars and gifts: tools/king.py below. The Royal University (@KINGRECRUIT) is the training list. Units cannot be sold, only their gear; the Amiga's program has no way either (hunk 96 +$3A10).
- The docks (@ARMOPTIONS, @EUROPESHIPOPTIONS, and the Amiga's program, hunk 96 from $2e20 and $3a10): stay on the docks or board the next ship, to the front, arm, equip with tools or horses, sell the gear, bless, no longer
  a missionary, sell all cargo. 50 muskets, 50 horses, 100 tools at what Europe asks, sold at what it pays; tools always as 100, however many are used up. No tax is taken, though the adviser's figures are
  less the tax; the tons count for the market, and the price moves when the turn ends. Nothing for converts but selling, no trade in what is boycotted, and a Jesuit stays a missionary.
  PORT: people can also go aboard a certain ship at once; the front of the docks is not offered for ships.
- What the King, the other powers, their mayors, the villages and the tribes that come to the player say, what is told of fights, lost cities and land, trade in foreign towns, who emigrates, the questions about cargo and disbanding, the declaration of independence and how that war ends, is the Amiga's own text: tools/texts.py picks it from GameENG.txt when the data is made (it is not in the repository), packs it (the commonest pairs of letters are one byte), and says where ours has to
  differ; tools/text_check.py draws all those screens.  The portraits beside them (tools/portraits.py) are
  chosen as the Amiga program does: the tribe's chief, angry from the third mood up; the mayor of the nation; a messenger for scouts, missions, mercenaries and rebels abroad.  The King has none there.  The founding fathers (CC-00.ss to CC-24.ss) are beside the choice of the next one, with the colours at the end of the Congress backdrop (Ccbkgd.pik).  In our own words are an offer of peace, a unit lost on land, part of a village burnt, a tribe that submits, a trade done, an offer of only goods or only gold in a foreign town, the tables and reports, which tribe or power to attack, and the lines in brackets.
- AMIGA (hunk 96 +$62A6): from turn 30 the King looks at the tax every 18 turns, after 1600 every 15, after 1700 every 12, after 1750 every 9; 2 fewer for each level above Conquistador, 2 more for each below. A number from 1 to
  1000, with your people, a hundredth of your gold, a 30th of the turn and 10 for each per cent of rebels, less 5 for each per cent of tax, decides: below 100 a victory lowers it by 2 to 5 (@KINGVICTORY); below 650 a
  wedding, 1 more (@KINGWIFE); below 950 a war, 2 more (@KINGWAR), each time with another country; below 1100 the Navigation Act, 3 or 4 more; else the Stamp Act, 5 to 8 more. At most 75. PORT: 14 weddings, not 30;
  the first country he beats is always the same one, where the original draws it.

## Implemented: tools/congress.py = src/congress.c (the Continental Congress)
- SAVE: a power's block has the fathers it has as bits at 7-10 (they add up to the count at 20 in every save), its bells at 12, and the father it is working towards at 18 (-1 none).
  England's 23 bells after one turn (Colony04 -> Colony09) are exactly what our colonies ring.
- WINDOWS: all else. Every colony's bells go to the Congress as well as to its own Sons of Liberty. At (fathers + 1) x 80 + 1 bells (120 from 1600; half for the first father) the chosen
  one joins and the count starts again at 0. The next is chosen from up to five, one from each category, drawn by the weights in the FATHERS table (before 1600, 1600-1699, from 1700;
  ours stops in 1646, so the last column and the dearer levels from 1650 on are not used).
- What they do here: Smith (factories, arsenal, iron works), Fugger (ends the boycotts), Stuyvesant (custom house), Magellan (ships +1 move, no two-turn voyages), Hudson (furs x2),
  La Salle (stockade at 3 people), Jones (a frigate), Jefferson (bells +50%), Paine (bells + the tax rate), Bolivar (Sons of Liberty +20 points), Brewster (no criminals or servants, and
  the player chooses who emigrates), Penn (preachers +50%), las Casas (converts become colonists).
- Among the natives: Coronado (no chief kills a scout), Pocahontas (all anger forgotten, later anger halved), Brebeuf (every missionary an expert), las Casas (missions calm twice as much).
- In a fight: Drake (privateers half as strong again), Washington (every winning soldier without a trade is promoted), Revere (a town's people defend it with muskets when 50 are stored), Cortes (always treasure, and
  half as much again or more; the King takes only the tax rate), Sepulveda (more converts from a beaten village; missions calm half as much, and new ones are less welcome).
- Every father now has an effect.
- The custom house sells what is ticked down to 50 tons whenever 100 or more are stored, at Europe's price less the tax. A new one has sugar, tobacco, cotton, furs, ore, silver, rum, cigars,
  cloth and coats ticked (SAVE: the word at 138 of the colony record is this or 0 except where there is a custom house).
- Differences on purpose: who is elected joins after all the colonies have had their turn, not between two of them, and the question comes then too; a boycotted good is still sold by the
  custom house, as in the Windows version.

## Implemented: tools/natives.py = src/natives.c, src/visit.c (the natives)
- SAVE: the 18 bytes of a village and the 78 of a tribe (tools/natives.py lists them) are laid out as in the Windows version, and a brave's unit record has his village at 6.
  **The save pair confirms the growth of the 51 villages and the anger rule**: which power troubles a village, how much, and what the tribe holds against it come out exactly, for the four
  villages that grew angrier and all that did not.  It is one early turn: soldiers near a village, big towns, missions and everything below rest on the Windows version.
- WINDOWS: what a village has and needs (from the land within 2 squares, its size, its tribe's level and what was traded), the price they pay, haggling, gifts, what they sell; what
  a village teaches (once; a capital always); the chief's answers; missions and how they are received; what braves bring to a town (goods, food when it is short, converts from a mission).
- AMIGA (hunk 94 +$3562, +$282), the first meeting: when a unit of yours on land comes next to a village or a brave of a tribe you have not met, or a brave comes next to a unit or a town of yours, the tribe welcomes you, offers the land you stand on and asks for peace. Its anger is
  at most 20 from then on. No: 100 angrier (half for the French, and half with Pocahontas), which is war.
- PORT: that square really becomes yours, so no tribe objects to what you do with it; in the Amiga's program nothing comes of the gift. The braves are looked at when all have moved, not at each step.
- Differences on purpose: the squares that towns use are left out of what a village has (the original looks for them on the wrong side
  of the village); the tools a village wants do not overflow in the cold; the draw of what is taught is our own, so villages do not teach what they do in the Amiga game.
- TABLE (@EXTORTSTUFF, POOR, LAUGH, NO): tribute is goods, delivered to a town; or they have none, laugh, or will not be fooled. MANUAL: soldiers, dragoons and scouts demand it, and it angers the tribe, a capital more.
  AMIGA (hunk 89 +$43BC): half the attack of all your land units and that of those in the region outside towns (half as much again for the Spanish, and with Cortes) against twice the same for the tribe and half its anger, a random
  part of each. Refused, the tribe is angrier by 1 + the difficulty, paid by twice that; a village pays once in a game: three times what it can spare of its best goods and 10 tons, 10 to 100.
- What braves do in their turn, and what the natives ask for: tools/braves.py and tools/tribes.py below.
- Not tested: the Arawak chief's temper (no Arawak village on this map).

## Implemented: tools/combat.py = src/combat.c, src/battle.c (combat)
- TABLE: each unit's attack, defence, guns and hull, and what terrain adds to a defender. **Nothing here is confirmed by the Amiga saves**: no pair of saves has a fight in it. The rest is WINDOWS.
- Strength is 8 times the table's number; veterans and Drake's privateers half as much again; ships lose 1 for each hold in use; a damaged gun counts 2 less. The attacker then gets half as much again. The
  attacker wins with a chance of attack / (attack + defence).
- The combat analysis (its words are the Amiga's; Combat Analysis in the options leaves it out, as there, and nothing else) lists what each strength is made of, in the order it is counted. tools/play_check.py checks that the lines give the totals.
- The defender adds quarters: terrain 0 to 6, a town 2 and 2 more for each level of its walls, a village 2 (4 for the two most advanced levels, doubled in a capital), dug in 2. In open country the
  terrain helps the braves who attack instead (an ambush). Guns are worth a quarter in the open unless dug in, and twice as much in a town against braves. A unit with less than a move left is weaker.
- Losers: dragoons become soldiers, soldiers colonists; a gun is damaged, then lost; colonists, wagons and treasure are captured; a ship loses its cargo to the winner, and is damaged or sunk. A slower or
  laden ship is easier to catch.
- A village loses a size each time it is beaten, and burns at size 1: treasure by the tribe's level (most in a capital, whose fall makes the whole tribe submit), perhaps a convert when it had your mission.
- Attacking makes a tribe angrier: 7, twice that for a village, 42 for a capital. At 75 (or 128 for one village) its braves attack. A raid that is beaten off may still steal goods or gold, burn a
  building or damage a ship; walls help. One that wins kills a colonist, or destroys a town of one; your last town cannot fall. Each raid calms the tribe. A village raises a new brave for each it lost.
- Differences on purpose (PORT): the question before every attack; attacks on the player are told together after the turn, with the table of the fight; a damaged ship goes to the nearest town with a
  drydock or to Europe (TABLE, hunks 86 +$D02 and 79 +$122: in Europe a turn for each point of the winner's defence, twice that of a winner on land, at most its own defence, a frigate at least 12; half as long in a town), and a foreign one is gone; treasure that comes to a port: the King offers to take it to Europe if the player has no galleon, and keeps twice the tax, or 50% and 5 more for each level of difficulty when that is more; with Cortes he always offers, for the tax alone; 90% at most. Who has a galleon takes it himself (all six holds), for the tax, at most 50%. In the War of Independence foreign agents pay its full worth (AMIGA, hunks 47 +$CFA, 63 +$87C, 86 +$1BB6; PORT: of two sold in Europe at once the sum is told); G and U (gear, digging in at once).
- MANUAL: a warship slows enemy ships that pass beside her, unless they slip past, and attacks those that come and go; the computer's warships chase and attack, and lie off an enemy's port. PORT: she slows ships
  with fewer guns than she has, by a square's movement, by chance from the two speeds; the computer sees ships within 6 squares and fights at 1 to 2 or better. Privateers attack in peace too, and can be attacked without breaking it.
- The rivals' warships (tools/voyages.py). AMIGA, hunk 83 +$5F68 and hunk 36 +$436: a foreign warship within 5 squares threatens a town. When half a power's towns are threatened by frigates (or some are, after turn 200,
  and it has 2000 gold), the player has a frigate and it has none, it gets one; else when half are threatened by privateers (or some, after turn 100, with 1000 gold) and the player has one, it gets a privateer, up to 2.
  What its purse lacks is made up. Otherwise it buys to keep up, unless it has the most warships of all, or its ships hold more than half its people and its towns: a frigate by a toss with under 8 warships, a privateer 1 time in 4 with under 4.
- SAVE: the player has both kinds in all of them, and nearly every power 1 or 2 privateers and 1 or 2 frigates; a game played by the reference with a player who cruises off their ports comes to 1 of each.
- PORT: from turn 60, every 4 turns; a privateer costs them 1000 and a frigate 2500, half the price in Europe, as they have half the gold or less; she appears on the sea lane nearest the town in danger, or else
  nearest a port of the player's (a privateer, or a frigate in a war with the player) or one of theirs. Not in: that half the people may be threatened in place of half the towns.
- Troops aboard cannot attack straight from the ship: neither the manual nor the game's messages has a rule for it, only landing first.
- MANUAL: the forts and fortresses of coastal towns fire on enemy ships that pass beside them and slow them; guns in the town help. PORT: strength 8 or 16 and 7 a gun, against the ship's defence; sunk or damaged as by a warship.

## Implemented: tools/pioneers.py = src/pioneer.c (clearing, plowing, roads)
- TABLE: the third number of a terrain row is the turns a road takes; WINDOWS: clearing or plowing takes 2 more, a trained pioneer half.
- SAVE: pioneers carry 100, 60 or 20 tools; plowed land is open land or hills and never forest (26 saves, 423 squares); order 9 is building a road. **How long the work takes, and what it yields, no save pair shows**: that is WINDOWS.
- Clearing leaves the open land under the forest, with that land's own prime resource (the pattern is 4 squares over). Lumber goes to the nearest town within 3: 20 tons, or with a lumber mill
  20 for each ton in the terrain table and 20 more; an expert twice that.
- Yields: plowed land 1 more food, sugar, tobacco or cotton (an expert planter 2), a road the same for furs, lumber (2), ore and silver; a town on plowed land 1 more food. A town counts as road.
- On a village's land (within 1 square; 2 or 3 for the advanced tribes), unless bought: clearing angers the tribe by 5 and the difficulty, a road by 3 and the difficulty; twice at 2 squares, three times beside it.
- Differences on purpose (PORT): the keys; no work inside a town; work that is interrupted starts again.
- PORT: their pioneers are not shown. Every 8 turns a town plows a field it works, or builds a road there, for 20 tools, or 100 gold when its power has 1000 (about 60 by turn 180; their growth stays much the same).
- PORT: their wagon trains and merchant ships go from town to town, another every 16 turns.
- AMIGA (hunks 45, 83 and 86), @LOOTFOREIGN: the other powers find treasure in lost cities (2100 to 4000 gold in a city of Cibola) and in villages they burn, as the player does. It is a unit that makes for their nearest
  town and can be captured on the way; there the whole of it is theirs, and spies report it. PORT: beside the town is near enough; less happens to them in a lost city than to the player (treasure, 30 to 240 gold, or
  nothing). The seven cities of Cibola are for all together.
- AMIGA (hunk 86 +$85A), @CARGOCAPTURE: a ship that beats another takes its cargo, a hold at a time while there is room, and each is told. @PICKACARGO: the player is asked which, one after another, until he has no room
  or wants no more. PORT: only when it was he who attacked; else his ship takes what it can. The other powers' ships
  carry nothing that is seen, so a trader of theirs that he beats has up to three holds of 20 to 100 tons, of anything but food; one with settlers or soldiers has none.

## Implemented: tools/land.py = the second half of src/pioneer.c (the natives' land)
- WINDOWS: a tribe that has met us objects to a field, a clearing or a road within its village's reach, unless the square is settled; leave it, pay, or take it. The price: (the tribe's level + twice the
  difficulty + 6 + squares sold - distance - half of what England's people are short of 10, at least 1, double for a prime resource) x 65 / 2, x 1 to 4 by anger, half as much again near a capital.
- AMIGA (hunk 90 +$450): a town troubles the villages by its people and its buildings. Of your buildings a Discoverer's count half, an Explorer's three quarters, a Conquistador's as they are, a Governor's half as much again and a Viceroy's twice;
  the difficulty is added. Whatever makes a tribe angrier (+$136) does so by half for the French, and by half with Pocahontas.
- WINDOWS: a field taken angers the tribe once (5 and the difficulty; x 2 at 2 squares, x 3 beside the village; double for a prime resource). Colonists who place themselves keep off such land.
- TABLE (Colonizopedia): Minuit makes it free. PORT: and nobody is angry; the other powers farm such land without a word.
- The squares a tribe has sold are counted in the high bits of t_met, so that saved games stay valid (this did not raise SAVE_VERSION).

## Implemented: tools/rivals.py = the end of src/economy.c (the other powers' towns)
- SAVE: a computer's town has the player's economy and half the difficulty level in food besides (11 of its towns come out exactly as in the save pair). WINDOWS: it is given the tools a building needs, and lumber if it has no forest, and does
  not starve for a shortage under 3. People come from Europe by crosses, as to the player, less England's advantage.
- PORT: who does what, planned every 8 turns: farmers until there is 4 food to spare, a lumberjack, a carpenter, the rest at what pays best; the building order (the original's, shortened); at most 12 people;
  newcomers go straight to a town; a town of 3 or more has half its people, at most 3 (one more for each 4096 gold the power has), as soldiers dug in, with muskets from a ship every 16 turns.
- Horses and guns (src/levy.c). AMIGA, hunk 83: soldiers get horses at the market's price, 10% cheaper a level from turn 100; a gun costs 1000 gold, 100 less a level, from turn 40. PORT: by town, every 16 turns:
  one of two or more soldiers gets a horse, and a town without a gun buys one, or a second at war, at half the price with an armory.
- AMIGA, hunk 83 +$5E3E: from turn 20 each power is given gold every turn: 4 x (its towns + a point for every 50 years since 1500), twice that from 1700, times the level, half as much again at Governor and double at
  Viceroy; nothing at Discoverer. PORT: not while it has 10000.
- Measured in games played by tools/rivals.py at Discoverer, turn 206: 2 to 11 horsemen (7 on average) and up to 3 guns a power. The saves (turns 200 to 240) have 12 and 4 on average.
- Their size is a little over the saves': by turn 200, 6 to 8 people a town on average; the Amiga's have roughly 3 to 6 at turns 206 and 331.
- PORT: every 16 turns a town sells what it has over 20 tons (100 of muskets) at the player's prices, without moving them, less 25% and 1% more every 4 turns; SAVE: the rivals have 0 to 4000 gold in the
  saves, about what comes out here. They pay for 50 muskets (when under 50), a colonist (600, when they have 1000: every 8 turns, every 4 when they have 4096), a ship of settlers (600) or soldiers (800).
- PORT: a captured town brings its people's share of the loser's gold, whoever wins or loses it.
- Not in: prices of their own.

## Implemented: tools/powers.py = src/powers.c, and rival_turn in tools/combat.py = src/combat.c (peace, war and the rivals' attacks)
- WINDOWS (negotiate_europe): peace offered to strangers; no hostility before turn 100 less 10 a difficulty level, with Franklin, or when the player is three times as strong; gold demanded by the stronger, or from
  a leading player from turn 80; 16 turns' truce. (is_enemy): no war among the rivals before turn 40 or while both are small.
- PORT: who meets (a unit within 2 squares of a town, one pair of powers a turn), the measure of strength, the coin tossed among rivals; soldiers attack at odds of 1 to 2 or better and march on enemy towns
  within 12 squares of home; no power loses its last town to a computer's soldiers; a dead unit's slot is used again.
- TABLE (@SIEGES, @PIRACY, @APOSTATES, @HEATHEN, @WANTSTUFF, @GIVECASH, @MERCENARIES): withdraw the soldiers beside our towns, or your privateers; cancel a treaty with our enemy; join us against a tribe; goods as reparations;
  gold to be spared; soldiers for hire. MANUAL: privateers attack without breaking a treaty, though rumors travel (AMIGA, hunk 47 +$42C: an attack by one is found out 1 to 5 times in 101, by the level, when that power is as strong as we are. It bears us a grudge, and once the treaty has run its time it drops it, 1 turn in 4, and does not say so (hunk 83 +$721A): its attack is then told as @SNEAK. PORT: until then no fort fires, and it does not come to talk; src/army.c); mercenaries are offered from about 5000 gold on, and are veterans.
- PORT, since the files give no figures (all at the top of tools/powers.py): which demand comes first, half the biggest store and at most 100 tons, a quarter of their purse and at most 1000, 200 gold a mercenary times the
  difficulty level and one, war half the time when we deny our privateers. What is withdrawn is in Europe at once. Mercenaries come to the biggest town.
- TABLE (@SIGNTREATY, @DECLAREWAR): the status line tells of their treaties and wars with each other.
- Not in: anything of theirs after independence. What the player can ask of them: tools/envoys.py below.

## Implemented: tools/voyages.py = src/voyages.c (the rivals' ships from Europe)
- PORT, all of it: the original plans real passengers between Europe, towns and beaches. Here every 16 turns a power that has a town, no ship on an errand and room in the unit table sends one. At war it
  goes to an enemy's coastal town, else to the best of 12 random squares that would do for a town (coast, 3 from any town, 2 from any village), while there are fewer than 48 towns.
- It starts on the sea lane nearest its goal, steers straight for it and gives up after 30 turns. Settlers found a town of one with a soldier dug in; two veterans land within 2 squares of the port.
- The errand is the ship's specialty (100 settlers, 101 soldiers), its goal its home, its age its work: all in a saved game already, so this did not raise SAVE_VERSION.
- In three simulated games of 199 turns: none to four new towns, 5 to 17 ships with soldiers. A turn takes about 4 frames longer when a ship is sent.

## Implemented: tools/merchants.py = src/merchant.c (the player trades in foreign towns)
- TABLE (Pedia, the game's messages): only with Jan de Witt, with a power we have peace with, and with a cargo; they offer goods or gold for one cargo, or are not interested.
- PORT (the original's figures are not known): the price in Europe for a ton, half more when the town has less than 20 of it, and no more gold than the power has; or goods the town has over 20 of, 10 to 100 tons at a gold over
  the price, the kind worth most. Not interested when their warehouse is full of it, or they have neither gold nor goods to give. A bargain takes the rest of the trader's moves.

## Implemented: tools/cities.py = src/cities.c (the lost cities)
- AMIGA (hunk 45): one of nine things, each as likely: the Fountain of Youth, a city of Cibola, ruins, burial mounds, nobody comes back, nothing, a chief's gift, holy shrines, survivors. Then:
  - The Fountain (eight immigrants, chosen as @LOSTCITY0 asks) is only in warm green land and from the fourth city explored on. The seven cities of Cibola (2100 to 4000 gold, 1000 more for each level of a
    scout) are only in deserts, hills and mountains. Elsewhere it is nothing, or sometimes something bad.
  - A scout has a level of 1, a seasoned one 2: nobody comes back half or a third as often. The first to be lost comes upon burial mounds instead, and few people in few towns lose nobody.
  - Hernando de Soto helps scouts only: a level more, and instead of nothing or something bad another thing is drawn.
  - Ruins: 30 to 240 gold, more for scouts; a gift: 8 to 80. Shrines anger a tribe with a village within 2 squares.
  - Mounds: a quarter of the time nothing, else trinkets (30 to 240 gold) or a treasure of 2200 to 3600; scouts do better. The nearer a village, the likelier its tribe takes it amiss, whatever was found.
- PORT: people are those in the towns; with no room for new units there are ruins or trinkets instead.
- PORT: 36 cities, placed by tools/mkdata.py; the saves cannot show where they were, as nearly every square has been visited. In the resource map a city is number 14, so it is drawn and saved with it. What the others
  find is told under their voyages; a town built on one by another power ends it. Native owners ask as much for its land as for a prime resource's.

## Implemented: tools/revolution.py = src/revolution.c (the War of Independence)
- TABLE (the game's messages): half the people must be for it; it ends the turn; whoever is at sea or in Europe is seized; no Europe, new towns or attacks on foreign towns during the war; a tribe may side with the King (below); veterans
  become the Continental Army; bells bring another power's help; the land helps our attacks on the King's men outside towns; what wins and what loses the war.
- SAVE: the King's army, four words at 0x6A of the file (regulars, cavalry, men-o-war, artillery): 31, 15, 8 and 14 at this difficulty in a new game. tools/mkdata.py refuses a save with another army.
- AMIGA (hunk 54 +$2B68): that army by level, from 0 to 4: 15 regulars and 8 more for each level, 5 cavalry and 5 more, 2 guns and 6 more, 2 men-o-war and 3 more. It does not grow once the war has begun: no part of the
  program shows @KINGMOBILIZE (the PC version's cannot either).
- AMIGA (hunk 70 +$A72, +$69A): each turn that the King has a man-o-war at home he lands 3 to 6 men at one of our first ten ports. He goes where many people and many Tories are and few fighting men; the town's muskets, units and
  fort say how many men it takes, and he passes over a town he has too few for. The ship takes the square of the sea with the most land to step on, and whoever is there; the men take empty squares beside the town, or else those
  with the fewest people, who are lost (@SEIZURESEA, @SEIZURELAND). When no ship is at home one goes back for more. PORT: that takes until the next turn that 4 divides, and he builds one if he has none left; cavalry and guns do not come alone; nobody comes when the table of units is full.
- AMIGA: what the war tells in boxes. The Declaration (hunk 70 +$1AA8), how to ambush and who may help (hunk 49 +$BA2), each landing and each unit of ours it takes (hunk 70 +$F40, +$63C), a Tory uprising, and how the war
  is won, the first time we take a town in it (hunk 86 +$3130). PORT: the towns' men who join the Continental Army are told of as news, not in a box for each town; ships lost at sea when the war begins are "captured at sea" too.
  The boxes about the Declaration are read before the turn ends; who has landed (or attacked by surprise) is told before the turn's battles and questions.
- AMIGA (hunk 70 +$740, @TORYUPRISING): a turn when nothing can land, loyalists take up arms round the town with the most Tories and the least guard, once in each town: twice its Tories and a few more by level, less its defenders.
- AMIGA (hunk 79 +$5FA): he gives up when he holds no town, has fewer than 4 to send (all his cavalry count as one, and so do his guns), and has none here, or fewer than 8 if he has ever held a town of ours. He wins with nine
  tenths of the people, or with all our ports.
- AMIGA (hunk 79 +$7D4, @WARN1 to 3): a warning when we have fewer than 3 ports, when the King has 80% of the people, and when we have fewer than 3 towns (the last of these that is so). PORT: told again only when the number changes.
- PORT: odds of 1 to 2 or better make his men attack (tools/combat.py rival_turn), and they march on any town; anger of 50 for a tribe to side with the King; the fall of 1849 as the end (@SOONRETIRING1).
- AMIGA (hunk 70 +$17CA, +$16BE, +$1230; hunk 49 +$A48): the powers are compared as we declare: 3 for a ship, 2 for a town, 1 for each of their people. The weakest is out of it, the strongest hires out mercenaries, and the one between
  joins us (@INTERVENTION) after 2000 liberty bells and 1500 more for each level of difficulty. How much it sends depends on its people, soldiers, frigates and privateers and on the level: each turn a man-o-war brings at most 2
  cavalry, 2 guns and for the rest infantry (@INTERVENE), to a port of ours taken at random, the bigger the likelier.
- PORT: the other powers' units go home and their towns stand still, to make room in the table of units.
- MANUAL: on the first turn each town where at least half are for us musters veterans into the Continental Army, more where more are for us (AMIGA, hunk 70 +$1CB8: of its people, (percent - 50) / 50, at most half, at least one): first soldiers in
  the town, then veterans at work, who take 50 muskets each (TABLE: @CANTMOBILIZE; src/rally.c).
- MANUAL: in the war the King's troops attack towns with 50% more, ours too once help has come, and the attacker of a town has as many per cent more as people there are on his side.
- AMIGA (hunk 70 +$1B34, @KINGBUY; src/army.c): before the war the King puts 10 gold aside each turn and 8 more for each level of difficulty; twice that from 1600, and twice again from 1700 and from 1750. With 1800 he
  adds the unit his army lacks most (a third as many cavalry as regulars, a quarter as many guns, a man-o-war for every ten), and it is told.
- MANUAL: men-o-war attack ships and blockade ports; smugglers pay custom houses half.
- AMIGA (hunk 70 +$1F18): in the war, one turn in three when no help is still to come, the strongest power offers 2 to 4 infantry and a cavalry or a gun, if there is the gold: (600 to 1200, and 200 for each level) for each unit
  and one more. PORT: they come to our biggest town at once.

## Implemented: tools/score.py = src/score.c (the Colonization score)
- MANUAL (the 1994 manual, "Scoring"): the points for citizens, fathers, gold, rebels, burned villages and bells after foreign intervention; the score doubled for independence before any other power's, half as much again after one, a quarter after two. TABLE (@SCORE, @EXPLOITS): what is named after you.
- PORT: a convert counts 1; people outside towns count as those in them; never below 0; the rating (score x (difficulty + 1) / 12 per cent) and an honour for each 5 per cent.
- Not in: more points for declaring early (the manual gives no figure).

## Saved games: src/disk.c (tools/disk.py is the reference of its keys)
- AMIGA (@GAMEOPTIONS, hunk 64): Autosave writes a file of its own at each turn. Not in: writing to the card stops the music.
  When the card cannot be written it says so and is switched off.
- Not the Amiga's format. A header ("COLN", version, turn, which map), every variable in the list in disk.c, a check sum; about 22 KB. Raise SAVE_VERSION in game.h when the list or a size in it changes. Version 2 added the rivals' gold at the end; version 3
  the War of Independence. Version 4 the villages burned, 5 the squares seen (an older game shows the whole map), 6 the tribes' wars with other powers. Older games can still be loaded: the rivals start with no gold, the King with his first army.
- A new variable that must last from turn to turn has to be added to that list: tools/play_check.py loads games into a fresh copy of the program and plays on, which shows most omissions.
- `tools/game_check.py disk` does it on the emulated Next under the real NextZXOS, with a power cut, on a copy of the SD card image.

Also known from the game's files, not used: the BUILDING table's last column is upkeep in gold a turn (message UPKEEP: unpaid, buildings work at half). It is left out on purpose: the 1994 manual, which describes every building,
never mentions it, so it was probably dropped from the original, and the saves cannot tell; CLASS prices (300 petty criminals
... 2000 educated elite).

## Implemented: tools/sight.py = src/view.c see() and look() (the hidden map)
- MANUAL: unknown land looks like "one large ocean"; what has been seen stays visible; other powers and tribes are hidden until met.
- SAVE (the fourth map layer's high nibble, a bit for each power; counted away from towns in nine saves): everybody sees the squares next to him (all of 3368). Ships see the sea two squares off (750 of 750), scouts the land (814 of 814);
  the other element at that distance is not always known (368 of 386, 91 of 114), so it is not in sight. The start is England's own bits.
- SAVE (the high nibble of a unit's fourth byte: who sees it): 558 of 564 units next to somebody of a power are seen by it, most of those farther off are not. PORT: a unit shows exactly while its square is in sight.
- TABLE (Pedia): de Soto and Coronado. PORT: de Soto adds one square, of the unit's own element.
- MANUAL: a chief's tales reveal "vast areas". PORT: 6 squares round his village.
- PORT: the edge of the map, never marked in the saves, is seen like the rest. A town that has been seen shows its state of today, not of the day it was seen. The computer's powers do not need to explore.

## Implemented: tools/envoys.py = src/envoy.c (scouts at foreign towns, and the Foreign Affairs report)
- TABLE (@SCOUTCOLONY, @PEACE..., @WITHDRAW ..., @GIFTS, @THREATS, @PROVOKE, @SMITEEUROPE ...): what a scout can do at a foreign town, what can be asked of a mayor and what he may answer; a scout who is caught leaves his 50 horses there;
  none of it in the War of Independence.
- MANUAL: the answers depend on how strong the two powers are; the report has who is at war with whom, and with de Witt the towns, people, average town and military, naval and merchant strength of each power.
  AMIGA (hunk 82 +$2DE8): the Rebels and Tories of each power that is not yet free are known without him.
- PORT, as the files give no figures: strength is the attack of soldiers and guns ashore. Forces beside our towns go home for nothing when we are more than twice as strong, for 150 gold each when more than half as strong. A gift is a
  quarter of their gold, 50 to 1000, once in 16 turns, from a power less than half as strong. A weaker player who threatens risks war (1 in 4). War on another power costs 750 gold and 50 for each point that power is the stronger, and
  lasts at least 16 turns. A scout is caught 5 times in 16, a seasoned one 2.
- Foreign towns opened with Enter before; the game's own way in is the scout.
- TABLE (@SMITEINDIANS): they can be paid to attack a tribe. PORT: one with a village within 8 squares of a town of theirs, for 100 gold times its level and one, times the difficulty level and one; for 20 turns.

## Implemented: tools/newland.py = src/newland.c (new worlds)
- TABLE (GameENG @CLAND, @CCONT, @CTEMP, @CCLIM): land mass, land form, temperature, climate, three answers each; "a New World" is the middle answer to all.
- SAVE (America, measured): what grows at each distance from the equator, the amount of land, the villages of each tribe, no prime fish 3 squares or more from land. The prime resources are the game's own pattern, begun at
  another place. A region is what is joined on all 8 sides: the save's own numbers, exactly, but for the edge of the map and one square.
- MANUAL: polar ice north and south; the sea lanes east and west lead home.
- PORT: how the land, mountains, rivers, tribes and lost cities are drawn (we know nothing of the original's method), and Arid/Wet (kinds of the other sort are drawn again once).
- PORT (voyages): the others' settlers prefer coasts their ship can sail straight to: 13 to 26 towns between them at turn 195 in 12 trial games.
- Saved games are as before: the seas and regions are worked out again when a game is loaded.

## Implemented: tools/start.py = src/start.c (the start of a game, difficulty, nations)
- TABLE (@DIFFICULTY, @COUNTRY, @HOMEPORT): five levels, four nations with their ports. Every rule with the difficulty in it follows the level chosen; the scenario is a game at Conquistador.
- TABLE (GameSmallENG @NATION0B ... @NATION3B): England 2/3 of the crosses; France half the alarm (with Pocahontas a quarter: PORT); Spain 50% against villages; the Dutch, prices that fall slower and recover faster (how
  much is PORT: half, and twice). The computer's English and French have theirs too; its Spanish and Dutch do not. MANUAL: the Dutch start with a merchantman.
- MANUAL: a ship with a soldier and a pioneer to begin with; any colonist but a convert founds a town.
- AMIGA (hunks 52, 54): the ship starts at the west side of the sea lane in row 14, 28, 42 or 56, drawn by lot; in a new world in row 28 or 42. The French pioneer is a hardy one. The Spanish soldiers are veterans, and so
  are anybody's as Discoverer or Explorer.
- PORT: 1000 gold for a Discoverer and 300 for an Explorer, the names of the towns (from the Amiga saves, by nation) and their order.
- PORT: the others' first ship is free, and so are settlers while a power has fewer towns than one for every 16 turns gone by, up to 8 (13 to 15 towns between them at turn 195 in our trials).

## Implemented: tools/orders.py = src/orders.c (go to, sentry, trade routes)
- MANUAL, TABLE (@ORDERS, @TRADE, @UNITOPTIONS): go to a town or a place, or to Europe; sentries are passed over, board ships that leave their town, wake when a foreign unit comes next to them; trade routes for ships and
  wagons with four stops and six goods each way. SAVE: twelve routes.
- PORT: the way with the fewest squares, by road first among equals, round what is closed; ships call at no port on their way. Orders are carried out when given and as each turn begins. How much is loaded, passing over a
  stop that is lost, a sentry's sleep aboard. A route has a number, not a name.
- TABLE (@OVERBOARD): a ship throws cargo away, a hold at a time. MANUAL, TABLE (@SUREDISBAND, @DISBANDSHIP): a unit is disbanded for good, after a question, but not a ship at sea that carries units. PORT: what it
  carries is lost; the King's frigate, disbanded, lowers no tax.
- TABLE (@ORDERS) only names pillage, and the manual does not mention it. PORT, all of it: whoever can attack, ashore and outside a town, destroys the plowed field on his square, or else the road; it ends his turn; not beside
  a town of a power we have peace with. The others do not pillage.
- TABLE (@ABANDON, @ABANDON2): a town whose last colonist leaves is gone, with all it has. MANUAL: from 1600 on the game ends when you have none. PORT: O twice; not with a ship in port; not with a stockade (it needs three).
- AMIGA (hunk 95 +$12C, @SIEGE): in a town under siege nobody may leave his work except as a soldier or a dragoon. A town is under siege when the enemy is the stronger in the town and on the eight squares around it: the
  defence strengths of all units there are added up as in a fight (hunk 88 +$44), ships only at sea. The enemy are the powers without a treaty with us, and the King's men; the natives do not count. src/siege.c, and besieged() in tools/game_ref.py.
- MANUAL: G with a ship lists the ports she can go to, and home in Europe. PORT: nobody aboard is asked for orders unless there is land beside the ship.
- Going to a foreign town or a village by order is "go to a place", with the place chosen on the map.

## Implemented: tools/braves.py = src/braves.c, src/demand.c, src/worth.c, src/heresy.c (what braves do)
- AMIGA (hunk 89 +$2DC): a brave looks at the squares round him and attacks what is worth most. One who has come for a visit to a town attacks nobody there, unless his tribe is at war or his village above 127. Towns are safe from a tribe below 75 whose village is below 128. Outside towns there is danger from 26 for the tribe and 32 for the
  village, and earlier for a man, a gun, a loaded wagon train or a treasure that is alone.
- AMIGA: he visits a town whose people are as near to his village as half their number, when he has not for some turns (more the farther it is and the more people you have). In his village he takes muskets and horses. A tribe at
  war comes to your nearest town on its land, however far; an angry village alone goes 3 squares.
- AMIGA (hunk 94 from +$4C0), the visit: a tribe that is short of food may beg for half of yours. A calm one brings something. Otherwise he demands what is worth most in the town, at most 100 tons, now and then half of that.
  Handing it over calms the village and the tribe, by its worth; refusing makes the village angrier by 128, so that it attacks. Muskets and horses arm him. Gold is never demanded.
- AMIGA (hunk 89 +$1AE8): in the War of Independence a tribe of 25 or more may side with the King, once: muskets, horses, and your missions burn. PORT: the muskets are 4 for each village or musket it has, whichever is more. The
  program takes whichever is less, which gives nothing to a tribe without any.
- PORT: one question a turn, the next brave waits; an attack outside a town must be worth more than 10 points; a "surprise raid" is only told in peace, and not with Turn Reports off.

## Implemented: tools/tribes.py = src/tribes.c (what the natives ask for; missionaries; tribes against other powers)
- TABLE (the game's messages): demands for goods as reparations, begging for food, a complaint, a declaration of war; a missionary asks a tribe to attack a power for gold, or denounces another power's
  mission (its converts burn it and erect yours, or burn your missionary); the other powers' missionaries do the same; spies report raids on other powers' towns.
- MANUAL: a foreign mission makes a village more alarmed at everybody else, an own one less; Jesuits are better at all of it. SAVE: a village keeps the power whose mission it has.
- AMIGA (hunk 94 from +$4C0): a brave who meets a wagon train of yours, when his village is as angry as for a demand, wants all that is in its first hold. Handed over, it soothes the tribe by its price in Europe;
  if not ("Circle the wagons"), the village is angrier by 128. PORT: only when the brave is beside the wagon train after his own turn, not the other way round.
- AMIGA (hunk 89 +$47C2): a tribe's price for a war grows with its anger at you, its braves, villages, muskets and horses; the French pay two thirds; your missions there, an expert missionary and a capital lower it; at least 500
  gold. Hunk 89 +$21CC: a mission is denounced with a chance from what each village of the tribe holds against the two powers. Rival missionaries pay a tribe the same way to attack you; it is then at war with you at once.
- PORT: a war between a tribe and another power lasts 80 turns divided by the tribe's villages (5 to 60); rival missionaries come 1 turn in 8, to villages within 8 squares of their towns.
- One question or report a turn; a tribe that declares war while another matter is up says so the next turn. Missions of other powers are founded without a missionary walking there.
- PORT: a power at war with a tribe strikes back every 8 turns, without a march: its soldiers' attack (at most 60) against the size of the village and the level of the tribe; the village loses a size, or burns (which is not
  counted against the player's score).
- MANUAL: a convert who is not put to work in a town goes back to his tribe after 8 turns. (@INDIANSLAVES, frightened people who flock to a mission, is the convert that a won attack may bring.)
- AMIGA (hunk 89 +$4906, hunk 90 +$136): a rival does nothing about it when you have paid a tribe to attack him; only the tribe's anger at him rises, by 100.

## Implemented: tools/king.py = src/king.c (what the King does besides taxes; the other powers' independence)
- AMIGA (hunk 96 +$5F68, @KINGNEWWAR): he goes to war when the turn times the level and two is 800 or more, you have peace with somebody and no war with anybody, and it is not a turn of a new tax. A number from 0 to 80, less 20
  for each power you have peace with, must be no more than the level. Free powers do not count. He gives 100 gold for the level and one, and 25 for each point their soldiers outside their towns are stronger than yours, at most
  500 for 5 less the level; and a veteran, one more for every 8 points, at most 6 less the level, who wait on the docks in Europe. MANUAL: with Franklin he starts no wars for you.
- AMIGA (hunk 79 +$3A0, hunk 36 +$41E, @KINGFRIGATE): every 8th turn he offers a frigate when you have none, and a foreign frigate is within 5 squares of a town of yours, or a privateer near more than 3 of them. She sails from
  Europe at once, and the tax rises by 10, which can be refused with a party like any other rise. PORT: 5 squares in a straight line; the original wants a way by sea.
- AMIGA (hunk 79 +$9CE, @OTHERMIGHT, @OTHERLESS, @OTHERGRANTED): a power is free when it has 40 rebels, and 10 more for each level below Viceroy. From 20 fewer on you are told whenever there are more than you were last told of;
  and when there are more than 5 fewer. A free power makes peace with everybody.
- PORT: how many rebels they have: those in their towns, and as many per cent of their people as 2/5 of the turns after 100, as their Congresses are not followed; at most 100 count. One power a turn. A free power gets no more
  ships from Europe.
- AMIGA (hunk 70 +$260, @SUCCESSION): when you declare your independence, the weakest of the other powers cedes its towns, units and missions to the next one, which is the one that may join you; once in a game. PORT: not if it has
  no town.
- In saved games of before version 9 nobody is free yet; in those of before version 19 you have not been told how many rebels anybody has.
- @KINGMERCY, a lower tax when his frigate is lost, is in the game's files, but the Amiga's program never uses it.
- Not in: an audience with the King (@KINGFUND, @KINGLOWER ...). The Amiga's program has the code for it (hunk 96 +$4AB6), but nothing calls it, and its first two texts (@AUDIENCE, @KINGGOAWAY) are not in the game's files, nor in the PC's.

## Implemented: src/ui.c (the mouse, the menus and the keys; checked by tools/ui_check.py and tools/mouse_check.py)
- MANUAL: the Amiga's keys on the map: W wait, Space no orders, F fortify, S sentry, B found or join, P clear or plow, R road, G go to, T trade route, O overboard, E Europe, V view, M move, C centre, A activate, Shift P pillage,
  Shift D disband, the number pad moves; the mouse: a click beside the unit moves it, a held button is go to, the right button looks round; in a town and in Europe people and goods are carried.
- PORT: Sym Shift 2 to 9 and 0 for the reports, as there are no function keys; N ends the turn; Q takes up gear; the letters in a town and in Europe; what a click on a colonist or a list does; the bar in the border.
- TABLE (MenuENG.txt): the zoom levels are 15, 30, 60 and 120 squares wide, Z in and X out, H for the hidden terrain, and a list to find a colony. PORT: ours are 16, 32, 58 and 58 (all of the map) wide; the zoomed out map is only
  to look at (Esc: back, a click: look there), and the two farthest levels leave out coasts, roads and resources. Towns, villages and the player's units are squares in their nation's colour.
- MANUAL: on a town's screen muskets, horses and tools are carried to a colonist, who takes them up, and people to where they work, out of the town and in again. tools/combat.py by_hand() = the end of src/pioneer.c. PORT: what the
  screen looks like; to the warehouse hands everything back; to the church makes a missionary; to a ship is sentry; carrying gear to somebody in the town sends him out with it, if he may leave.

- The menu of jobs (src/menu.c, job_yield() in src/economy.c; the Amiga's program, hunk 95 from $39A4): the jobs whose building stands, "here/best" for the fields, then the trades outside for which there is gear, and "(CLEAR
  SPECIALTY)" (@LOBOTOMIZE). PORT: a job indoors that has its three people is not listed; he goes to the best square too when nothing of the kind grows on his own (there he would make nothing); the gear is not named with its
  price in goods on every line; a second page only when 21 lines are not enough. ui_check.py compares every line with tools/economy.py.

## The look: src/wood.c, src/menu.c, target/zxn/letters.asm (made by tools/letters.py and tools/screens.py)
- The planks are the Amiga's WoodTile.ss, the letters its own font (Fonts/fontintr/9), white with a black shadow, each as wide as it is; reports and lists are in the 4x8 font. What somebody says or asks is a box over the
  map, or over the town, as high as its text; the map is drawn again only when the box gets another size. It is drawn twice, the first time unseen, to know how high it is; what is higher than 22 rows is written in the small letters.
- The title is OpenMenu.pik's ship; it and the victory picture (Win.pik) are at the end of the .nex, behind the sounds, 49152 bytes each, and read from there. The victory picture is not shown yet.

## Implemented: src/reports.c, src/pedia.c (the advisers' reports and the Colonizopedia; tools/pedia.py packs the texts; checked by tools/text_check.py and tools/ui_check.py)
- The Amiga's program (hunk 82) has what each report shows, and its pictures are the game's own icons. SAVE: a power's block has at 0x7C the gold each good has brought (sales less the tax, less purchases): `income`,
  kept since version 11 of the saved games; it is 0 in games saved before.
- TABLE: the Colonizopedia's texts are the Amiga's (PEDIA files); the figures come from the tables the game plays by, so they are what happens in this port.
- PORT: the twelve entries under Miscellaneous are our own words, as the Amiga's files have only their titles; who thinks of emigrating is in the Religious report; lists are read by pages.

## Implemented: src/woodcut.c (reference: tools/woodcuts.py)
- PORT: the woodcuts are not kept in the memory: they are at the end of the .nex, after the title and the victory picture, or on the Aquarius+'s disc, and read when one is shown.
- WINDOWS (the Amiga's program): a picture the first time that: a ship is next to land; a colony is founded; a tribe is met (the Aztecs and the Inca have their own); the Pacific is sighted; a village is entered; the Fountain of
  Youth is found; a ship reaches Europe with cargo; another power is met; a colony is raided; a colony burns; and at the declaration of independence. The file has one more (COLONY DESTROYED) that nothing shows.
- SAVE: the word at 0x9A has a bit for each that has been seen. The settled America begins with four seen, as in its save.
- SAVE: the Pacific is the water with no land to the west of it in its row, but for the edge of the map (1309 of 1309 squares in Colony00, 01 and 04, and no others). PORT: it is sighted from a square beside it.
- Since version 10 of the saved games; in an older one those four count as seen.

## Implemented: src/music.c, target/zxn/player.asm (made by tools/music.py and tools/modules.py; checked by tools/music_check.py)
- The Amiga's tunes are Col3.mod to Col32.mod, four voices of samples packed by The Player 4.1A; its own player, Snd.bin, says what the effects do. tools/modules.py reads and plays them.
- PORT: they are arranged for **two AYs**, which the Next and the Aquarius+ both have, so that both can play the same data; only ay_chip and the two ports in player.asm are the Next's, and the pitch differs by the
  clock (1.77 or 1.79 MHz).  Each of the four voices has its own channel, on the Amiga's side of the stereo; the two middle channels have the other notes of a recorded chord, and the noise of drums.
  Pitch and loudness are measured from the samples.  The drums' samples are a tone near 95 Hz with a little noise when they are struck, and so are ours.
- TABLE (the program's hunks 9, 65, 66): which file each tune is, the 26 pieces of background music, and the moods. In peace any of 12, 1 time in 9 a march; at war for independence the other way round. A mood bends the next choice.
- WINDOWS: what sets a mood or has a tune of its own goes by the text, the face or the woodcut on the screen: what_then[] and cut_music[] in music.c. The Spanish and the Dutch have a fanfare each, the others none.
- @PICKMUSIC, @SOUNDOPTIONS: the Music line of the Game menu. "Nightingale" is left out: in the Amiga's game it plays Smoky Tune's file. PORT: a second's silence between tunes; the two switches are not saved.
- The player runs from the frame's interrupt (the Next's hardware mode 2), so the music goes on while the computer's players move. It stops while a file is open.
- Not in: the music while a new world is made.

## Implemented: the sound effects, src/music.c, target/zxn/sounds.asm (made by tools/sounds.py; checked by tools/sound_check.py)
- TABLE (the program's calls of its hunk 66): 21 of its 23 samples (64.8 to 93.8), all played at 8287 a second. A new one takes the place of the last. Which is for what: fight_sound(), news_sound[] and sound_frame() in music.c.
  A fight begins with a cannon (ships and artillery), hooves (scouts and all cavalry) or muskets, and ends with a sound of its own when the attacker wins; ships are hit or sunk; each kind of raid has one; and so have a scout who
  is killed, a missionary who is burnt, the tea party, a new town, a finished building, digging in, taking up horses in a town, a wagon train that arrives, and victory.
- PORT: a fight is told at once, so its two sounds follow each other, the second after 1.2 seconds. Of what a turn has brought only the most important thing, the one that is told, is heard. Not in: 68 and 69 (a unit enters
  the place it has taken), and the hammers when a ship has been repaired, which is not told here.
- They are packed to 4 bits a sample at the end of the .nex, after what is loaded: its loader leaves it open for the game (a field of the header), which reads each when it is wanted; the longest have fewer samples a second (5600 at least) so that each fits in 16 KB.

## Implemented: src/fame.c, target/zxn/restart.asm, assets/common
- WINDOWS (@LANDHO, @COLONY, @RENAMECOLONY; NamesENG @LEADERNAME; HallFame.dat): the leader, the land and each new town get a name, with one offered; the leader's surname is in the honour of the final score.
- WINDOWS (@RETIRE, LabelsENG): retiring; the hall of fame has five entries, by rating: the name, President (the war is won), General (it was declared) or Leader, nation, year, score, rating. After a won war there is a picture (Win.pik).
- WINDOWS (@CARGOLOAD, @CARGOUNLOAD): L and U on the map.
- PORT: names have at most 23 letters, a town's 15. They are saved since version 12 of the saved games. The game begins again by reading its own file once more, which is still open.
- TABLE (the Amiga's program): a box of its own (src/tales.c) for a scout who is seasoned now (hunk 89 +$414E), a pioneer without tools (hunk 62 +$1E0), a repaired ship (hunk 79 +$2DA), a lower tax (hunk 96 +$6422), a tribe that is
  gone (hunk 89 +$27E), and rebels in all the colonies at every ten per cent, up or down (hunk 70 +$2328). PORT: whom the King has beaten comes from the turn.
- TABLE (hunk 15 +$17F4): no town on mountains, at sea, or next to another town, anybody's; he is asked first where there is no ocean, and at the two lowest levels where fewer than 4 squares are of use (a prime resource counts as one more)
  or none is forest. PORT: no town in the arctic either; the questions stay away with the hints off, and are not asked from the O menu.
- TABLE (hunk 89 +$39FA): a wagon train that comes to trade with a tribe of anger 75 or more: a number from 0 to 500; up to the anger she is lost, up to twice the anger sent away, else let in with a grudge.
- assets/common is what tools/mkdata.py makes of the Amiga game. It is in git, so that `make zxn` needs nothing of the Amiga game; most of the checkers do (the save Colony04.sav, and the texts).

## Implemented: src/slide.c (units slide from square to square; checked by `tools/aq_check.py moves` and `tools/game_check.py moves`)
- PROGRAM (hunk 47 at $7DE, hunk 31 at $1090): a unit's step is shown when it is the player's, or when the option for it is on and its new square is next to somebody of the player's. The view goes there, and
  the unit slides a pixel at a time. A new game has "Show Indian Moves" and "Show Foreign Moves" on and "Fast Piece Slide" off.
- PORT: "in sight" is the map's own rule (view.c). The slide is a hardware sprite, 2 pixels a frame, or 4 when fast; the view waits 12 frames after it has gone somewhere else. "Show My Moves" is not in the
  Amiga's menu. Attacks are not shown, except that a unit walks into a town it takes. Drawing a move does not change the game: nothing is discovered while a unit slides.

## The people's pictures
- TABLE (the program's hunk 31): in a town, and wherever else somebody is without his gear, a hardy pioneer, a veteran soldier, a seasoned scout and a missionary are shown on foot (Icons.ss 58 to 61), and a convert is 66.
- TABLE (the same): on the map a colonist is drawn by his trade; a soldier, pioneer, missionary, dragoon or scout who is no expert at it has another picture (73 to 77) than one who is (101 to 105); a damaged gun has its own (65).
  The same for other powers' units. src/view.c picture(), tools/terrain.py unit_picture(). PORT: units have a black line round them, which the Amiga's have not, so that they show on forests and mountains.

## Implemented: src/lane.c (reference: tools/lane.py)
- WINDOWS, TABLE (@SAILHOME): a ship on the sea lane that goes on east along it, or off the map, is asked "Shall we sail for Europe?"; "no" and it makes its move. A ship under standing orders is not asked. In the War of Independence it
  is told that nobody sails (@EUROPENOTLEAVE).
- TABLE (@LANDFALL, @LANDFALL2): a ship with somebody aboard who can move, that goes against the shore, is asked "Shall we make landfall?" (at a river: the ships cannot go up it). "Stay With Ships" comes first. With "Make Landfall" all
  aboard wake and the first goes ashore; the others have their own turn.

## Implemented: src/signs.c (what the map writes over its squares; checked by tools/play_check.py and tools/scroll_check.py)
- TABLE (hunk 31 +$D84): a town's name and number, and the number's colour: white, green with a rebel majority, light blue when all are rebels. PORT: the name is left out of squares where somebody stands and is at most 16 letters;
  the Amiga shows another nation's town as the player last saw it, here it is as it is now.
- TABLE (hunk 31 +$7F4 and hunk 90 +$450, the rule by which villages grow angry): one "!" for each 4 of the trouble, the last one dark when there is little left over; the colour is the village's anger / 32, or red when its tribe's is 75 or more. A tribe's capital has a gold star.
  Another power has one "!" in its colour. A cross is a mission. PORT: 4 marks at most, worked out at the end of the turn and when a game is loaded.
- TABLE (hunk 54 +$1AB2, @NATION0A to @NATION3B in GameSmallENG.txt): the two pages about the nation when a game starts (src/start.c). The file's "An Audience With The King" is not shown: the Amiga's program never asks for it.

## Implemented: src/hints.c, src/news.c (nothing here changes the game)
- TABLE (the program's hunk 96, @PRICEUP, @PRICEDOWN): prices that have changed in Europe are told, but not in the War of Independence. PORT: all in one box, when the map is next there.
- TABLE (@TUTORIAL4 to 19; src/tutor.c, where the places in the program are): the other hints, each once in a game, for the unit that is chosen: a ship with nothing aboard, a pioneer, a soldier (turns 1 to 20), a colonist in a
  town (to turn 40), one without a trade when a tribe has been met and is not at war, a pioneer beside a town where a road, a field or a clearing would do (a clearing from turn 17 on, if the town has no open fields and two forests),
  a convert; after a turn: the first emigrant, another 100 tons of a cargo in a port; in a town: when it is first opened, food is short, 3 people and no stockade, a ship in port; in Europe: the first time, and when there is not gold
  for 100 tons. PORT: one at a time in a town, as it is opened or something changes; none in the War of Independence; the words are changed where our screens differ.
- TABLE (hunk 15, @TUTORIAL1 to @TUTORIAL3): three hints, once in a game and only before the first town: the ship is at sea on the first turn; land has been found; a pioneer stands where a town would do well (a prime resource, enough food, the coast).
- TABLE (LabelsENG: "Continue turn.", "Zoom to colony.", "Zoom to Europe."): what happens in a town is told with a way to go there. PORT: the Amiga has a box for each; here they are one list. The Amiga tells of
  every good but food each time it reaches another 100 tons or fills the warehouse (hunk 93). PORT: only of goods made to be shipped, once, when the warehouse becomes full of one; tools or lumber went up and down
  and were told again and again. "Waits for tools" and "no pupils" are told once while they last.

## The calendar (src/game.c para_date(), src/visit.c tidings(), src/revolution.c draw_end())
- TABLE: two turns a year from 1600, Spring and Fall (@TIMECHANGE); he retires in 1800, or in 1850 when the War of Independence goes on (@SOONRETIRING0, @SOONRETIRING1, @RETIRING, @RETIRING2); without a town he
  is called home (@LOSENOCOLONIES).
- PORT: the warnings come ten years before. Two figures that grew with the turns now stop: the others' towns lose at most half of what they sell, and the support for the other powers' independence rises by 100% at most.
- PORT: the turn is two bytes since version 14 of the saved games. The games of older versions load, also those which would have ended at turn 200.

## How the map is drawn (tools/terrain.py square(), src/view.c)
- TABLE (the Amiga's program, hunk 73): a square is its ground, the fringes of its neighbours' ground over its four edges (12 pictures for each kind of terrain, of which these four are used), then forest, plowing, hills or mountains, river, coast, what grows there, road, and who is there.
- TABLE: the coast is drawn on the sea's squares, not the land's. A sea square with land beside it has that land's ground (without its trees), and over it the sea: four quarters, each by the two sides and the corner it lies between, or one of four large bays where the land is on two sides. A land square's fringe towards the sea is that of the land on the sea's other sides.
- TABLE: hills join hills and mountains mountains, not each other; rivers join squares with a river, and a sea square at a river's mouth has the river's bits, and a mouth. A river that joins nothing is drawn as a crossing. A desert's trees are scrub, a tile of its own, and forests do not join it.
- TABLE: what nobody has seen has a picture of its own, a darker sea, with the fringes of the seen land over it. As on the Amiga the edges of what is seen tell a little of what is next to it.
- PORT: the rivers of new worlds mark the sea square they end in, as all of America's do.
- tools/ss.py: a sheet's picture may leave out planes: code 2 is a plane that is always set, 3 one that is never. (These were the wrong way round until 2026-12-29: orange hills, light squares in the sea, a blue and white tobacco leaf.)
- tools/map_check.py compares the two on every square of America and six new worlds.

## What is dragged (src/drag.c)
- As on the Amiga, what the pointer drags in a town or in Europe (a good, somebody, a ship) is seen in the arrow's place until the button is let go. It is the picture that slides over the map (src/slide.c). PORT: it is seen once the pointer has moved 4 pixels: less is a click.

## How much, flags, the date and white words (src/amount.c, src/game.c, src/wood.c)
- MANUAL (@TUTORIAL18) and TABLE (@HOWMUCH1, 2, 4 and 5; hunks 95 and 96): with Shift held while a good is carried, the game asks how much is loaded, unloaded, bought or sold; else it is up to 100 tons. PORT: Shift with L and U does the same;
  when buying, the most it offers is also what there is gold for; and it says "how many" of what is counted (tools, muskets), where the Amiga always says "how much".
- TABLE: the date always has its season, Spring until 1600 (@SEASONS). Every unit has a flag with the letter of its orders, "-" for none (@ORDERS, hunk 31), black on the light flags. PORT: of the rivals only F is shown, white on the dark flags.
- TABLE: what is between { and } in the game's texts is white, the rest light brown.
