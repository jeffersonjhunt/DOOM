# One Off Doom's build, card, run and test, by the OO-2 SDK. After oocs's examples/starter and stax.
#
#   make OO2SDK=~/oo2-sdk/oo2-sdk-0.13.0-linux-arm64   (or export OO2SDK once; docs/BUILD.md)
#   make            build/DOOM.816, its map and its labels
#   make wad        fetch the WAD from where DOOM_WAD_URI says into private/, and check it
#   make card       build/doom.img: the SDK's OODOS card, with GAMES.OOF mounted as GAMES: at boot and made the
#                   current folder; on it DOOM.APP, DOOM's bundle (COMMAND.816 and the WADs)
#   make run        boot that card in the emulator: type DOOM at the prompt (Ctrl-] then q to quit)
#   make check      the tests the branch's diff selects, headless; make gate: all of them, from clean
#                   (make gate CATS="static unit": those categories; the runner's gate takes the same names)
#   make test       the card's tests, headless
#   make host       build/host/doom: id's code with the port's changes, on this machine, headless
#   make goldens    the reference build's per-tic checksums of the demos (Docker; tools/ref/goldens.sh)
#   make hosttest   the host build's demos against the goldens, tic for tic
#   make savetest   games saved and loaded on the host build play on exactly as they would have (D10)
#   make oocheck    id's game code compiled with oocc: no errors, no warning of lost bits, a wrong format or a pointer
#                   of the wrong type; and the port's own C in DOOM.816, with the fatal rules only (#68)
#   make proftest   the profile build links, and tools/frameprof.py passes its self-test (P1)
#   make PROFILE=1  build/prof/DOOM.816: DOOM counting the time of each part of the frame (P1, docs/profile.md);
#                   make scene-e1m1, scene-demo1, scene-e3: the profile's three scenes on its card
#   make profile    DEMO1's tics sampled by the program counter (P2); profile-e3, E3M6's fight (P3b)
#   make clean
#
# The card carries the WAD: it is for testing only, never published or released (CLAUDE.md).

# The SDK's tools are prerequisites too, so a new SDK rebuilds everything. Taken before the line below, so that
# clean and wad, which need no SDK, still run without one.
SDKDEP := $(if $(OO2SDK),$(OO2SDK)/bin/cl65 $(OO2SDK)/bin/oo2-mkcard)
OO2SDK ?= $(error set OO2SDK to the SDK's folder, the one holding bin/ and README.txt; docs/BUILD.md)

NAME   := DOOM
# The stack, in bank 0's shared pool (oocc's doc/oodos.md: measure, then ask for that with room). D2 measured it on
# the card (DOOM prints its deepest use at exit): 1,690 bytes below main on E1M1's load and first frame, under 512
# above. That peak is R_DrawSprite's clip arrays (1,280 bytes), not BSP depth: R_RenderBSPNode takes 11 bytes a
# level, and the deepest tree (22, E2M4 and E3M6: tools/bspdepth.py) adds 33. 2,235 bytes, and 25% on top (the owner,
# 2026-12-19): 3 KB. Not yet measured: a sprite re-read from the WAD while drawing, I_Error, sight checks, menus,
# saves, the intermission and the finale. D4 measures it in play; a stack that overflows fails the card's tests.
STACK  := 3072
B      := build
WAD    := private/DOOM.WAD
GENTESTS := $(B)/title.test $(B)/e1m1.test $(B)/e2m7.test

# The host build: id's code with the port's changes, built here with a headless I_ layer (host/). Its demos are
# compared tic for tic with the reference build's (make goldens). char is unsigned, as under oocc, so anything in
# id's code that needs a signed char shows against the goldens (the owner, 2026-12-18, on #7).
REF        := $(shell cat tools/ref/REF)
HOSTCC     ?= cc
HOSTCFLAGS := -std=gnu89 -O1 -g -w -funsigned-char -DNORMALUNIX -DLINUX
DOOMSRC    := $(filter-out doom/i_video.c doom/i_sound.c,$(wildcard doom/*.c))
HOSTSRC    := host/i_video_host.c host/i_sound_host.c host/i_savetest.c src/port/oodata.c
GEN        := $(B)/gen
OOWAD      := $(B)/OODOOM.WAD

# id's game code under oocc: every file but the platform's (i_*.c), with what it needs to be exact on the OO-2.
GAMESRC    := $(filter-out doom/i_%.c,$(wildcard doom/*.c))
OOFLAGS    := -t oodos -O -DNORMALUNIX -Idoom -Isrc/compat -Isrc/port -W +port32

# P1 (#17): make PROFILE=1 builds DOOM with the profile's counting (OO_PROFILE, src/port/ooprof.h) into $(P), beside
# the plain build, with a card of its own; the files made from the WAD are shared. Without it nothing changes: the
# same DOOM.816, byte for byte.
P := $(B)/prof
all: $(if $(filter 1,$(PROFILE)),$(P),$(B))/$(NAME).816

# A step that fails leaves nothing behind for the next make to take as done.
.DELETE_ON_ERROR:

# cl65 finds the compiler, assembler and linker beside itself, and os.h, the libraries and oodos.cfg in the SDK's
# include/, lib/ and cfg/. -m writes the map, -Ln the labels (the debugger's --symbols).
# DOOM for the OO-2: id's game code, i_main.c, the OO-2's system, network, input, video and sound layers (src/oo2/),
# the test options (host/), and the port's data reader (src/port/). Each file is compiled to assembly here; then
# tools/oo2link.py packs the files' code into code banks, assembles and links (-m the map, -Ln the labels). The
# stack is STACK bytes in bank 0 (doc: oodos.cfg).
OO2SRC   := $(GAMESRC) doom/i_main.c src/oo2/i_system.c src/oo2/i_net.c src/oo2/fxtab.c \
	src/oo2/oosay.c src/oo2/i_input.c src/oo2/i_video.c src/oo2/i_sound.c host/i_video_host.c host/i_savetest.c \
	src/port/oodata.c
# The port's own assembly (D3): FixedMul and FixedDiv, with m_fixed.c's C as their reference; P_DivlineSide, with
# p_sight.c's; the logic's (P3b): the thinkers' walk, with p_tick.c's and p_mobj.c's; a point's subsector, with r_main.c's;
# a block's lines and P_CheckPosition, with p_maputl.c's and p_map.c's
OO2OWN   := src/oo2/fixed.s src/oo2/sight.s src/oo2/draw.s src/oo2/think.s src/oo2/point.s src/oo2/blocks.s
OO2ASM   := $(addprefix $(B)/oo2/,$(notdir $(OO2SRC:.c=.s))) $(OO2OWN)
# printf and vprintf go to src/oo2/oosay.c, which copies what they print to COM1 (OODOS 2.13, #41)
OO2FLAGS := -t oodos -O -DNORMALUNIX -DOO_STACKSIZE=$(STACK)UL -Idoom -Isrc/compat -Isrc/port -Isrc/oo2 -Ihost \
	-I$(GEN)
vpath %.c src/oo2 src/port host doom

$(B)/oo2/%.s: %.c $(wildcard doom/*.h src/port/*.h src/compat/*.h src/oo2/*.h host/*.h) $(GEN)/actions.h Makefile $(SDKDEP)
	@mkdir -p $(B)/oo2
	$(OO2SDK)/bin/cc65 $(OO2FLAGS) -I $(OO2SDK)/include -o $@ $<

$(B)/$(NAME).816: $(OO2ASM) tools/oo2link.py Makefile $(SDKDEP) | $(B)
	python3 -I tools/oo2link.py $(OO2SDK) $@ $(STACK) $(B)/oo2/link $(OO2ASM)

# The profile build (P1): the same files compiled with OO_PROFILE, and src/port/ooprof.c, which counts
PROFASM := $(addprefix $(P)/oo2/,$(notdir $(OO2SRC:.c=.s)) ooprof.s) $(OO2OWN)
$(P)/oo2/%.s: %.c $(wildcard doom/*.h src/port/*.h src/compat/*.h src/oo2/*.h host/*.h) $(GEN)/actions.h Makefile $(SDKDEP)
	@mkdir -p $(P)/oo2
	$(OO2SDK)/bin/cc65 $(OO2FLAGS) -DOO_PROFILE -I $(OO2SDK)/include -o $@ $<

$(P)/$(NAME).816: $(PROFASM) tools/oo2link.py Makefile $(SDKDEP)
	python3 -I tools/oo2link.py $(OO2SDK) $@ $(STACK) $(P)/oo2/link $(PROFASM)

# The WAD: fetched only by "make wad", never by a build. A build without it fails and says what to do.
wad:
	@test -n "$(DOOM_WAD_URI)" || { echo "make wad: set DOOM_WAD_URI from your private settings (docs/BUILD.md)"; exit 1; }
	mkdir -p private
	@echo "make wad: fetching the WAD from DOOM_WAD_URI"     # never the URI itself: it names a private bucket
	@aws s3 cp --only-show-errors "$(DOOM_WAD_URI)" $(WAD).part && python3 -I tools/wadcheck.py $(WAD).part \
		|| { rm -f $(WAD).part; exit 1; }
	mv $(WAD).part $(WAD)

# In the gate's builder image the WAD is the image's own copy (DOOM_WAD_DIR, tools/builder/Dockerfile), and a
# checkout with none gets one link to it. Anywhere else, and in an image built without it, this fails.
$(WAD):
	@if [ -n "$$DOOM_WAD_DIR" ] && [ -f "$$DOOM_WAD_DIR/DOOM.WAD" ]; then \
		mkdir -p $(dir $(WAD)) && ln -s "$$DOOM_WAD_DIR/DOOM.WAD" $(WAD) \
			&& echo "$(WAD): a link to the builder image's copy (DOOM_WAD_DIR)"; \
	else echo "no $(WAD): run make wad, or put your own copy there (docs/BUILD.md)"; exit 1; fi

# GAMES.OOF: a read-only OOFS volume of its own (spike S3), as SYSTEM: has no room for the WAD. On it, DOOM.APP: an
# OODOS bundle (a folder flagged as one, run by its COMMAND.816) with everything DOOM needs in it (the owner,
# 2026-12-19). The shell finds DOOM.APP in the current folder when DOOM is typed, so the card makes GAMES: current.
# With the full-screen pictures DOOM draws straight onto the screen, each raw (tools/mkpages.py), for VID_FLOAD (D5):
# those the WAD has go in DOOM.APP as NAME.PG. Made from the WAD, so as private as it.
SCREENPAGES := TITLEPIC CREDIT HELP1 HELP2 VICTORY2 ENDPIC HELP BOSSBACK
$(B)/pages/made: $(WAD) tools/mkpages.py Makefile | $(B)
	python3 -I tools/mkpages.py $(WAD) $(B)/pages $(SCREENPAGES)
	touch $@

$(B)/GAMES.OOF: $(WAD) $(OOWAD) $(B)/$(NAME).816 $(B)/FXTAB.BIN $(B)/SFX.BNK $(B)/music/made $(B)/DOOMTEST.816 \
		$(B)/pages/made $(B)/OOE1M2.lmp \
		tools/wadcheck.py | $(B)
	python3 -I tools/wadcheck.py $(WAD)
	rm -f $@
	$(OO2SDK)/bin/mkfs.oofs -s 128M -L GAMES -q $@
	$(OO2SDK)/bin/oofs $@ mkdir :DOOM.APP
	$(OO2SDK)/bin/oofs $@ cp $(B)/$(NAME).816 :DOOM.APP/COMMAND.816
	$(OO2SDK)/bin/oofs $@ settype :DOOM.APP/COMMAND.816 X816
	$(OO2SDK)/bin/oofs $@ cp $(WAD) :DOOM.APP/DOOM.WAD
	$(OO2SDK)/bin/oofs $@ cp $(OOWAD) :DOOM.APP/OODOOM.WAD
	$(OO2SDK)/bin/oofs $@ cp $(B)/FXTAB.BIN :DOOM.APP/FXTAB.BIN
	$(OO2SDK)/bin/oofs $@ cp $(B)/SFX.BNK :DOOM.APP/SFX.BNK
	for n in $$(cat $(B)/music/SONGS); do $(OO2SDK)/bin/oofs $@ cp $(B)/music/$$n.MP3 :DOOM.APP/$$n.MP3 || exit 1; done
	for f in $(B)/pages/*.PG; do $(OO2SDK)/bin/oofs $@ cp $$f :DOOM.APP/$$(basename $$f) || exit 1; done
	$(OO2SDK)/bin/oofs $@ flags :DOOM.APP +bundle
	$(OO2SDK)/bin/oofs $@ cp $(B)/DOOMTEST.816 :DOOMTEST.816
	$(OO2SDK)/bin/oofs $@ cp $(B)/OOE1M2.lmp :OOE1M2.LMP
	$(OO2SDK)/bin/oofs $@ settype :DOOMTEST.816 X816

# The sound effects (D8, #13): every sample S_sfx plays, raw, for the card to load straight from the file
# (src/oo2/i_sound.c). Made from the WAD, so as private as it.
$(B)/SFX.BNK: $(WAD) tools/mksfx.py doom/sounds.c | $(B)
	python3 -I tools/mksfx.py $(WAD) doom/sounds.c $@

# The songs (D9, #14): each of S_music's the WAD has, as DMX played it on an OPL3 card (tools/mkmusic/: Chocolate
# Doom's DMX emulation on Nuked-OPL3, THIRD-PARTY.md), encoded by the LAME encoder as D_NAME.MP3 in DOOM.APP: 128
# kbit/s joint stereo, gapless (the owner, 2026-12-23). Made from the WAD, so as private as it. GAMES.OOF is 128 MB
# for them (about 70 MB).
MKMUSICSRC := $(wildcard tools/mkmusic/*.c tools/mkmusic/*.h tools/mkmusic/compat/*.h \
	tools/mkmusic/third_party/*/*.c tools/mkmusic/third_party/*/*.h)
$(B)/host/mkmusic: $(MKMUSICSRC) | $(B)
	mkdir -p $(B)/host
	$(HOSTCC) -O2 -std=c99 -Wall -Itools/mkmusic -Itools/mkmusic/compat -Itools/mkmusic/third_party/chocolate-doom \
		-Itools/mkmusic/third_party/nuked-opl3 -o $@ $(filter %.c,$(MKMUSICSRC)) -lm

$(B)/music/made: $(WAD) $(B)/host/mkmusic tools/mkmusic.py doom/sounds.c | $(B)
	python3 -I tools/mkmusic.py $(B)/host/mkmusic $(WAD) doom/sounds.c $(B)/music
	touch $@

# FixedMul's quarter-square table (src/oo2/fixed.s, fxtab.c): 512 KB, from code, not the WAD
$(B)/FXTAB.BIN: tools/mkfxtab.py | $(B)
	python3 -I tools/mkfxtab.py $@

# DOOMTEST (D3): the assembly against its C reference on the card, beside DOOM.APP on GAMES: (the owner,
# 2026-12-19: a test, not part of what DOOM ships). It reads DOOM.APP's FXTAB.BIN. And the input driver (D7) fed
# scripted events: in DOOMTEST's build alone, OODOS's in_open, in_read, in_close and in_status are renamed to
# src/test/inputtest.c's stand-ins.
INPUTSEAM := -Din_open=T_in_open -Din_read=T_in_read -Din_close=T_in_close -Din_status=T_in_status
$(B)/DOOMTEST.816: src/test/doomtest.c src/test/inputtest.c src/test/drawtest.c doom/m_fixed.c doom/p_sight.c \
		doom/r_draw.c src/oo2/fxtab.c src/oo2/oosay.c src/oo2/i_input.c src/oo2/fixed.s src/oo2/sight.s src/oo2/draw.s \
		$(wildcard doom/*.h src/compat/*.h src/port/*.h) \
		src/oo2/fxtab.h Makefile $(SDKDEP) | $(B)
	$(OO2SDK)/bin/cl65 -t oodos -O --stack-size 2048 -DNORMALUNIX $(INPUTSEAM) -Idoom -Isrc/compat -Isrc/port \
		-Isrc/oo2 -I $(OO2SDK)/include -o $@ src/test/doomtest.c src/test/inputtest.c src/test/drawtest.c \
		doom/m_fixed.c doom/p_sight.c doom/r_draw.c src/oo2/fxtab.c src/oo2/oosay.c src/oo2/i_input.c \
		src/oo2/fixed.s src/oo2/sight.s src/oo2/draw.s \
		$(OO2SDK)/lib/os.lib

card: $(B)/doom.img

# Where DEMO1's game logic spends its time on the card (tools/ooprof.py): the program counter read every 100 ms of
# machine time from the first frame of the level (-oolevel), each sample named by its function. A record, not a test.
# Writes build/profile.txt and .raw.
profile: $(B)/doom.img
	python3 -I tools/ooprof.py --start 'oolevel:' $(OO2SDK) $(B)/doom.img $(B)/$(NAME).816 $(B)/$(NAME).lbl \
		$(B)/$(NAME).map 'DOOM -timedemo demo1 -nodraw -oolevel' realtics 100 $(B)/profile.txt

# And E3M6's fight (P3b, #73): the E3 scene's run (tools/mkdemo.py --e3) without drawing, on the profile's card,
# which has the run, but without -ooprof, so nothing is counted. Sampled from its save at tic line E3SAVE to its end,
# the 35 tics the scene draws, every 2 ms: about 3.5 s of machine time. Writes build/prof/profile-e3.txt and .raw.
profile-e3: $(P)/doom.img
	python3 -I tools/ooprof.py --start 'oosave $(E3SAVE) slot' $(OO2SDK) $(P)/doom.img $(P)/$(NAME).816 \
		$(P)/$(NAME).lbl $(P)/$(NAME).map 'DOOM -timedemo ooe3 -nodraw -oosum -oosaveat $(E3SAVE)' realtics 2 \
		$(P)/profile-e3.txt

# And where a drawn frame's time goes (D6, #11): DEMO1 drawn in full, in low detail at view size BLOCKS
# (screenblocks, 3-11). Writes build/profile-drawBLOCKS.txt and .raw. A record, not a test.
BLOCKS ?= 10
profile-draw: $(B)/doom.img
	python3 -I tools/ooprof.py --start 'oolevel:' $(OO2SDK) $(B)/doom.img $(B)/$(NAME).816 $(B)/$(NAME).lbl \
		$(B)/$(NAME).map 'DOOM -timedemo demo1 -oodetail 1 -ooblocks $(BLOCKS) -oolevel' realtics 100 \
		$(B)/profile-draw$(BLOCKS).txt

# The profile's three scenes (P1, #17, docs/profile.md): the profile build (make PROFILE=1) on a card of its own,
# build/prof/doom.img: the plain card with that DOOM in DOOM.APP, and the E3 scene's run (tools/mkdemo.py --e3) beside
# it. Each scene is drawn in low detail at view size 10, as the owner plays, prints its parts every PROFEVERY frames
# from the level's second frame (-ooprof), and tools/frameprof.py writes its table into docs/profile.md, which says
# what each scene is. Records, not tests. TRIAL=1 marks the table a trial; SCENEQUIT=N ends DEMO1 after N frames.
#   make scene-e1m1    E1M1's start: 35 frames, standing (-warp 1 1)
#   make scene-demo1   DEMO1 drawn whole (-timedemo demo1): about an hour of the card's time
#   make scene-e3      E3M6's start, monsters awake: the run saved at tic line E3SAVE, then loaded and drawn to its end
PROFVIEW  := -oodetail 1 -ooblocks 10
PROFEVERY := 35
E3SAVE    := 150
SCENEQUIT ?=
# The SDK the table names, from its VERSION.txt and sdk.conf; a scene stops before its run if either can't be read
PROFSDKV  ?= $(shell sed -n 's/^OO-2 SDK \([^,]*\),.*/\1/p' $(OO2SDK)/VERSION.txt)
PROFKIT   ?= $(shell sed -n 's/^KIT=//p' $(OO2SDK)/share/oo2/sdk.conf)
PROFSDK    = $(if $(and $(PROFSDKV),$(PROFKIT)),$(PROFSDKV)$(comma) kit $(PROFKIT),$(error the SDK's version or kit can't \
	be read for the profile's table: "OO-2 SDK V, ..." in $(OO2SDK)/VERSION.txt, KIT= in $(OO2SDK)/share/oo2/sdk.conf))
comma     := ,
PROFDOC    = python3 -I tools/frameprof.py --doc docs/profile.md --sdk "$(PROFSDK)" $(if $(TRIAL),--trial)
SCENESTART  = "fail stack: overflow" $(DOOMERRORS) "fail Error: Bad" "fail Error: -oo" "wait $(COM1PROMPT)" "sleep 1000" \
	"screen-shows GAMES:/>"

$(P)/OOE3.lmp: tools/mkdemo.py
	@mkdir -p $(P)
	python3 -I tools/mkdemo.py --e3 $@

$(P)/GAMES.OOF: $(B)/GAMES.OOF $(P)/$(NAME).816 $(P)/OOE3.lmp
	cp $(B)/GAMES.OOF $@
	$(OO2SDK)/bin/oofs $@ cp -f $(P)/$(NAME).816 :DOOM.APP/COMMAND.816
	$(OO2SDK)/bin/oofs $@ settype :DOOM.APP/COMMAND.816 X816
	$(OO2SDK)/bin/oofs $@ cp $(P)/OOE3.lmp :OOE3.LMP

$(P)/doom.img: $(P)/GAMES.OOF Makefile $(SDKDEP)
	$(OO2SDK)/bin/oo2-mkcard --file GAMES.OOF=$(P)/GAMES.OOF \
		--run 'MOUNT GAMES: GAMES.OOF -RO' --run 'CD GAMES:' $@

scene-e1m1: $(P)/doom.img tools/frameprof.py
	printf '%s\n' $(SCENESTART) "usb DOOM -warp 1 1 $(PROFVIEW) -ooprof $(PROFEVERY) 2 -ooquit 36\r" \
		"wait above)" > $(P)/e1m1.test
	$(OO2SDK)/bin/oo2-test --timeout 1800 --transcript $(P)/e1m1.log $(P)/doom.img $(P)/e1m1.test
	$(PROFDOC) --scene e1m1 $(P)/e1m1.log

scene-demo1: $(P)/doom.img tools/frameprof.py
	printf '%s\n' $(SCENESTART) \
		"usb DOOM -timedemo demo1 $(PROFVIEW) -ooprof $(PROFEVERY) 2$(if $(SCENEQUIT), -ooquit $(SCENEQUIT))\r" \
		"wait above)" > $(P)/demo1.test
	$(OO2SDK)/bin/oo2-test --timeout 7200 --transcript $(P)/demo1.log $(P)/doom.img $(P)/demo1.test
	$(PROFDOC) --scene demo1 $(P)/demo1.log

# The E3 scene's save is made on the card, by the run itself, as cardsavetest's is: a save holds the card's layout.
# The host's run of it gives the demo's place at the save, for -ooloadat, and both card runs' tic lines must be the
# host's (tools/savetest.py --card): the scene is the same every time, and the counting changes no game state.
$(P)/host/e3save.log: $(B)/host/doom $(P)/OOE3.lmp $(OOWAD) $(WAD)
	@mkdir -p $(P)/host/e3save/wad
	@ln -sf $(abspath $(WAD)) $(P)/host/e3save/wad/doom.wad
	@ln -sf $(abspath $(OOWAD)) $(P)/host/e3save/wad/oodoom.wad
	cp $(P)/OOE3.lmp $(P)/host/e3save/ooe3.lmp
	cd $(P)/host/e3save && HOME=$(abspath $(P)/host/e3save) DOOMWADDIR=$(abspath $(P)/host/e3save/wad) \
		$(abspath $(B)/host/doom) -timedemo ooe3 -oosum -oosaveat $(E3SAVE) > $(abspath $@) 2>&1 || true
	grep -q "^oosave $(E3SAVE) .* ok$$" $@

scene-e3: $(P)/doom.img $(P)/host/e3save.log tools/frameprof.py
	@d=$$(sed -n 's/^oosave $(E3SAVE) slot 0 demo \([0-9]*\) .*/\1/p' $(P)/host/e3save.log); \
	printf '%s\n' $(SCENESTART) "usb DOOM -timedemo ooe3 -nodraw -oosum -oosaveat $(E3SAVE)\r" "wait realtics" \
		"wait above)" "sleep 2000" "screen-shows GAMES:/>" \
		"usb DOOM -timedemo ooe3 $(PROFVIEW) -oosum -ooloadat $(E3SAVE) 0 $$d -ooprof $(PROFEVERY) 2\r" \
		"wait above)" > $(P)/e3.test
	$(OO2SDK)/bin/oo2-test --timeout 3600 --transcript $(P)/e3.log $(P)/doom.img $(P)/e3.test
	@grep -aq "oosave $(E3SAVE) slot 0 .* ok" $(P)/e3.log || { echo "scene-e3: the card's save at $(E3SAVE) failed"; exit 1; }
	@grep -aq "ooload $(E3SAVE) slot 0" $(P)/e3.log || { echo "scene-e3: the card never loaded the save"; exit 1; }
	python3 -I tools/savetest.py --card $(P)/host/e3save.log $(P)/e3.log
	$(PROFDOC) --scene e3 $(P)/e3.log

$(B)/doom.img: $(B)/GAMES.OOF Makefile $(SDKDEP)
	$(OO2SDK)/bin/oo2-mkcard --file GAMES.OOF=$(B)/GAMES.OOF \
		--run 'MOUNT GAMES: GAMES.OOF -RO' --run 'CD GAMES:' $@

run: $(B)/doom.img
	$(OO2SDK)/bin/oo2-run $(B)/doom.img

# The card's tests, made from the goldens and the host's start of the title loop (tools/mkcardtests.py)
$(B)/host/title.log: $(B)/host/doom $(OOWAD) $(WAD)
	@mkdir -p $(B)/host/wad
	@ln -sf $(abspath $(WAD)) $(B)/host/wad/doom.wad
	@ln -sf $(abspath $(OOWAD)) $(B)/host/wad/oodoom.wad
	HOME=$(abspath $(B)/host) DOOMWADDIR=$(abspath $(B)/host/wad) $(B)/host/doom -oosum -ooquit 10 > $@ 2>&1

$(GENTESTS): $(B)/host/title.log $(B)/goldens/demo1.sum tools/mkcardtests.py
	python3 -I tools/mkcardtests.py $(B)/goldens $(B)/host/title.log $(B)

# The tests by category (#45; tools/testmap.py, docs/BUILD.md): static (oocheck, proftest), unit, input, cards,
# screen (videotest, pagetest), host (hosttest, savetest) and logic (demotest); slow (demotest-full) only before D11 and X7.
#   make check   the categories the branch's diff selects, after the map's self-test
#   make gate    every category but slow, from clean: once a branch, at its end. CATS="NAME..." runs those
#                categories only, from clean too (slow by itself: the three demos drawn, side by side). It is the
#                runner's gate (.gitea/workflows/gate.yaml), whose args are the same names.
# Both wait on one lock, so two never run on one machine at once.
CATS ?=
check:
	python3 -I tools/testmap.py --check $(MAKE)

gate:
	python3 -I tools/testmap.py --gate $(MAKE) $(CATS)

# static, too (#86): the runner's workflow is the sdlc gate scaffold's text, and it, the builder Dockerfile and the
# runbook name nothing private (test/test_gate.py, written by `forge.py gate init`)
gatetest:
	python3 -I test/test_gate.py

# The card's categories
test: unittest cardtest walktest videotest pagetest demotest

# unit (D3, D7): DOOMTEST, the port's assembly against its C references and the input driver fed scripted events
unittest: $(B)/doom.img test/doomtest.test
	$(OO2SDK)/bin/oo2-test --timeout 900 --transcript $(B)/doomtest.log $(B)/doom.img test/doomtest.test

# cards (D2): DOOM starts, and draws the title and two levels' first frames as the goldens have them; and (#40) the
# sight walk's assembly against id's C on 5000 of DEMO2's sight checks (test/sight.test)
cardtest: $(B)/doom.img $(GENTESTS) test/sight.test
	@for t in $(GENTESTS) test/sight.test; do \
		echo "== $$t"; \
		$(OO2SDK)/bin/oo2-test --timeout 900 --transcript $(B)/$$(basename $$t .test).log $(B)/doom.img $$t \
			|| exit 1; \
	done

# D7 (#12): input. The player walks from E1M1's start through its first door, by keys and the mouse (test/walk.test);
# tools/walkcheck.py checks the positions DOOM printed.
# D5 (#10): the screen. The host build draws three frames and keeps each (-oohold N FILE): the title, the main menu
# (Escape posted at frame 2, -ookey), and E1M1's first with its status bar; all one tic a frame (-oosingle), so the
# card draws the same ones. tools/mkpixels.py makes a test of each that starts DOOM on the card with the same options
# and checks its screen at points chosen to differ in colour from each other and from their neighbours.
# D6 (#11): the OO-2 draws in low detail by default, so the level is drawn at full detail (-oodetail 0), as the
# reference is, and once more in low detail (low), against the host's low detail.
VIDEOSHOTS := title menu level low
VIDEOOPTS_title := -oosingle -oohold 3
VIDEOOPTS_menu  := -oosingle -ookey 2 27 -oohold 6
VIDEOOPTS_level := -warp 1 1 -oosingle -oodetail 0 -oohold 3
VIDEOOPTS_low   := -warp 1 1 -oosingle -oodetail 1 -oohold 3
PIXOPTS_low     := --pairs
$(B)/video/%.raw: $(B)/host/doom $(B)/host/title.log
	@mkdir -p $(B)/video
	HOME=$(abspath $(B)/host) DOOMWADDIR=$(abspath $(B)/host/wad) $(B)/host/doom $(VIDEOOPTS_$*) $@ > /dev/null
$(B)/video/%.test: $(B)/video/%.raw tools/mkpixels.py
	python3 -I tools/mkpixels.py $(PIXOPTS_$*) $< "$(VIDEOOPTS_$*)" $(lastword $(VIDEOOPTS_$*)) $@ $(DOOMERRORS)
videotest: $(B)/doom.img $(VIDEOSHOTS:%=$(B)/video/%.test)
	@for t in $(VIDEOSHOTS); do echo "== the screen: $$t"; \
		$(OO2SDK)/bin/oo2-test --timeout 300 --transcript $(B)/video/$$t.log $(B)/doom.img $(B)/video/$$t.test \
		|| exit 1; done

walktest: $(B)/doom.img test/walk.test tools/walkcheck.py
	$(OO2SDK)/bin/oo2-test --timeout 600 --transcript $(B)/walk.log $(B)/doom.img test/walk.test
	python3 -I tools/walkcheck.py $(B)/walk.log

# D4: the demos on the card (the owner, 2026-12-19 and 2026-12-20, #9): a smoke test. Each demo runs on the card
# headless (-nodraw), drawn only in windows of 35 tics (-oodraw): the first, from tic line 0 with the screen wipe,
# and 3 at random tic lines from SEED (tools/smoke.py), printed so a failure can be run again. DEMO1's last window
# is drawn with a cold cache (-oopurge). DOOM ends -timedemo through I_Error ("Error: timed N gametics"), so the
# test has no "fail Error:": demosum needs that line with N the tics printed, which another I_Error never gives.
# tools/demosum.py compares the card's run:
#   - with the reference's goldens: every tic to the demo's end, every field but rnd and fb (--logic), and the
#     first window whole, frames and the wipe included (--first): no frame is skipped before it;
#   - with the host build's run with the same windows: every field of every tic, and the frames in the windows
#     (--draw);
#   - and the sound effects (D8, #13, -oosfxsum): each effect's starts as the host's, and the card played them
#     (tools/sfxsum.py). The fuzz effect's position carries from frame to frame (r_draw.c's fuzzpos), so a window after
#     frames not drawn can't match the reference's frames; the host build is checked against the reference in
#     full, every frame, by make hosttest.
SEED ?= $(shell date +%s)
SEED := $(SEED)
SMOKEWIN := 35
# COM1's terminal's prompt (OODOS 2.13): a card test waits for it, then types DOOM on the USB keyboard, on the screen.
# What DOOM prints reaches COM1 by src/oo2/oosay.c; the screen's prompt (GAMES:/>) never does.
COM1PROMPT := SYSTEM:/>
# A test waits for COM1's prompt, then checks the screen's shell is at its own (GAMES:/>, where DOOM.APP is)
# before it types: COM1's terminal and the screen's start apart, and the screen's shows its prompt between 200 and
# 500 ms after COM1's (measured on SDK 0.3.0), so each test sleeps 1 s; the sleep holds on 0.6.0, where every card test
# passes with it (#61), on 0.9.0 (#78), on 0.10.0 (#89), and on 0.13.0 (#97).
# I_Error's messages, as fail lines: not "fail Error:", which -timedemo's end matches ("Error: timed N gametics")
DOOMERRORS := "fail Error: Z_" "fail Error: W_" "fail Error: R_" "fail Error: P_" "fail Error: V_" "fail Error: I_" \
	"fail Error: G_" "fail Error: M_" "fail Error: S_"
# The WAD's full-screen pictures (also in tools/ref/goldens.sh and test/pages.test: a difference fails the diff)
PAGES := TITLEPIC CREDIT HELP1 HELP2 VICTORY2 PFUB1 PFUB2 WIMAP0 WIMAP1 WIMAP2
demotest: $(B)/doom.img $(B)/host/doom $(B)/host/title.log $(B)/goldens/demo1.sum
	@echo "== the smoke test's seed: $(SEED) (make demotest SEED=$(SEED) runs it again)"
	@for d in 1 2 3; do \
		w=$$(python3 -I tools/smoke.py $(SEED) $(B)/goldens/demo$$d.sum $(SMOKEWIN)) || exit 1; \
		a="-timedemo demo$$d -nodraw -oodetail 0 -oosum -oosfxsum -oodraw $$(echo $$w | tr , ' ') -oowin $(SMOKEWIN)"; \
		test $$d = 1 && a="$$a -oopurge"; \
		echo "== demo$$d: windows from tic lines $$w"; \
		HOME=$(abspath $(B)/host) DOOMWADDIR=$(abspath $(B)/host/wad) $(B)/host/doom $$a > $(B)/host/smoke$$d.log 2>&1; \
		printf '%s\n' "fail stack: overflow" $(DOOMERRORS) "wait $(COM1PROMPT)" "sleep 1000" "screen-shows GAMES:/>" \
			"usb DOOM $$a\\r" "wait realtics" "wait above)" > $(B)/smoke$$d.test; \
		$(OO2SDK)/bin/oo2-test --timeout 3000 --transcript $(B)/smoke$$d.log $(B)/doom.img $(B)/smoke$$d.test \
			|| exit 1; \
		python3 -I tools/demosum.py --logic $(B)/goldens/demo$$d.sum $(B)/smoke$$d.log || exit 1; \
		python3 -I tools/demosum.py --first $$(($(SMOKEWIN) + 1)) $(B)/goldens/demo$$d.sum $(B)/smoke$$d.log || exit 1; \
		python3 -I tools/demosum.py --draw $(SMOKEWIN) $$w $(B)/host/smoke$$d.log $(B)/smoke$$d.log || exit 1; \
		python3 -I tools/sfxsum.py $(B)/host/smoke$$d.log $(B)/smoke$$d.log || exit 1; \
	done
	@for t in smoke1 smoke2 smoke3; do \
		echo "$$t: $$(tr -d '\r' < $(B)/$$t.log | grep -a 'bytes below main')"; done

# The logic's assembly against id's C on the card (P3b, #73): each demo without drawing with every compare mode on
# (COMPARE; -oothinkcheck: the thinkers' walk and P_MobjThinker; -oopointcheck: R_PointInSubsector and R_PointOnSide),
# its tic lines against the goldens. A compare stops DOOM at the first difference ("Error: P_...", "Error: R_..."). By
# hand, for each routine (make comparetest), as a demo takes minutes.
COMPARE := -oothinkcheck -oopointcheck
comparetest: $(B)/doom.img $(B)/goldens/demo1.sum
	@for d in 1 2 3; do \
		echo "== demo$$d: $(COMPARE)"; \
		printf '%s\n' "fail stack: overflow" $(DOOMERRORS) "wait $(COM1PROMPT)" "sleep 1000" "screen-shows GAMES:/>" \
			"usb DOOM -timedemo demo$$d -nodraw -oosum $(COMPARE)\\r" "wait realtics" "wait above)" > $(B)/compare$$d.test; \
		$(OO2SDK)/bin/oo2-test --timeout 3600 --transcript $(B)/compare$$d.log $(B)/doom.img $(B)/compare$$d.test \
			|| exit 1; \
		python3 -I tools/demosum.py --logic $(B)/goldens/demo$$d.sum $(B)/compare$$d.log || exit 1; \
		tr -d '\r' < $(B)/compare$$d.log | grep -a -o 'oo[a-z]* [0-9]* the same' | awk '{n[$$1] = $$0} END {for (k in n) print n[k]}'; \
	done

# D10's Done line (#15): on the card, tools/mkdemo.py's E1M2 run (OOE1M2.LMP, beside DOOM.APP) played and saved at
# tic line SAVEAT, then played again from that save (-ooloadat) to the demo's end, in one boot; both runs' tic lines
# against the host build saving at the same tic (tools/savetest.py --card), the second from the save's tic on. DOOM
# ends -timedemo through I_Error, so its exit status is 255: the log is checked instead.
SAVEAT := 500
$(B)/host/savecard.log: $(B)/host/doom $(B)/OOE1M2.lmp $(OOWAD) $(WAD)
	@mkdir -p $(B)/host/savecard/wad
	@ln -sf $(abspath $(WAD)) $(B)/host/savecard/wad/doom.wad
	@ln -sf $(abspath $(OOWAD)) $(B)/host/savecard/wad/oodoom.wad
	cp $(B)/OOE1M2.lmp $(B)/host/savecard/ooe1m2.lmp
	cd $(B)/host/savecard && HOME=$(abspath $(B)/host/savecard) DOOMWADDIR=$(abspath $(B)/host/savecard/wad) \
		$(abspath $(B)/host/doom) -timedemo ooe1m2 -oosum -oosaveat $(SAVEAT) > $(abspath $@) 2>&1 || true
	grep -q "^oosave $(SAVEAT) " $@

cardsavetest: $(B)/doom.img $(B)/host/savecard.log tools/savetest.py
	@d=$$(sed -n 's/^oosave $(SAVEAT) slot 0 demo \([0-9]*\) .*/\1/p' $(B)/host/savecard.log); \
	a="-timedemo ooe1m2 -nodraw -oodetail 0 -oosum"; \
	printf '%s\n' "fail stack: overflow" $(DOOMERRORS) "fail Error: Bad" "wait $(COM1PROMPT)" "sleep 1000" \
		"screen-shows GAMES:/>" "usb DOOM $$a -oosaveat $(SAVEAT)\\r" "wait realtics" "wait above)" "sleep 2000" \
		"screen-shows GAMES:/>" "usb DOOM $$a -ooloadat $(SAVEAT) 0 $$d\\r" "wait realtics" \
		"wait above)" > $(B)/save.test; \
	$(OO2SDK)/bin/oo2-test --timeout 3000 --transcript $(B)/save.log $(B)/doom.img $(B)/save.test || exit 1; \
	python3 -I tools/savetest.py --card $(B)/host/savecard.log $(B)/save.log

# D10 (#15): settings and a save made through the menus, then read back by a second run (test/settings.test)
settingstest: $(B)/doom.img test/settings.test tools/savetest.py
	$(OO2SDK)/bin/oo2-test --timeout 600 --transcript $(B)/settings.log $(B)/doom.img test/settings.test
	python3 -I tools/savetest.py --settings $(B)/settings.log

# screen (D5): the ten full-screen pictures, each alone (-oopage), against pages.sum; the five in DOOM.APP as .PG
# files are the card's loads (vid_fload)
pagetest: $(B)/doom.img $(B)/goldens/demo1.sum test/pages.test
	@echo "== the ten pages"; \
	$(OO2SDK)/bin/oo2-test --timeout 900 --transcript $(B)/pages.log $(B)/doom.img test/pages.test || exit 1; \
	e=$$(printf '\033'); tr -d '\r' < $(B)/pages.log | sed "s/$$e[_\\]//g" | grep '^oopage ' > $(B)/pages.sum; \
	diff $(B)/goldens/pages.sum $(B)/pages.sum && echo "$$(wc -l < $(B)/pages.sum) pages match"
	@echo "pages: $$(tr -d '\r' < $(B)/pages.log | grep -a 'bytes below main')"

# The whole demos drawn on the card, every tic and frame, against the reference: before D11 and X7 are accepted
# (the owner, 2026-12-20). About 1.2 s a drawn tic, so roughly 1.5 hours for DEMO3; the limit is 2 hours a demo.
# One target a demo, so that `make -j3 demotest-full` runs the three side by side, each on a core of its own (the
# gate's slow category does, after building the card: tools/testmap.py); plain `make demotest-full` runs them one
# after another, as before.
demotest-full: demotest-full-1 demotest-full-2 demotest-full-3

demotest-full-%: $(B)/doom.img $(B)/goldens/demo1.sum
	@echo "== demo$*, drawn"; \
	printf '%s\n' "fail stack: overflow" $(DOOMERRORS) "wait $(COM1PROMPT)" "sleep 1000" "screen-shows GAMES:/>" \
		"usb DOOM -timedemo demo$* -oodetail 0 -oosum\\r" "wait realtics" "wait above)" > $(B)/full$*.test; \
	$(OO2SDK)/bin/oo2-test --timeout 7200 --transcript $(B)/full$*.log $(B)/doom.img $(B)/full$*.test \
		|| exit 1; \
	python3 -I tools/demosum.py $(B)/goldens/demo$*.sum $(B)/full$*.log

host: $(B)/host/doom

# The host build with the profile's counting (P1), by the host's clock in microseconds: to try a scene quickly. Its
# times are the host's, not the card's.
$(P)/host/doom: $(DOOMSRC) $(wildcard doom/*.h) $(HOSTSRC) host/i_video_host.h src/port/oodata.h src/port/ooprof.h \
		src/port/ooprof.c $(GEN)/actions.h Makefile | $(B)
	mkdir -p $(P)/host
	$(HOSTCC) $(HOSTCFLAGS) -DOO_PROFILE -Idoom -Isrc/port -I$(GEN) -o $@ $(DOOMSRC) $(HOSTSRC) src/port/ooprof.c -lm

$(B)/host/doom: $(DOOMSRC) $(wildcard doom/*.h) $(HOSTSRC) host/i_video_host.h src/port/oodata.h $(GEN)/actions.h Makefile | $(B)
	mkdir -p $(B)/host
	$(HOSTCC) $(HOSTCFLAGS) -Idoom -Isrc/port -I$(GEN) -o $@ $(DOOMSRC) $(HOSTSRC) -lm

# The port's PWAD (src/port/oodata.h): id's tables and info.c's data, which the OO-2's 64 KB data bank can't hold,
# written by tools/mkoowad.c from id's code. actions.h numbers info.c's actions, in the order info.c declares them.
$(GEN)/actions.h: doom/info.c Makefile | $(B)
	mkdir -p $(GEN)
	grep -o '^void  *A_[A-Za-z0-9_]*' doom/info.c | sed 's/^void  *\(.*\)/ACTION(\1)/' > $@
	test -s $@

$(OOWAD): tools/mkoowad.c doom/info.c doom/tables.c $(wildcard doom/*.h) src/port/oodata.h $(GEN)/actions.h Makefile
	$(HOSTCC) -std=gnu89 -w -DOO_MKDATA -DNORMALUNIX -Idoom -Isrc/port -I$(GEN) -o $(B)/mkoowad tools/mkoowad.c doom/info.c doom/tables.c
	$(B)/mkoowad $@

# The goldens: the reference build's checksums, made in Docker (tools/ref/goldens.sh). From the WAD: build/ only.
goldens: $(B)/goldens/demo1.sum

$(B)/goldens/demo1.sum: tools/ref/goldens.sh tools/ref/REF tools/ref/ref.patch tools/ref/Dockerfile $(HOSTSRC) host/i_video_host.h $(WAD) | $(B)
	tools/ref/goldens.sh $(REF) $(WAD) $(B)/goldens

# The three demos on the host build, each compared with the goldens on every tic. And (#61) the animated textures and
# flats: as many set up as id's animdefs table and the WAD give (tools/animcount.py). And (P3b) their frames, found with
# no divide, against id's divide over every wrap, large leveltimes and jumps (p_spec.c's P_AnimTest).
hosttest: $(B)/host/doom $(B)/goldens/demo1.sum $(OOWAD) $(B)/host/title.log tools/animcount.py
	@mkdir -p $(B)/host/wad
	@ln -sf $(abspath $(WAD)) $(B)/host/wad/doom.wad
	@ln -sf $(abspath $(OOWAD)) $(B)/host/wad/oodoom.wad
	@for d in 1 2 3; do \
		HOME=$(abspath $(B)/host) DOOMSUM=1 DOOMWADDIR=$(abspath $(B)/host/wad) \
			$(B)/host/doom -timedemo demo$$d > $(B)/host/demo$$d.log 2>&1; \
		echo "== demo$$d"; python3 -I tools/demosum.py $(B)/goldens/demo$$d.sum $(B)/host/demo$$d.log || exit 1; \
	done
	@echo "== the title"; t=$$(tail -1 $(B)/goldens/title.sum); grep -qxF "$$t" $(B)/host/title.log \
		|| { echo "the host never drew the reference's title page: $$t"; exit 1; }; echo "$$t"
	@echo "== the 27 levels"; rm -f $(B)/host/levels.sum; for e in 1 2 3; do for m in 1 2 3 4 5 6 7 8 9; do \
		HOME=$(abspath $(B)/host) DOOMWADDIR=$(abspath $(B)/host/wad) $(B)/host/doom -warp $$e $$m -oosum -oosingle \
			-ooquit 2 > $(B)/host/level.log 2>&1; \
		grep '^tic ' $(B)/host/level.log | sed "s/^/E$${e}M$$m /" >> $(B)/host/levels.sum; \
	done; done; diff $(B)/goldens/levels.sum $(B)/host/levels.sum && echo "27 levels match"
	@echo "== the ten pages"; HOME=$(abspath $(B)/host) DOOMWADDIR=$(abspath $(B)/host/wad) $(B)/host/doom \
		-oopage $(PAGES) 2>&1 | grep '^oopage ' > $(B)/host/pages.sum; \
		diff $(B)/goldens/pages.sum $(B)/host/pages.sum && echo "$$(wc -l < $(B)/host/pages.sum) pages match"
	@echo "== the animations"; HOME=$(abspath $(B)/host) DOOMWADDIR=$(abspath $(B)/host/wad) $(B)/host/doom \
		-ooanims -ooquit 1 > $(B)/host/anims.log 2>&1; \
		python3 -I tools/animcount.py doom/p_spec.c $(B)/host/anims.log $(WAD) $(OOWAD)
	@echo "== the animations' frames"; t=$$(HOME=$(abspath $(B)/host) DOOMWADDIR=$(abspath $(B)/host/wad) \
		$(B)/host/doom -ooanimtest -ooquit 1 2>&1 | grep '^ooanimtest: '); echo "$$t"; test -n "$$t"

# Saves (D10, #15): a game saved and loaded plays on exactly as it would have, tic for tic, on the host build and on
# it built with a 1 KB save buffer, so each save is written and read in many pieces (tools/savetest.py): E1M2 by
# tools/mkdemo.py's scripted run, saved and loaded at six tics, and DEMO1-3 at their middle.
$(B)/OOE1M2.lmp: tools/mkdemo.py | $(B)
	python3 -I tools/mkdemo.py $@

$(B)/host/doom-buf1k: $(DOOMSRC) $(wildcard doom/*.h) $(HOSTSRC) host/i_video_host.h src/port/oodata.h $(GEN)/actions.h Makefile | $(B)
	mkdir -p $(B)/host
	$(HOSTCC) $(HOSTCFLAGS) -DOOSAVEBUF=1024 -Idoom -Isrc/port -I$(GEN) -o $@ $(DOOMSRC) $(HOSTSRC) -lm

savetest: $(B)/host/doom $(B)/host/doom-buf1k $(B)/OOE1M2.lmp $(OOWAD) $(WAD) tools/savetest.py
	@mkdir -p $(B)/host/wad
	@ln -sf $(abspath $(WAD)) $(B)/host/wad/doom.wad
	@ln -sf $(abspath $(OOWAD)) $(B)/host/wad/oodoom.wad
	python3 -I tools/savetest.py $(B)/host/savetest $(B)/host/wad $(B)/OOE1M2.lmp $(B)/host/doom $(B)/host/doom-buf1k

# Every game file compiled with oocc; fails on errors, on warnings that mean lost bits, a wrong printf format or a
# pointer of the wrong type, and on a port32 warning or a reviewed entry not accounted for (tools/oocheck.py,
# tools/oocheck/reviewed.txt).
# Then (#68) the port's own C, every other C file of DOOM.816 (OO2SRC, so a new one is checked without being added
# here), compiled as DOOM.816 compiles it: errors and the fatal rules only, not port32, for it is written for a 16-bit
# int.
# And (P1) that no probe of the profile build has a line of its own, so the plain build stays the same, byte for byte.
PORTSRC  := $(filter-out $(GAMESRC),$(OO2SRC))
PROBESRC := $(filter-out src/port/ooprof.c,$(wildcard doom/*.c doom/*.h src/*/*.c src/*/*.h host/*.c host/*.h))
oocheck: $(GEN)/actions.h | $(B)
	python3 -I tools/oocheck.py $(OO2SDK)/bin/cc65 $(B)/oo $(OOFLAGS) -I $(OO2SDK)/include -- $(GAMESRC)
	python3 -I tools/oocheck.py --fatal-only $(OO2SDK)/bin/cc65 $(B)/oo/port $(OO2FLAGS) -I $(OO2SDK)/include \
		-- $(PORTSRC)
	@python3 -I tools/oocheck.py --probes $(PROBESRC)

# static, too (P1): the profile build links, with what is left of its data bank, and tools/frameprof.py's self-test
# passes on its fixture and fails on each fault put in it. No card is run.
proftest: $(P)/$(NAME).816 tools/frameprof.py test/frameprof.log
	@e=$$(sed -n 's/^BSS  *[0-9A-F]*  *\([0-9A-F]*\) .*/\1/p' $(P)/$(NAME).map); test -n "$$e" || \
		{ echo "proftest: no BSS in $(P)/$(NAME).map"; exit 1; }; \
		echo "proftest: $(P)/$(NAME).816 links; its data bank has $$((0x3FFFF - 0x$$e)) bytes left"
	python3 -I tools/frameprof.py --self-test test/frameprof.log

$(B):
	mkdir -p $(B)

clean:
	rm -rf $(B)

.PHONY: all wad card run check gate gatetest test unittest cardtest walktest videotest pagetest demotest demotest-full comparetest profile profile-e3 profile-draw \
	scene-e1m1 scene-demo1 scene-e3 \
	host goldens hosttest savetest cardsavetest settingstest oocheck proftest clean
