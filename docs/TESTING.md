# Testing

These don't need an emulator:

| | |
|---|---|
| `tools/play_check.py [games] [keys] [seed]` | random games in the C and Python versions, compared after every key |
| `tools/ui_check.py [first seed] [last seed] [events]` | the same, through the Next's keys and mouse |
| `tools/economy_check.py` | the economy, on random colonies |
| `tools/map_check.py` | how coasts and land edges are drawn |
| `tools/scroll_check.py` | redrawing part of the map against redrawing all of it |
| `tools/text_check.py` | that texts fit the screen |
| `tools/save_pair_check.py` | one turn, against a pair of saves from the original game |
| `tools/movement_check.py`, `tools/europe_check.py` | movement and Europe |

These run the real .nex in JNext:

| | |
|---|---|
| `tools/game_check.py [session or keys]` | plays a session and compares every unit and colony with the Python version |
| `tools/mouse_check.py` | the mouse |
| `tools/sound_check.py` | which sound plays when, and the samples |

The sessions for `game_check.py` are buy, cargo, cities, demands, disk, economy, envoy, europe, king, land, last, leave,
merchants, missions, moves, natives, orders, pioneers, powers, revolution, school, sight, start, trespass, war and world.

`tools/aq_check.py` tests the Aquarius+ version in its own emulator.

`endings/` has saved games from just before the ways the game can end; `tools/make_endings.py endings` makes them.

The random numbers always start the same way, so the same keys give the same game.
