# Colonisation.  Needs z88dk (~/z88dk) on the PATH with ZCCCFG set, and Python 3.
#   make assets   decode the Amiga game's art (tools/) into build/next: only to change what is in assets/common; needs the Amiga game in poc/amiga, and Pillow
#   make zxn      build/zxn/colonisation.nex, the ZX Spectrum Next prototype (Layer 2, 256 colours)
#   make aqplus   build/aqplus/sd, the Aquarius+ version
#   make dist     both, as zip files to upload, in build/dist
#   python3 tools/map_check.py  how the map is drawn, against the rules of the Amiga (tools/terrain.py)

# the version in the names of the zip files: change it here for a new release
VERSION = 1.0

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
ZXN_SRC = target/zxn/data.asm target/zxn/letters.asm src/game.c src/wood.c src/colony.c src/powers.c src/disk.c src/voyages.c src/merchant.c src/cities.c src/revolution.c src/rally.c src/picture.c src/king.c src/levy.c src/tax.c src/music.c src/pedia.c src/reports.c src/warship.c src/slide.c src/signs.c src/score.c src/economy.c src/hands.c src/portrait.c src/woodcut.c src/lane.c src/port.c src/dock.c src/price.c src/newland.c src/world.c src/europe.c src/congress.c src/natives.c src/visit.c src/view.c src/where.c src/answer.c src/steps.c src/round.c src/combat.c src/cargo.c src/older.c src/army.c src/raid.c src/liberty.c src/notice.c src/tales.c src/stand.c src/tutor.c src/anger.c src/pioneer.c src/battle.c src/envoy.c src/tribes.c src/first.c src/aboard.c src/pipe.c src/braves.c src/demand.c src/worth.c src/rank.c src/mark.c src/heresy.c src/target.c src/tories.c src/rise.c src/haven.c src/shore.c src/seize.c src/orders.c src/start.c src/names.c src/menu.c src/fame.c src/amount.c src/drag.c src/slots.c src/refuse.c src/siege.c src/block.c src/might.c src/galleon.c src/hints.c src/news.c src/ui.c target/zxn/strip.c target/zxn/plat_zxn.asm target/zxn/player.asm target/zxn/little.asm target/zxn/little.c src/treasure.c target/zxn/sounds.asm target/zxn/restart.asm

zxn: $(ZXN)
# assets/common is what the tools make of the Amiga game, and is kept in git, so that the game builds without it; where the Amiga game is there, a change to the tools makes it again
ifneq ($(wildcard $(SAVE)),)
assets/common/atlas_0.bin: build/next/palette.pal $(SAVE) tools/mkdata.py tools/terrain.py tools/sav.py tools/pattern.py tools/economy.py tools/europe.py tools/congress.py tools/natives.py tools/combat.py tools/pioneers.py tools/rivals.py tools/powers.py tools/land.py tools/cities.py tools/revolution.py tools/score.py tools/sight.py tools/tribes.py tools/start.py tools/newland.py tools/texts.py tools/portraits.py tools/letters.py tools/screens.py tools/woodcuts.py tools/music.py tools/sounds.py tools/modules.py tools/pedia.py
	cd tools && python3 mkdata.py ../$(SAVE) ../assets/common
endif
# each source is compiled by itself, JOBS at a time, and again only when it, a header or the data have changed
JOBS ?= 6
ZXN_OBJ = $(addprefix build/zxn/obj/,$(addsuffix .o,$(notdir $(ZXN_SRC))))
ZXN_FLAGS = +zxn -clib=classic -compiler=$(COMPILER) -Isrc -Iassets/common -pragma-include:target/zxn/zpragma.inc
ZXN_HEADERS = assets/common/atlas_0.bin $(wildcard src/*.h) target/zxn/zpragma.inc Makefile
vpath %.c src target/zxn
vpath %.asm target/zxn
build/zxn/obj/%.c.o: %.c $(ZXN_HEADERS)
	@mkdir -p $(@D)
	$(ZCC) $(ZXN_FLAGS) -c $< -o $@
build/zxn/obj/%.asm.o: %.asm $(ZXN_HEADERS) target/zxn/font_4x8.bin
	@mkdir -p $(@D)
	$(ZCC) $(ZXN_FLAGS) -c $< -o $@
objects: $(ZXN_OBJ)
$(ZXN): assets/common/atlas_0.bin $(ZXN_SRC) $(ZXN_HEADERS) target/zxn/font_4x8.bin
	rm -f build/zxn/colonisation.bin $@
	@$(MAKE) --no-print-directory -j$(JOBS) objects
	$(ZCC) $(ZXN_FLAGS) -subtype=nex $(ZXN_OBJ) -m -create-app -o build/zxn/colonisation.bin
	@python3 tools/mem_check.py && python3 tools/sounds.py attach || (rm -f $@; false)

# the Aquarius+: build/aqplus/sd has what goes on its card
AQ_SRC = target/aqplus/data.asm $(filter src/%.c,$(ZXN_SRC)) target/aqplus/plat_aqplus.asm target/aqplus/tiles.asm target/aqplus/sound.asm target/aqplus/panel.c target/aqplus/panel.asm target/zxn/player.asm
AQ_OBJ = $(addprefix build/aqplus/obj/,$(addsuffix .o,$(notdir $(AQ_SRC))))
AQ_FLAGS = +aquarius -clib=aqplus -subtype=allram -compiler=$(COMPILER) -Ibuild/aqplus/gen -Isrc -Iassets/common -pragma-include:target/aqplus/zpragma.inc -DAQPLUS -Ca-DAQPLUS
AQ_GEN = build/aqplus/gen/banks.inc
AQ_HEADERS = $(AQ_GEN) $(wildcard src/*.h) $(wildcard assets/common/*.h) target/aqplus/zpragma.inc Makefile
$(AQ_GEN): tools/aqplus.py assets/common/palette.pal assets/common/art.h target/zxn/font_4x8.bin
	python3 tools/aqplus.py gen
build/aqplus/obj/%.c.o: src/%.c $(AQ_HEADERS)
	@mkdir -p $(@D)
	$(ZCC) $(AQ_FLAGS) -c $< -o $@
build/aqplus/obj/%.c.o: target/aqplus/%.c $(AQ_HEADERS)
	@mkdir -p $(@D)
	$(ZCC) $(AQ_FLAGS) -c $< -o $@
build/aqplus/obj/%.asm.o: target/aqplus/%.asm $(AQ_HEADERS)
	@mkdir -p $(@D)
	$(ZCC) $(AQ_FLAGS) -c $< -o $@
build/aqplus/obj/player.asm.o: target/zxn/player.asm $(AQ_HEADERS)
	$(ZCC) $(AQ_FLAGS) -c $< -o $@
aqobjects: $(AQ_OBJ)
aqplus: $(AQ_GEN)
	@$(MAKE) --no-print-directory -j$(JOBS) aqobjects
	rm -rf build/aqplus/colony*.bin build/aqplus/sd
	$(ZCC) $(AQ_FLAGS) $(AQ_OBJ) -m -create-app -o build/aqplus/colony.bin
	@python3 tools/aqplus.py pack

# a zip file for each machine, with a folder in it
DIST = build/dist
dist: zxn aqplus
	rm -rf $(DIST)
	mkdir -p $(DIST)/zxn/colonisation $(DIST)/aqplus/colonisation
	cp $(ZXN) target/zxn/README.txt docs/PLAYING.md $(DIST)/zxn/colonisation
	cp build/aqplus/sd/* target/aqplus/README.txt docs/PLAYING.md $(DIST)/aqplus/colonisation
	cd $(DIST)/zxn && zip -qrX ../colonisation-zxn-$(VERSION).zip colonisation
	cd $(DIST)/aqplus && zip -qrX ../colonisation-aqplus-$(VERSION).zip colonisation
	rm -rf $(DIST)/zxn $(DIST)/aqplus
	@ls -l $(DIST)

clean:
	rm -rf build/zxn build/aqplus $(DIST)

.PHONY: assets zxn dist clean objects aqplus aqobjects
