# Colonisation (ZX Spectrum Next prototype): how to play

Build: `make zxn` (needs z88dk on the PATH with ZCCCFG set, and `make assets` once for the art) -> `build/zxn/colonisation.nex`.
Run: `jnext build/zxn/colonisation.nex`, or copy the .nex to a Next.

At the title (W, X choose, B does it, Enter goes back):
- **A new game in America**: how hard (Discoverer to Viceroy), then your nation. The English need two thirds of the crosses for an immigrant, the French alarm the natives at half the rate, the Spanish are half as strong
  again against native villages, the Dutch have steadier prices and start with a merchantman. You begin on the sea lane with a ship, a soldier and a pioneer, and have seen nothing. The other three nations arrive in the
  first turns and go on founding towns. The land and its native villages are those of the Amiga game's America.
- **A new game in a New World**: the same in an imaginary world, another one each time. It takes 2 or 3 seconds to make.
- **Customise a New World**: first say how much land there is (Small, Normal, Large), its form (Archipelago, Normal, Large continents), the temperature (Cool, Temperate, Warm) and the climate (Arid, Normal, Wet).
- **An America already settled**: England at Conquistador in a game of the Amiga's (the save Colony04), with 38 towns there from the start.
- **Load a game**: one of the three saved ones.

| Key | What it does |
|---|---|
| Space | select the next of your units that has movement left (the view follows it; a gold frame shows it) |
| W E / A D / Z X C  and Q | move the selected unit (into a native village: visit it, see below) north, north-east / west, east / south-west, south, south-east, and north-west (the letters round S make a compass) |
| B | the selected colonist, soldier, missionary, dragoon or scout founds a colony where he stands, and what he carries goes into its store (a pioneer does it by O, "Found a town here", as his B is a road); in one of your colonies, a colonist, soldier, pioneer, missionary, dragoon or scout settles there and hands in his muskets, tools or horses; a ship on the sea lane (the lighter, speckled water at the map's east and west) sails to Europe; a pioneer outside a town builds a road |
| S | the Europe screen (below) |
| L | the Continental Congress: the bells so far, who comes next, who has joined (Enter or L closes it) |
| G outside a town | the selected pioneer clears the forest off his square, or plows it when it is open |
| G with a ship or wagon train | go to: the towns she can reach, and for a ship your port in Europe |
| G in a town | the selected colonist, soldier, dragoon, scout, pioneer or missionary, in one of your towns: takes up the next of these there is gear for (soldiers 50 muskets, dragoons 50 horses too, scouts 50 horses, pioneers 100 tools, missionaries a church) and hands in what he had |
| U | the selected unit digs in: harder to beat, and passed over by Space. To wake him: Enter, the cursor on him, U (this also stops a pioneer's work) |
| O | orders for the selected unit: go to a town or a place, Europe, sentry, a trade route. With nobody selected: the trade routes. On a town's screen it still sends a colonist out |
| T | end the turn |
| (nothing selected) the direction keys | move the map cursor (a white frame; the map scrolls when it nears the edge); the status line says what is under it |
| Enter | on a colony: open its colony screen (below). With a unit selected, Enter lets go of it and returns to the cursor |

On the colony screen (your own colonies; others can only be looked at):

| Key | What it does |
|---|---|
| Space | select the next colonist (gold frame or gold line; the top line says his job and what he makes) |
| a direction | send him to work that square; again: on to the next thing that grows there |
| T | send him indoors, to the next workshop that has a place (three to a building), or to teach in the school |
| O | send him out of the town: he stands there as a unit (G then gives him gear). With a stockade three must stay. O twice for the last one abandons the town, unless a ship is in port |
| P, twice | he forgets his trade and is a free colonist again, who can learn another |
| B | the next thing to build |
| S | with ships or wagons in port: the next one (bottom right, with its cargo) |
| G | the next good in the warehouse (gold) |
| L / U | load up to 100 tons of that good / unload the ship's first hold |
| U with nothing to unload | in a town with a custom house: sell the chosen good there, or stop (a gold mark on the good: it is sold) |
| Enter | close |

The left panel has the food left over each turn, turns to the next colonist, hammers, bells, rebels and what is being built (hammers so far / needed, and tools, red if short). In the
warehouse, white amounts are growing and red ones shrinking. After a turn the status line gives the most important news (+n: that many more things happened).

On the Europe screen (the docks' list, who waits on the docks, the chosen ship and its holds, and what Europe pays for each good):

| Key | What it does |
|---|---|
| W / X | up and down the list: recruit one of the three who want to emigrate, buy a gun or a ship, train a specialist (red: too dear) |
| B | pay for the chosen entry |
| Space | the next ship in port |
| A / D (or G) | the good (its line says what Europe pays / asks) |
| U / L | sell the ship's first hold / buy up to 100 tons of the good |
| L on a boycotted good (red) | pay the back taxes, 500 times its price, to end the boycott |
| T | the ship sails for the New World; whoever waits on the docks boards while there are holds free |
| S or Enter | back to the map |

A first voyage: sail the Caravel into a town (its people go ashore), put somebody on sugar, tobacco, cotton or furs, load what he makes, sail to the sea lane, press B, end the turn
until the ship arrives, sell with U, buy tools or people, and press T.

Rules (tools/game_ref.py is the reference; src/game.c the game):
- Movement is the game's own: diagonal steps, terrain costs from the unit and terrain tables, roads and rivers cheap, ships sail only on the open ocean (not inland lakes) and into
  coastal colonies, land units walk or step onto one of your ships to board it, a ship carries its passengers, other powers' and natives' squares are closed, except to those who attack.
- Anybody but a convert founds a colony on land that is not mountain, arctic, a village or a colony.
- The colonies run on the original's economy (docs/RULES.md). Each colonist eats 2 food; 200 stored brings a new colonist, who appears as a unit; with none stored and too little made, one
  starves. Lumberjacks fell lumber, carpenters turn it into hammers, hammers (and tools) into buildings and units. Docks are needed to fish. A warehouse holds 100 of each good.
- The map is hidden until somebody of yours has been near: what you have not seen looks like ocean, and the status line says "Unexplored". Everybody and every town sees one square round it; ships see the sea, and scouts the
  land, two squares off. Others' ships and people show only while they are in somebody's sight. A chief who tells of the lands around shows you a large piece of map; Coronado shows all towns, de Soto lets everybody see one square farther.
  In a game saved before the map was hidden, all of it is known.
- Scouts and foreign towns: step a scout towards a town of another power to meet the mayor, slip into the town to look round it, or attack. A mayor may first offer peace or want tribute; then you can ask him to take away the soldiers
  beside your towns, threaten him, or pay him to go to war with somebody else, or with a native tribe near his towns. What he says depends on whose army is the stronger. Scouts may be caught in a town, seasoned ones less often. Foreign towns no longer open with Enter.
- Standing orders: O with a unit chosen. It can go to one of your towns, or to a place you choose with the cursor (B sets it, Enter gives up); a ship can sail to Europe by itself. It goes on every turn until it is there, waits when somebody
  is in the way, and asks for orders when there is no way. A unit on sentry is passed over; it boards any ship of yours that leaves its town while there is room, sleeps aboard until the next port or until you steer the ship
  against the shore, and wakes when somebody else's unit comes next to it. U with the cursor on a unit takes back its orders.
- Also under O: "Pillage" for soldiers and others who can fight, on a square with a field or a road outside a town (the field goes first; it ends the turn; not beside a town of a power you have peace with); "Throw cargo
  overboard" for a ship with goods; "Disband", which asks first and cannot be undone. A ship at sea that carries people cannot be disbanded.
- Trade routes: O with nothing chosen (Enter lets go of a unit) lists them; there can be twelve, each with up to four stops, by sea (your ports and Europe) or by land, and at each stop up to six goods to unload and six to
  load. Then O, "Trade route" with a ship or wagon train. At a stop it takes 100 tons of each good on the list in turn until it is full; in Europe it buys while there is gold, so mind your purse.
- L, then G: the Foreign Affairs report, who is at war with whom; with Jan de Witt in the Congress also how large and how strong each power is.
- Schools: somebody with a trade can teach it in a schoolhouse (farmers, fishermen, trappers, lumberjacks, miners, carpenters, pioneers, scouts), a college (planters, the other craftsmen, soldiers) or a university (preachers,
  statesmen, missionaries): one, two or three teachers. It takes 4, 6 or 8 turns on end; then the first criminal, servant or free colonist of the town becomes a servant, free, or learns the trade. With nobody to teach, the teacher
  starts again. Free colonists who grow sugar, tobacco or cotton or trap furs sometimes learn that by themselves; criminals and servants very seldom.
- Europe: you start with no gold. Selling a good lowers its price in time, buying raises it; the King takes his tax from every sale, and from turn 30 on he changes it now and then. When he raises it, Enter pays; B holds a
  tea party instead: up to 100 tons of the good named go into the sea, that town rings as many bells, the tax stays as it was, and Europe stops trading that good. Churches,
  preachers and time bring emigrants for nothing: each needs more crosses than the last as you grow, and people left on the docks keep others away. A person takes a hold, like 100 tons
  of a good. A voyage takes a turn, sometimes two with three ships or more; ships come back where the last one left.
- Founding fathers: your towns' liberty bells add up in the Congress. When there is nobody to work towards, you are asked to choose: W and X go through up to five, B appoints. When
  there are enough bells he joins, and you choose the next, who costs more. Those marked "nothing to do here yet" change things that are not in the game (land, exploration, diplomacy):
  they cost as much as the others. With William Brewster you also choose who emigrates, on the same screen.
- A custom house (needs Peter Stuyvesant) sells the marked goods by itself when the town has 100 tons, and keeps 50; no ship is needed.
- Natives: step into a village (also straight from a ship beside it) and its screen opens; W and X go through the lines, B takes one. The visit ends the unit's turn, and he stays outside.
  A colonist or pioneer without a trade learns one (each village teaches once, a capital always); a scout speaks with the chief, who may give gold, or kill him if his tribe is angry; a missionary
  founds a mission and stays; a ship or wagon trades: take their price, ask for more (they lose patience), or give it as a gift, and then buy from them. Ships are only received by tribes you
  have met: send somebody on foot first, or wait for their braves to come to a town.
- Tribute: a soldier or dragoon who steps towards a village can demand it instead of attacking (X twice, then B), and so can a scout inside. If they give in, goods arrive in your nearest town. The more soldiers you have within 2
  squares, and the smaller the village, the better the chance. Every demand angers the tribe, a capital's three times as much; a village that has paid will not pay again for up to 16 turns.
- Braves who come to your towns bring gifts, food when you are short, and converts if their village has a mission of yours. Big towns and soldiers near a village make it angry; trade, gifts
  and missions calm it.
- Braves whose people are uneasy ask instead: for goods from the town, or gold, as reparations; a friendly tribe that is short of food begs for some. W and X choose, B answers. Giving calms them, refusing makes
  them angrier. A tribe that has had enough declares war, and its braves raid your towns.
- A missionary in a village can also **incite the tribe** against another power, for gold: its braves then raid that power's towns within 8 squares of their villages for 20 turns (not if they are angry with you).
  Where another power has a mission he can **denounce** it: its converts burn it and erect yours, or they burn him. Jesuits do better, and pay half. The other powers' missionaries do all this too, also against you.
- Fighting: move a soldier, dragoon, gun or scout towards a foreign unit or town, or (not a scout) a village, or a warship towards a ship. You see both strengths and are asked first: X, then B attacks.
  An attack ends the unit's turn. Units must be ashore to attack. Beaten dragoons lose their horses, soldiers their muskets (G gives them new ones). A burnt village may leave treasure: walk it to one
  of your ports, where the King takes his share (60% or more). A foreign town falls when nobody is left to defend it.
- Forts and fortresses in ports fire on enemy ships that sail beside the town, theirs on yours and yours on theirs, and slow them. Guns stationed in the town make them much more dangerous. A ship that is hit is damaged or sunk.
- Attacks on natives, big towns and soldiers near them make a tribe angry. At war its braves walk to your nearest town and attack: keep a soldier dug in there, and build a stockade. A town of
  one colonist that loses is destroyed; your last town cannot be.
- The other powers' towns grow too: they farm, build stockades and docks, take in people from Europe, and from 3 people on keep soldiers dug in. Take the ones you want early. Enter with the cursor on
  one shows you inside, and whether you are at peace.
- Saving: L (the Congress), then S. Three slots, each with the turn it was saved on; W, X choose, B does it. The files are colony1.sav to colony3.sav in the folder the game was started from. A new
  save replaces the old one only when it is complete, and a damaged file is refused. Loading throws away the game being played without asking again. Saved games keep working in later versions of the
  program unless its notes say otherwise.
- Peace and war: when your people and another power's come near each other's towns, they offer you peace (W, X choose, B answers). From turn 80 the stronger ones demand gold: pay, or it is war, and
  if you cannot pay it is war at once. An agreement holds for 16 turns. Their soldiers then march on towns within 12 squares of their own and take any that nobody defends, though never your last one.
  Attacking somebody you have peace with breaks it, except with a privateer, which flies no flag: they seldom find out. Benjamin Franklin keeps them all friendly. From about turn 60 they may send warships: frigates in a war, privateers even in peace. A warship beside yours can slow her, and one with more guns may chase and sink her; you can attack a privateer without breaking a peace. The rivals make peace and war with each other too.
- The other powers may also want your soldiers away from their towns, your privateers off the sea, an end to your treaty with their enemy, or goods; to refuse a demand is war (a request you may refuse). Whoever you withdraw is
  sent to Europe, and you must fetch them. Weaker ones may pay to be spared, and with 5000 gold in your purse their Kings offer you trained soldiers, who come to your biggest town.
- Ships come from Europe for the rivals, at most one every 16 turns for each. In peace one may bring settlers, who found a new town on a free piece of coast. In war it brings two veteran soldiers, who land
  beside an enemy port and attack from the next turn on ("enemies land!"): keep soldiers dug in at your ports. Sink the ship on its way and all aboard are lost.
- The rivals sell what their towns make and pay for muskets, colonists and those ships out of the proceeds; what you pay them for peace goes the same way. The screen of a foreign town shows its power's gold. Who
  takes a town also takes its people's share of the loser's gold: yours too, so spend it before a war goes badly.
- Pioneers: each job takes 3 to 9 turns (half for a trained pioneer) and 20 of his 100 tools; out of tools he is a colonist again (G in a town with 100 tools makes him a pioneer). Forest must be cleared
  before it can be plowed; clearing brings lumber to your nearest town within 3 squares, most with a lumber mill. Plowed land grows more food, sugar, tobacco and cotton; a road helps furs, lumber,
  ore and silver, and is quick to walk along. Plow the square of a new town before founding it. Clearing and roads close to a village anger its tribe.
- Land near a village is its tribe's (red corners on a town's squares; 1 square round a village, 2 or 3 for the Aztec and Inca). Once a tribe has met you it objects when you farm it, clear forest or build a
  road there: W, X choose and B answers. You can leave it (a pioneer loses his turn), pay, or take it, which makes them angry. A square paid for is yours for good; so is a field you took. The price goes up with
  their anger, with each square they have sold, near their capital, and doubles for a prime resource. New colonists do not go to such land by themselves. With Peter Minuit in the Congress it is all free.
- A lone farmer takes about 50 to 70 turns to raise a colonist: emigrants come much sooner. Settle your soldiers and pioneers first.
- After you end a turn the computer's units move: each makes up to 3 random steps (a ship 4) under the same movement rules; land units stay near where they started (the natives
  within 2 squares, the European powers within 4), ships sail anywhere on the ocean, units aboard a ship stay aboard. A wandering brave or soldier can stand in your way. The random numbers are a fixed generator, so the same keys always give the same game (this is how it is tested).
- The game ends after 200 turns with your score (L, then B, shows it at any time): 1 for a criminal, servant or convert, 2 for a free colonist, 4 for a skilled one; 5 for each founding father; 1 for each 1000 gold and each
  point of rebel sentiment; less 3 for every native village you destroyed; and if you win your independence, twice all that; only half as much again if another power was free before you, or a quarter if two were. The better the score, the grander what they name after you. A War of Independence gives it until turn 250.
- Your King has wars of his own: he may end your peace with a power, and sends gold and veterans to your biggest town. When enemy warships hunt your ships and you have no warship, he may offer a frigate; she waits in
  Europe. After 1600 one power may take over all that another has in the New World. The other powers can become independent too, about turn 200 or later: you are warned when one is near.
- Independence: L (the Congress) shows how many of your people are for it, and how large the King's army is; it grows by one every 16 turns. Statesmen make liberty bells, and bells make rebels. From 50% on, and with a port,
  T there asks whether to declare it: X, then B. Prepare first. Your ships and people at sea or in Europe are lost, nobody sails to Europe again, taxes and boycotts end, custom houses go on selling, and no new
  towns can be founded. The other powers stay out of it and cannot be attacked. Angry tribes get muskets and horses from the King. Veterans in your towns become the Continental Army, others when they win a fight.
- Every second turn some 6 of the King's men land within 2 squares of one of your ports ("the King lands!"), and attack from the next turn on. Attack them first, from outside your towns: the land then helps you as it helps
  braves. Up to four men-o-war stay to blockade your ports and attack your ships, and Parliament sends him more men every 8 turns. The Congress screen now shows what he has left. You win when he holds no town and has lost more than half of his men; so take back what he
  takes. You lose when he has all your ports or nine tenths of your people, or when turn 250 ends. On the first turn your veterans join the Continental Army in towns where at least half the people are for independence: soldiers there first, then veterans at work if the town has 50 muskets for each. The more
  rebels in a town, the harder you hit when you retake it and the less the King does when he attacks; where most are Tories, some take up arms for him. Custom houses get half price from smugglers, and France may offer you mercenaries.
  Liberty bells bring France in: cavalry, guns, regulars and a man-o-war, to your biggest port.

- With Jan de Witt in your Congress, a ship or wagon train can trade with a power you have peace with: move it into one of their towns and choose a cargo (W, X, then B). They offer goods, gold or both;
  take one, or neither. They pay the price in Europe without the King's tax, and half as much again for what they are short of, but never more gold than their power has. A bargain ends the trader's turn.
- The gold masks on the map are lost cities. Move somebody on foot (or a wagon train) onto one: there may be gold, treasure to take to a port, people who join you, a gift, the Fountain of Youth
  (choose five emigrants, who wait on the docks), or nothing; or an angry tribe, or your people are never seen again. Scouts fare better, seasoned scouts best; with Hernando de Soto in the Congress it is
  always good. Burial mounds: W, X to choose whether to dig, then B. Games saved before this was added have no lost cities.

Mines run out in the end, sooner the more is dug. A convert left outside a town for 8 turns goes home. With no town at all the game ends from 1600 on.

## Checking it
`python3 tools/zxn_check.py` (the map's pixels in JNext), `tools/game_check.py [keys]` (plays a key sequence in JNext and on the Python reference and compares every unit and
colony; `economy` as the keys plays a game of settling and building, `europe` one of trading voyages, `natives` one of visits to villages, `war` one of attacks and raids, `pioneers` one of clearing, plowing and roads, `school` one of a schoolhouse, `sight` one of a scout who explores, `missions` one of missionaries and what the natives ask for, `envoy` one of a scout who calls on a mayor, `demands` one of what the other powers come with, `orders` one of standing orders and a trade route, `leave` one of pillage and disbanding, `cargo` one of goods thrown overboard, `last` one of towns abandoned and a ship sent to London, `king` one of the King's wars and gifts, `start` a new game from the title on, `world` one in a customised world, `revolution` one of the War of Independence), `tools/play_check.py [games] [keys] [seed]` (random games on the C, compiled for this
computer, and the Python side by side, compared after every key), `tools/save_pair_check.py` (a turn of the reference against the Amiga game's own), `tools/economy_check.py` (src/economy.c against tools/economy.py on random colonies, a few seconds), `tools/movement_check.py`, `tools/europe_check.py`.
