# sprite_poc — standalone PSP sprite render PoC (PSPGU, no PSPGL).
# Builds EBOOT.PBP, deploys it + PNGs to the PPSSPP memstick, and runs it.

PATH := /Users/Scott/pspdev/bin:$(PATH)

PSPSDK = $(shell psp-config --pspsdk-path)
PPSSPP = /opt/homebrew/bin/PPSSPP
MEMSTICK = $(HOME)/.config/ppsspp/PSP
# ms0:/PSP/GAME/ maps to memstick/GAME/ in PPSSPP (ms0: root IS the PSP dir,
# see game Makefile ASSETS_DST = memstick/SAVEDATA/... for ms0:/PSP/SAVEDATA).
APPDIR = $(MEMSTICK)/GAME/SpritePoc

TARGET = sprite_poc
OBJS = main.o

# Phase 3: sprite list generated from assets/manifest.json (single source of truth)
sprite_poc_filelist.h: ../assets/manifest.json gen_filelist.py
	python3 gen_filelist.py > $@
main.o: sprite_poc_filelist.h
.DEFAULT_GOAL := all

PNGS = $(shell python3 gen_filelist.py --names)
PNGSRC = $(addprefix ../assets/generated/recipes/,$(PNGS))

CFLAGS = -O2 -G0 -Wall -Wno-unused-label -march=allegrex
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
LIBS = -lpspgu -lpspgum -lm

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Sprite PoC

include $(PSPSDK)/lib/build.mak

deploy: EBOOT.PBP
	mkdir -p $(APPDIR)
	cp EBOOT.PBP $(APPDIR)/
	cp $(PNGSRC) $(APPDIR)/
	@ls -1 $(APPDIR) | tr '\n' ' '; echo

run: deploy
	@bash ../scripts/close-ppsspp.sh || true
	$(PPSSPP) $(abspath EBOOT.PBP)

# No CLI screenshot flag in this PPSSPP build -> launch, press F12 (PPSSPP's
# screenshot key saves to memstick/screenshots/), copy the newest shot in.
shot: deploy
	@bash ../scripts/close-ppsspp.sh || true
	@rm -rf $(MEMSTICK)/screenshots && mkdir -p $(MEMSTICK)/screenshots
	@$(PPSSPP) --windowed $(abspath EBOOT.PBP) >/dev/null 2>&1 &
	@sleep 6
	@osascript -e 'tell application "System Events" to key code 111' 2>/dev/null; \
	 sleep 2; \
	 SHOT=$$(ls -t $(MEMSTICK)/screenshots/*.png 2>/dev/null | head -1); \
	 if [ -n "$$SHOT" ]; then cp "$$SHOT" screenshot.png; echo "shot -> screenshot.png"; \
	 else echo "no PPSSPP screenshot captured"; fi
	@osascript -e 'tell application "PPSSPP" to quit' 2>/dev/null || true

.PHONY: deploy run shot
