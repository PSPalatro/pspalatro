# RUN SETUP — spec for PSPalatro
# Canvas: 480x272 px
# Verified positions from PPSSPP dump (3 Jul 22:23 build)

[ELEMENTS]
# Format: NAME   TYPE   TEXT            X    Y    W    H    COLOR       TEXT_COLOR  FOCUS
  rs_backdrop  LABEL  ""               0    0   480  272   0xFF0A0618  0x00000000  0
  rs_panel     ZSTACK ""              70   26   340  220   0xFF1A1A2E  0x00000000  0
  rs_title     LABEL  "New Run"       70   71   340   16   0x00000000  0xFFFFFFFF  0
  rs_deck_area LABEL  ""              70   89   340   48   0x00000000  0x00000000  0
  rs_arrow_l   LABEL  "<"            190   89   16   44   0x00000000  0xFF555555  0
  rs_card_pre  ZSTACK ""             240   89   32   44   0x00000000  0x00000000  0
  rs_arrow_r   LABEL  ">"            290   89   16   44   0x00000000  0xFF555555  0
  rs_deck_name LABEL  ""              70  137   340   14   0x00000000  0xFFEEEECC  0
  rs_deck_desc LABEL  ""              70  153   340   14   0x00000000  0xFF999999  0
  rs_stake_area LABEL  ""             70  171   340   66   0x00000000  0x00000000  0
  rs_stake_lbl LABEL  "Stake"         70  171   340   14   0x00000000  0xFFAAAAAA  0
  rs_chips_row HBOX   ""              70  187   340   22   0x00000000  0x00000000  0
  rs_stake_name LABEL ""              70  213   340   14   0x00000000  0xFFEEEECC  0
  rs_stake_desc LABEL ""              70  229   340   14   0x00000000  0xFF999999  0
  rs_start_btn BUTTON "Start Run"    130  247   100   22   0xFF4488CC  0xFFFFFFFF  0
  rs_back_btn  BUTTON "Back"         250  247   100   22   0xFF222244  0xFF888888  0

[CONSTRAINTS]
  no_overlap: true
  max_pool_used: 80
  max_pool_peak: 80

[TEXTURES_REQUIRED]
  # g_enhancers_texture — love archive (loaded)
  # g_8bit_deck_low_texture — love archive (loaded)
  # g_chips_texture — love archive (loaded)
