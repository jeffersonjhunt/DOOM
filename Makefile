# One Off Doom's build, card, run and test, by the OO-2 SDK. After oocs's examples/starter and stax.
#
#   make OO2SDK=~/oo2-sdk/oo2-sdk-0.2.0-linux-arm64   (or export OO2SDK once; docs/BUILD.md)
#   make            build/DOOM.816, its map and its labels
#   make wad        fetch the WAD from where DOOM_WAD_URI says into private/, and check it
#   make card       build/doom.img: the SDK's OODOS card with DOOM on it, and WAD.OOF mounted as WAD: at boot
#   make run        boot that card in the emulator: type DOOM at the prompt (Ctrl-] then q to quit)
#   make test       the tests, headless
#   make host       build/host/doom: id's code with the port's changes, on this machine, headless
#   make goldens    the reference build's per-tic checksums of the demos (Docker; tools/ref/goldens.sh)
#   make hosttest   the host build's demos against the goldens, tic for tic
#   make oocheck    id's game code compiled with oocc: no errors, and no warning that means lost bits
#   make audit16    id's game code checked with oocc's widths for values that lose bits (Docker)
#   make clean
#
# The card carries the WAD: it is for testing only, never published or released (CLAUDE.md).

# The SDK's tools are prerequisites too, so a new SDK rebuilds everything. Taken before the line below, so that
# clean and wad, which need no SDK, still run without one.
SDKDEP := $(if $(OO2SDK),$(OO2SDK)/bin/cl65 $(OO2SDK)/bin/oo2-mkcard)
OO2SDK ?= $(error set OO2SDK to the SDK's folder, the one holding bin/ and README.txt; docs/BUILD.md)

NAME   := DOOM
STACK  := 8192
B      := build
WAD    := private/DOOM.WAD
TESTS  := $(B)/boot.test

# The host build: id's code with the port's changes, built here with a headless I_ layer (host/). Its demos are
# compared tic for tic with the reference build's (make goldens). char is unsigned, as under oocc, so anything in
# id's code that needs a signed char shows against the goldens (the owner, 2026-12-18, on #7).
REF        := $(shell cat tools/ref/REF)
HOSTCC     ?= cc
HOSTCFLAGS := -std=gnu89 -O1 -g -w -funsigned-char -DNORMALUNIX -DLINUX
DOOMSRC    := $(filter-out doom/i_video.c doom/i_sound.c,$(wildcard doom/*.c))
HOSTSRC    := host/i_video_host.c host/i_sound_host.c src/port/oodata.c
GEN        := $(B)/gen
OOWAD      := $(B)/OODOOM.WAD

# id's game code under oocc: every file but the platform's (i_*.c), with what it needs to be exact on the OO-2.
GAMESRC    := $(filter-out doom/i_%.c,$(wildcard doom/*.c))
OOFLAGS    := -t oodos -O -DNORMALUNIX -Idoom -Isrc/compat -Isrc/port

all: $(B)/$(NAME).816

# A step that fails leaves nothing behind for the next make to take as done.
.DELETE_ON_ERROR:

# cl65 finds the compiler, assembler and linker beside itself, and os.h, the libraries and oodos.cfg in the SDK's
# include/, lib/ and cfg/. -m writes the map, -Ln the labels (the debugger's --symbols).
# DOOM for the OO-2: id's game code, i_main.c, the OO-2's system and network layers (src/oo2/), the headless video and
# sound for now (host/), and the port's data reader (src/port/). Each file is compiled to assembly here; then
# tools/oo2link.py packs the files' code into code banks, assembles and links (-m the map, -Ln the labels). The
# stack is STACK bytes in bank 0 (doc: oodos.cfg).
OO2SRC   := $(GAMESRC) doom/i_main.c src/oo2/i_system.c src/oo2/i_net.c src/oo2/posix.c host/i_video_host.c \
	host/i_sound_host.c src/port/oodata.c
OO2ASM   := $(addprefix $(B)/oo2/,$(notdir $(OO2SRC:.c=.s)))
OO2FLAGS := -t oodos -O -DNORMALUNIX -Idoom -Isrc/compat -Isrc/port -I$(GEN)
vpath %.c src/oo2 src/port host doom

$(B)/oo2/%.s: %.c $(wildcard doom/*.h src/port/*.h src/compat/*.h) $(GEN)/actions.h Makefile $(SDKDEP)
	@mkdir -p $(B)/oo2
	$(OO2SDK)/bin/cc65 $(OO2FLAGS) -I $(OO2SDK)/include -o $@ $<

$(B)/$(NAME).816: $(OO2ASM) tools/oo2link.py Makefile $(SDKDEP) | $(B)
	python3 -I tools/oo2link.py $(OO2SDK) $@ $(STACK) $(B)/oo2/link $(OO2ASM)

# The WAD: fetched only by "make wad", never by a build. A build without it fails and says what to do.
wad:
	@test -n "$(DOOM_WAD_URI)" || { echo "make wad: set DOOM_WAD_URI from your private settings (docs/BUILD.md)"; exit 1; }
	mkdir -p private
	@echo "make wad: fetching the WAD from DOOM_WAD_URI"     # never the URI itself: it names a private bucket
	@aws s3 cp --only-show-errors "$(DOOM_WAD_URI)" $(WAD).part && python3 -I tools/wadcheck.py $(WAD).part \
		|| { rm -f $(WAD).part; exit 1; }
	mv $(WAD).part $(WAD)

$(WAD):
	@echo "no $(WAD): run make wad, or put your own copy there (docs/BUILD.md)"; exit 1

# WAD.OOF: a read-only OOFS volume of its own (spike S3), as SYSTEM: has no room for the WAD.
$(B)/WAD.OOF: $(WAD) $(OOWAD) $(B)/$(NAME).816 tools/wadcheck.py | $(B)
	python3 -I tools/wadcheck.py $(WAD)
	rm -f $@
	$(OO2SDK)/bin/mkfs.oofs -s 16M -L WAD -q $@
	$(OO2SDK)/bin/oofs $@ cp $(WAD) :DOOM.WAD
	$(OO2SDK)/bin/oofs $@ cp $(OOWAD) :OODOOM.WAD
	$(OO2SDK)/bin/oofs $@ cp $(B)/$(NAME).816 :$(NAME).816

card: $(B)/doom.img

$(B)/doom.img: $(B)/WAD.OOF Makefile $(SDKDEP)
	$(OO2SDK)/bin/oo2-mkcard --file WAD.OOF=$(B)/WAD.OOF \
		--run 'MOUNT WAD: WAD.OOF -RO' $@

run: $(B)/doom.img
	$(OO2SDK)/bin/oo2-run $(B)/doom.img

# D2: the card's test is made from the host's start-up, stopped by a demo that isn't there once start-up is done
$(B)/host/boot.log: $(B)/host/doom $(OOWAD) $(WAD)
	@mkdir -p $(B)/host/wad
	@ln -sf $(abspath $(WAD)) $(B)/host/wad/doom.wad
	@ln -sf $(abspath $(OOWAD)) $(B)/host/wad/oodoom.wad
	-HOME=$(abspath $(B)/host) DOOMWADDIR=$(abspath $(B)/host/wad) $(B)/host/doom -playdemo oonone > $@ 2>&1

$(B)/boot.test: $(B)/host/boot.log tools/mkboottest.py
	python3 -I tools/mkboottest.py $< $@

test: $(B)/doom.img $(TESTS)
	@for t in $(TESTS); do \
		echo "== $$t"; \
		$(OO2SDK)/bin/oo2-test --timeout 300 --transcript $(B)/$$(basename $$t .test).log $(B)/doom.img $$t \
			|| exit 1; \
	done

host: $(B)/host/doom

$(B)/host/doom: $(DOOMSRC) $(wildcard doom/*.h) $(HOSTSRC) src/port/oodata.h $(GEN)/actions.h Makefile | $(B)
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

$(B)/goldens/demo1.sum: tools/ref/goldens.sh tools/ref/REF tools/ref/ref.patch tools/ref/Dockerfile $(HOSTSRC) $(WAD) | $(B)
	tools/ref/goldens.sh $(REF) $(WAD) $(B)/goldens

# The three demos on the host build, each compared with the goldens on every tic.
hosttest: $(B)/host/doom $(B)/goldens/demo1.sum $(OOWAD)
	@mkdir -p $(B)/host/wad
	@ln -sf $(abspath $(WAD)) $(B)/host/wad/doom.wad
	@ln -sf $(abspath $(OOWAD)) $(B)/host/wad/oodoom.wad
	@for d in 1 2 3; do \
		HOME=$(abspath $(B)/host) DOOMSUM=1 DOOMWADDIR=$(abspath $(B)/host/wad) \
			$(B)/host/doom -timedemo demo$$d > $(B)/host/demo$$d.log 2>&1; \
		echo "== demo$$d"; python3 -I tools/demosum.py $(B)/goldens/demo$$d.sum $(B)/host/demo$$d.log || exit 1; \
	done

# Every game file compiled with oocc; fails on errors and on warnings that mean lost bits (tools/oocheck.py).
oocheck: | $(B)
	python3 -I tools/oocheck.py $(OO2SDK)/bin/cc65 $(B)/oo $(OOFLAGS) -I $(OO2SDK)/include -- $(GAMESRC)

# id's game code checked by clang with oocc's widths: no conversion that loses bits, unless reviewed (tools/audit16.py).
audit16:
	python3 -I tools/audit16.py $(OO2SDK)/include $(GAMESRC)

$(B):
	mkdir -p $(B)

clean:
	rm -rf $(B)

.PHONY: all wad card run test host goldens hosttest oocheck audit16 clean
