# Colonisation

Sid Meier's Colonization for the ZX Spectrum Next and the Aquarius+, ported from the Amiga version. Written in C with z88dk, plus some assembler.

The whole game is there, including new worlds, the other European powers, the natives and the War of Independence.

On the ZX Next:

![Title](docs/screenshots/title.png)
![Map](docs/screenshots/map.png)
![Colony](docs/screenshots/town.png)
![Europe](docs/screenshots/europe.png)
![Continental Congress](docs/screenshots/congress.png)
![Meeting the Spanish](docs/screenshots/envoy.png)

(The map has been revealed, the ship loaded and the colony stuffed with people for the screenshots.)

On the Aquarius+:

![Map, Aquarius+](docs/screenshots/aqplus-map.png)
![Colony, Aquarius+](docs/screenshots/aqplus-town.png)
![Europe, Aquarius+](docs/screenshots/aqplus-europe.png)
![Continental Congress, Aquarius+](docs/screenshots/aqplus-congress.png)

## Playing

Use the mouse or the keys. See [docs/PLAYING.md](docs/PLAYING.md).

## Building

Needs [z88dk](https://github.com/z88dk/z88dk) (with `ZCCCFG` set) and Python 3.

For the Next:

    make zxn

That gives you `build/zxn/colonisation.nex`. Copy it to a Next or run it in JNext.

For the Aquarius+:

    make aqplus

Copy everything in `build/aqplus/sd` to the SD card and type `run "colony.aqx"`.

`make dist` builds both and puts a zip file for each in `build/dist`. Their version is `VERSION`, near the top of the Makefile.

The converted graphics, music and text are checked in under `assets/common`. To regenerate them, put the Amiga game in `poc/amiga`, install Pillow and run `make assets` first. Both versions use them.

## Source

    src/            the game, in C, the same for both machines
    target/zxn/     Next-specific assembler
    target/aqplus/  Aquarius+-specific assembler
    tools/          asset converters, a Python version of the rules, tests
    assets/common/  converted assets
    docs/RULES.md   the rules and where each one came from

Most of the code is banked at $C000. The build prints how much space is left in each bank.

## Testing

`tools/play_check.py` plays random games in the C and Python versions and compares them after every key:

    python3 tools/play_check.py 4 1500 1

`map_check.py`, `ui_check.py`, `text_check.py` and `economy_check.py` test other parts and don't need an emulator. `game_check.py` and `mouse_check.py` run the real .nex in JNext. `aq_check.py` does the same for the Aquarius+, in an emulator that has to be built first (see `tools/aqemu/CMakeLists.txt`).

There is more in [docs/TESTING.md](docs/TESTING.md).

## Copyright

The original game and its graphics, music and text belong to their respective owners. This is an unofficial port.
