# Makefile for card render visual test — standalone PSP binary
#
# Build:   make test-visual        (from the repo root — the root build generates
#                                  build/generated/tex_manifest.h, which this unity
#                                  TU includes; a bare `make` HERE fails on a clean
#                                  tree with "generated/tex_manifest.h: No such file")
# Clean:   make clean
# Run:     ppsspp EBOOT.PBP
#
# This test renders a grid of test cards using the same atlas-backed
# pipeline (game_draw_card + card_draw_overlays) as the main game,
# but without booting game logic, UI, audio, or input.

TARGET = test_card_render
OBJS = test_main.o

PSPSDK = $(shell psp-config --pspsdk-path)
PSPDIR = $(shell psp-config --psp-prefix)

CFLAGS  = -Isrc -I../../../src -I../../../build -I../../../src/hal -w -G0 -Ofast
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LDFLAGS = -Wl,--allow-multiple-definition -Wl,-zmax-page-size=128
LIBS = -lpspgum -lpspgu -lm -lz -lpspctrl

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Card Render Test

include $(PSPSDK)/lib/build.mak

# Unity-style dependency: rebuild when card rendering sources change
test_main.o: ../../../src/card_render_atlas.c ../../../src/card_render.c ../../../src/graphics.c ../../../src/texture_stats.c ../../../src/lazy_tex.c
