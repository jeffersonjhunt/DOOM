# S4 (#71): the host build with the OO-AP overlay's sight walk modelled beside id's (sightmodel.c), and the three
# demos run on it. Run from the repository's top, after make host (for build/gen/actions.h and build/OODOOM.WAD):
#
#   make -f spikes/s4/Makefile          build/s4/doom, then DEMO1-3 on it: build/s4/demoN.log
#   make -f spikes/s4/Makefile vecmem   the packed layout's bytes for every map of the WAD (vecmem.py)
#
# Never part of DOOM.APP or of build/host/doom: seven of id's files are compiled here with a name changed on the
# command line, so that sightmodel.c's wrappers see the calls (sightmodel.c says which). A demo passes when its log has
# the model's "s4 the same" line, no "s4 DIFFERENT", and the timedemo's own "timed N gametics" with N the model's tics
# of play: so a demo cut short, by an error or an exit, fails.

B       := build
S       := $(B)/s4
WAD     := private/DOOM.WAD
HOSTCC  ?= cc
CFLAGS  := -std=gnu89 -O1 -g -w -funsigned-char -DNORMALUNIX -DLINUX -Idoom -Isrc/port -I$(B)/gen
DOOMSRC := $(filter-out doom/i_video.c doom/i_sound.c,$(wildcard doom/*.c))
HOSTSRC := host/i_video_host.c host/i_sound_host.c host/i_savetest.c src/port/oodata.c
SRC     := $(DOOMSRC) $(HOSTSRC) spikes/s4/sightmodel.c
OBJ     := $(patsubst %.c,$(S)/obj/%.o,$(SRC))

RENAME_p_sight  := -DP_CheckSight=S4_CheckSightId
RENAME_p_setup  := -DP_SetupLevel=S4_SetupLevelId
RENAME_p_tick   := -DP_Ticker=S4_TickerId
RENAME_p_map    := -DR_PointInSubsector=S4_PIS_map -DP_BlockLinesIterator=S4_BlockLinesIterator \
                   -DP_TeleportMove=S4_TeleportMoveId
RENAME_p_maputl := -DR_PointInSubsector=S4_PIS_maputl
RENAME_p_mobj   := -DR_PointInSubsector=S4_PIS_mobj
RENAME_g_game   := -DR_PointInSubsector=S4_PIS_game

demos: $(S)/doom
	@mkdir -p $(S)/wad
	@ln -sf $(abspath $(WAD)) $(S)/wad/doom.wad
	@ln -sf $(abspath $(B)/OODOOM.WAD) $(S)/wad/oodoom.wad
	@for d in 1 2 3; do \
		HOME=$(abspath $(S)) DOOMWADDIR=$(abspath $(S)/wad) $(S)/doom -timedemo demo$$d > $(S)/demo$$d.log 2>&1; \
		echo "== demo$$d"; grep '^s4 ' $(S)/demo$$d.log; \
		if grep -q '^s4 DIFFERENT' $(S)/demo$$d.log || ! grep -q '^s4 the same: ' $(S)/demo$$d.log; then \
			echo "demo$$d: the model and id's differ, or no report"; exit 1; fi; \
		n=$$(sed -n 's/^Error: timed \([0-9]*\) gametics.*/\1/p' $(S)/demo$$d.log); \
		t=$$(sed -n 's/^s4 \([0-9]*\) tics of play.*/\1/p' $(S)/demo$$d.log); \
		if [ -z "$$n" ] || [ "$$n" != "$$t" ]; then \
			echo "demo$$d: cut short: timed '$$n' gametics, the model's tics of play '$$t'"; exit 1; fi; \
	done

$(S)/doom: $(OBJ)
	$(HOSTCC) -o $@ $(OBJ) -lm

$(S)/obj/%.o: %.c $(wildcard doom/*.h) spikes/s4/Makefile
	@mkdir -p $(dir $@)
	$(HOSTCC) $(CFLAGS) $(RENAME_$(basename $(notdir $<))) -c -o $@ $<

vecmem:
	python3 -I spikes/s4/vecmem.py $(WAD)

.PHONY: demos vecmem
