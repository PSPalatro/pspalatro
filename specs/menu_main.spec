# MAIN MENU — spec for PSPalatro
# Canvas: 480x272 px
# Background: 0xFF050C1D (solid dark blue from animated background fill)
# All positions relative to (0,0) = top-left of screen
#
# Verified against PPSSPP dump output (frame 2 after boot):
#   menu: ZSTACK id=0 ch=8 xywh=(0,0,480,272)
#     [0] LABEL   xywh=(100,10,280,20)  nf=0 col=0xFFFFFFFF  foc=0 txt="BALATRO"
#     [1] BUTTON  xywh=(100,80,280,20)  nf=0 col=0xFF1D64B4  foc=1 txt="CONTINUE"
#     [2] BUTTON  xywh=(100,103,280,20) nf=0 col=0xFF1D64B4  foc=0 txt="PLAY"
#     [3] BUTTON  xywh=(100,126,280,20) nf=0 col=0xFF6666CC  foc=0 txt="CHALLENGES"
#     [4] BUTTON  xywh=(100,149,280,20) nf=0 col=0xFF2E7D5C  foc=0 txt="COLLECTION"
#     [5] BUTTON  xywh=(100,172,280,20) nf=0 col=0xFFE38A00  foc=0 txt="OPTIONS"
#     [6] BUTTON  xywh=(100,195,280,20) nf=0 col=0xFFE13C3C  foc=0 txt="QUIT"
#     [7] HBOX    xywh=(0,248,480,24)   nf=0 col=0x00000000  foc=0 txt=""
#
# NOTE: CONTINUE is conditional — only present when game_has_save_data().
#       When absent, PLAY shifts to Y=80 and becomes the first focusable.

[ELEMENTS]
# Format:  NAME       TYPE    TEXT            X     Y     W     H     COLOR       TEXT_COLOR  FOCUS
  title     LABEL   "BALATRO"           100   10   280   20   0xFFFFFFFF  0x00000000   0
  continue  BUTTON  "CONTINUE"          100   80   280   20   0xFF1D64B4  0xFFFFFFFF   1
  play      BUTTON  "PLAY"              100  103   280   20   0xFF1D64B4  0xFFFFFFFF   0
  challenge BUTTON  "CHALLENGES"        100  126   280   20   0xFF6666CC  0xFFFFFFFF   0
  collect   BUTTON  "COLLECTION"        100  149   280   20   0xFF2E7D5C  0xFFFFFFFF   0
  options   BUTTON  "OPTIONS"           100  172   280   20   0xFFE38A00  0xFFFFFFFF   0
  quit      BUTTON  "QUIT"              100  195   280   20   0xFFE13C3C  0xFFFFFFFF   0
  bottombar HBOX    ""                     0  248   480   24   0x00000000  0x00000000   0

[CONSTRAINTS]
  # All elements must be within 0..480 x 0..272
  no_overlap: true
  max_pool_used: 50
  max_pool_peak: 50
  max_texture_vram: 13000000

[NAVIGATION]
  # Circular vertical list with wrap.
  # CONTINUE appears only when save data exists.
  # Without CONTINUE, PLAY wraps to QUIT.
  continue.up = quit
  continue.down = play
  play.up = continue
  play.down = challenge
  challenge.up = play
  challenge.down = collect
  collect.up = challenge
  collect.down = options
  options.up = collect
  options.down = quit
  quit.up = options
  quit.down = continue
  wrap: true

[TEXTURES_REQUIRED]
  # None — menu uses only colored buttons and font rendering

[TEXTURES_OPTIONAL]
  # No optional textures for the main menu
