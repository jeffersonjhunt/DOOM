# One Off Doom's build, card, run and test, by the OO-2 SDK. After oocs's examples/starter and stax.
#
#   make OO2SDK=~/oo2-sdk/oo2-sdk-0.2.0-linux-arm64   (or export OO2SDK once; docs/BUILD.md)
#   make            build/DOOM.816, its map and its labels
#   make wad        fetch the WAD from where DOOM_WAD_URI says into private/, and check it
#   make card       build/doom.img: the SDK's OODOS card with DOOM on it, and WAD.OOF mounted as WAD: at boot
#   make run        boot that card in the emulator: type DOOM at the prompt (Ctrl-] then q to quit)
#   make test       the tests, headless
#   make clean
#
# The card carries the WAD: it is for testing only, never published or released (CLAUDE.md).

# The SDK's tools are prerequisites too, so a new SDK rebuilds everything. Taken before the line below, so that
# clean and wad, which need no SDK, still run without one.
SDKDEP := $(if $(OO2SDK),$(OO2SDK)/bin/cl65 $(OO2SDK)/bin/oo2-mkcard)
OO2SDK ?= $(error set OO2SDK to the SDK's folder, the one holding bin/ and README.txt; docs/BUILD.md)

NAME   := DOOM
SRC    := src/doom.c
CFLAGS := -t oodos -O --warnings-as-errors
B      := build
WAD    := private/DOOM.WAD
TESTS  := test/doom.test

all: $(B)/$(NAME).816

# A step that fails leaves nothing behind for the next make to take as done.
.DELETE_ON_ERROR:

# cl65 finds the compiler, assembler and linker beside itself, and os.h, the libraries and oodos.cfg in the SDK's
# include/, lib/ and cfg/. -m writes the map, -Ln the labels (the debugger's --symbols).
$(B)/$(NAME).816: $(SRC) Makefile $(SDKDEP) | $(B)
	$(OO2SDK)/bin/cl65 $(CFLAGS) -m $(B)/$(NAME).map -Ln $(B)/$(NAME).lbl -o $@ $(SRC) os.lib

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
$(B)/WAD.OOF: $(WAD) tools/wadcheck.py | $(B)
	python3 -I tools/wadcheck.py $(WAD)
	rm -f $@
	$(OO2SDK)/bin/mkfs.oofs -s 16M -L WAD -q $@
	$(OO2SDK)/bin/oofs $@ cp $(WAD) :DOOM.WAD

card: $(B)/doom.img

$(B)/doom.img: $(B)/$(NAME).816 $(B)/WAD.OOF Makefile $(SDKDEP)
	$(OO2SDK)/bin/oo2-mkcard --command $(NAME)=$(B)/$(NAME).816 --file WAD.OOF=$(B)/WAD.OOF \
		--run 'MOUNT WAD: WAD.OOF -RO' $@

run: $(B)/doom.img
	$(OO2SDK)/bin/oo2-run $(B)/doom.img

test: $(B)/doom.img
	@for t in $(TESTS); do \
		echo "== $$t"; \
		$(OO2SDK)/bin/oo2-test --timeout 300 --transcript $(B)/$$(basename $$t .test).log $(B)/doom.img $$t \
			|| exit 1; \
	done

$(B):
	mkdir -p $(B)

clean:
	rm -rf $(B)

.PHONY: all wad card run test clean
