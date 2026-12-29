# Colonisation

Sid Meier's Colonization for the ZX Spectrum Next, ported from the Amiga version. Written in C with z88dk, plus some assembler.

The whole game is there, including new worlds, the other European powers, the natives and the War of Independence. An Aquarius+ port is next.

![Title](docs/screenshots/title.png)
![Map](docs/screenshots/map.png)
![Colony](docs/screenshots/town.png)
![Europe](docs/screenshots/europe.png)
![Continental Congress](docs/screenshots/congress.png)
![Meeting the Spanish](docs/screenshots/envoy.png)

(The map has been revealed and the colony stuffed with people for the screenshots.)

## Playing

Use the mouse, or the Amiga keys. See [docs/PLAYING.md](docs/PLAYING.md).

## Building

Needs [z88dk](https://github.com/z88dk/z88dk) (with `ZCCCFG` set) and Python 3.

    make zxn

That gives you `build/zxn/colonisation.nex`. Copy it to a Next or run it in JNext.

The converted graphics, music and text are checked in under `assets/zxn`. To regenerate them, put the Amiga game in `poc/amiga`, install Pillow and run `make assets` before `make zxn`.

## Source

    src/          the game, in C
    target/zxn/   Next-specific assembler
    tools/        asset converters, a Python version of the rules, tests
    assets/zxn/   converted assets
    docs/RULES.md the rules and where each one came from

Most of the code is banked at $C000. The build prints how much space is left in each bank.

## Testing

`tools/play_check.py` plays random games in the C and Python versions and compares them after every key:

    python3 tools/play_check.py 4 1500 1

`map_check.py`, `ui_check.py`, `text_check.py` and `economy_check.py` test other parts and don't need an emulator. `game_check.py` and `mouse_check.py` run the real .nex in JNext.

## Copyright

The original game and its graphics, music and text belong to their respective owners. This is an unofficial port.
