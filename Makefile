# Colonisation.  Needs z88dk (~/z88dk) on the PATH with ZCCCFG set, and Python 3 with Pillow.
#   make assets   decode the Amiga game's art (tools/) into build/next
#   make zxn      build/zxn/colonisation.nex, the ZX Spectrum Next prototype (Layer 2, 256 colours)
#   python3 tools/zxn_check.py   run it headless in JNext and check the screen (JNEXT=/Applications/jnext.app/Contents/MacOS/jnext)

AMIGA = poc/amiga/Colonization/Exe
SAVE ?= $(AMIGA)/Colony04.sav
ZCC ?= zcc
# z88dk's 80cc makes smaller code than its default, sccz80; COMPILER=sccz80 still works
COMPILER ?= 80cc

assets: build/next/palette.pal
build/next/palette.pal:
	python3 tools/rnc_all.py $(AMIGA) build/unpacked
	cd tools && python3 mknext.py ../build/unpacked ../build/next

# appmake packs build/zxn/<name>.bin, so the link output is removed first: a stale one would be packed silently
ZXN = build/zxn/colonisation.nex
# data.asm comes first: where its part of bank 5 starts matters
ZXN_SRC = target/zxn/data.asm src/game.c src/colony.c src/powers.c src/disk.c src/voyages.c src/merchant.c src/cities.c src/revolution.c src/rally.c src/king.c src/tax.c src/warship.c src/score.c src/economy.c src/hands.c src/portrait.c src/woodcut.c src/lane.c src/newland.c src/world.c src/europe.c src/congress.c src/natives.c src/visit.c src/view.c src/combat.c src/raid.c src/anger.c src/pioneer.c src/battle.c src/envoy.c src/tribes.c src/orders.c src/start.c src/names.c src/ui.c target/zxn/plat_zxn.asm

zxn: $(ZXN)
build/zxn/data/atlas_0.bin: build/next/palette.pal $(SAVE) tools/mkdata.py tools/terrain.py tools/sav.py tools/pattern.py tools/economy.py tools/europe.py tools/congress.py tools/natives.py tools/combat.py tools/pioneers.py tools/rivals.py tools/powers.py tools/land.py tools/cities.py tools/revolution.py tools/score.py tools/sight.py tools/tribes.py tools/start.py tools/newland.py tools/texts.py tools/portraits.py tools/woodcuts.py
	cd tools && python3 mkdata.py ../$(SAVE) ../build/zxn/data
$(ZXN): build/zxn/data/atlas_0.bin $(ZXN_SRC) target/zxn/font_4x8.bin src/plat.h src/game.h src/visit.h src/combat.h src/tribes.h src/zoom.h target/zxn/zpragma.inc
	rm -f build/zxn/colonisation.bin $@
	$(ZCC) +zxn -clib=classic -compiler=$(COMPILER) -subtype=nex -Isrc -Ibuild/zxn/data -pragma-include:target/zxn/zpragma.inc $(ZXN_SRC) -m -create-app -o build/zxn/colonisation.bin
	@python3 tools/mem_check.py || (rm -f $@; false)

clean:
	rm -rf build/zxn

.PHONY: assets zxn clean
