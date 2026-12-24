// ═══════════════════════════════════════════════════════════════════════════
// PSP Color Constants — ABGR Format
// ═══════════════════════════════════════════════════════════════════════════
//
// IMPORTANT: All colors here are in ABGR byte order: 0xAABBGGRR.
//
// Basic COLOR_* constants (COLOR_WHITE, COLOR_RED, COLOR_TEXT_RED, etc.)
// are in types.h.  UI-specific colors (COLOR_SHOP_RED, COLOR_GOLD, etc.)
// are here in colors.h.
//
// This matches the PSP hardware convention for vertex colors
// (graphics_draw_solid_quad, graphics_draw_text), texture palette colors
// (convert_8888_to_4444), and framebuffer pixels.
//
// Naming convention: COLOR_* reflects ON-SCREEN appearance.
//   COLOR_SHOP_RED = 0xFF2424D4 → renders as brick red on screen
//   COLOR_GOLD     = 0xFF20A5DA → renders as gold/brown on screen
//
// Conversion from RGBA (0xAARRGGBB) to ABGR: swap R and B bytes.
// Gray-scale values (R=G=B) and pure green (0xFF00FF00) are identical
// in both formats.
//
// ═══════════════════════════════════════════════════════════════════════════

#pragma once
#ifndef RGBA_TO_PSP
#define RGBA_TO_PSP(r, g, b, a)                                                                                        \
    ((uint32_t)((a) & 0xFF) << 24 | (uint32_t)((b) & 0xFF) << 16 | (uint32_t)((g) & 0xFF) << 8 | (uint32_t)((r) & 0xFF))
#endif

// ── Canonical Palette (standardized across all screens) ────────────
// These are the primary color names to use in all UI/screen code.
// No raw hex values should appear outside this header.
//
// ## Text Colors
#define COLOR_TEXT_PRIMARY RGBA_TO_PSP(255, 238, 238, 255) // Warm white — main body text (#FFEEEE)
#define COLOR_TEXT_DIM RGBA_TO_PSP(136, 136, 136, 255)     // Grey — disabled/secondary text (#888888)
#define COLOR_TEXT_ON_GOLD RGBA_TO_PSP(40, 30, 8, 255)     // Near-black — text on a gold/yellow fill (#281E08)
#define COLOR_TEXT_MONEY COLOR_GAME_MONEY                  // Gold — money values, $5 etc.

// ## Interface
#define COLOR_BUTTON_PRIMARY RGBA_TO_PSP(221, 170, 85, 255)   // Gold — confirm/primary action (Balatro gold) (#DDAA55)
#define COLOR_BUTTON_DANGER RGBA_TO_PSP(204, 85, 85, 255)     // Red — destructive/quit/discard (#CC5555)
#define COLOR_BUTTON_DISABLED RGBA_TO_PSP(102, 85, 85, 255)   // Greyed-out button (#665555)
#define COLOR_BUTTON_HIGHLIGHT RGBA_TO_PSP(68, 102, 238, 255) // Blue (#4466EE) — focused/highlighted button

// ## Background / Backdrop
#define COLOR_BG RGBA_TO_PSP(38, 36, 26, 255)       // Dark bg (felt substitute, pause modal) (#26241A)
#define COLOR_BACKDROP OVERLAY_BACKDROP_COLOR       // Semi-transparent black overlay
#define COLOR_MODAL_BG 0xFF444237                   // #374244 — the reference's BLACK, the page of every subpage
#define COLOR_BORDER RGBA_TO_PSP(255, 255, 255, 68) // Subtle white border (27% alpha) (#FFFFFF)

// ## Scoring (convenience aliases for Balatro G.C.)
#define COLOR_CHIPS COLOR_GAME_CHIPS // Blue — chips value
#define COLOR_MULT COLOR_GAME_MULT   // Red — mult value
#define COLOR_XMULT COLOR_GAME_XMULT // Red — xMult indicator

// ── In-run panel (docs/design/specs/sidebar.md §6.3, panel.md §1) ──
// The sampled values quantise on the PSP: #3A4E51 -> #304050 and #1A2123 ->
// #102020. Use the quantised values so the screen and the table agree.
#define COLOR_PANEL_FRAME RGBA_TO_PSP(48, 64, 80, 255)       // #304050 — region 32 (sidebar.md §6.3 #3A4E51)
#define COLOR_PANEL_CONTENTS RGBA_TO_PSP(16, 32, 32, 255)    // #102020 — region 47 (sidebar.md §6.3 #1A2123)
#define COLOR_PANEL_BORDER_RED RGBA_TO_PSP(215, 79, 67, 255) // #D74F43 — 32's three-sided border
// #2746: the play area no longer paints a fill — its flat #305040 covered the
// felt plasma with a rectangle darker than the art around it. Kept as the
// palette's record of that colour; do not re-paint region 53 with it.
#define COLOR_PANEL_TABLE                                                                                              \
    RGBA_TO_PSP(48, 80, 64, 255) // #305040 — the old region 53 fill (sidebar.md §6.3 #3A5B47 play area)
#define COLOR_PANEL_CARD RGBA_TO_PSP(64, 64, 80, 255) // #404050 — a card face (sidebar.md §6.3 #424E54)

// ── Common UI element colors ──────────────────────────────────────
#define COLOR_PANEL_BG RGBA_TO_PSP(51, 51, 51, 255)        // Generic panel/row background (#333333)
#define COLOR_ROW_BG COLOR_PANEL_BG                        // List row background
#define COLOR_SEPARATOR RGBA_TO_PSP(68, 68, 68, 255)       // Separator line color (#444444)
#define COLOR_BUTTON_GREY RGBA_TO_PSP(85, 85, 85, 255)     // Default button background (#555555)
#define COLOR_BUTTON_SORT RGBA_TO_PSP(74, 106, 138, 255)   // Sort button background (#4A6A8A)
#define COLOR_TITLE_TEXT RGBA_TO_PSP(221, 221, 221, 255)   // Screen title text (#DDDDDD)
#define COLOR_BODY_TEXT RGBA_TO_PSP(170, 170, 170, 255)    // Body/secondary text (#AAAAAA)
#define COLOR_SUBTLE_TEXT RGBA_TO_PSP(136, 136, 136, 255)  // Subtle/fine-print text (#888888)
#define COLOR_OVERLAY_PANEL RGBA_TO_PSP(17, 17, 17, 204)   // Semi-transparent overlay bg (#111111)
#define COLOR_OVERLAY_PANEL2 RGBA_TO_PSP(51, 34, 34, 204)  // Semi-transparent overlay panel (#332222)
#define COLOR_TEXT_SHADOW RGBA_TO_PSP(0, 0, 0, 128)        // Text shadow (50% black) (#000000)
#define COLOR_TEXT_SHADOW2 RGBA_TO_PSP(0, 0, 0, 170)       // Text shadow (67% black) (#000000)
#define COLOR_WHITE_HINT RGBA_TO_PSP(255, 255, 255, 68)    // Placeholder/border hint (27% white) (#FFFFFF)
#define COLOR_CREAM_TEXT RGBA_TO_PSP(204, 221, 238, 255)   // Cream/warm text (deck labels) (#CCDDEE)
#define COLOR_CREAM_BRIGHT RGBA_TO_PSP(255, 238, 238, 255) // Bright cream text (#FFEEEE)
#define COLOR_CREAM_DIM RGBA_TO_PSP(238, 204, 204, 255)    // Dim cream text (#EECCCC)
#define COLOR_MUTED_WHITE RGBA_TO_PSP(255, 255, 255, 170)  // Muted white text (67% alpha) (#FFFFFF)
#define COLOR_MUTED_GREY RGBA_TO_PSP(128, 128, 128, 128)   // Muted grey (50% alpha) (#808080)
#define COLOR_DIM_EMPTY RGBA_TO_PSP(0, 0, 0, 21)           // Dim empty slot (#000000)
#define COLOR_SOLD_OVERLAY RGBA_TO_PSP(34, 34, 34, 64)     // Sold item overlay (#222222)
#define COLOR_DIM_HINT RGBA_TO_PSP(0, 0, 0, 68)            // Dim stub (27% black) (#000000)
#define COLOR_DIM_CARD COLOR_DIM_CARD_BG                   // alias
#define COLOR_DISCOVERED_BG RGBA_TO_PSP(85, 68, 51, 255)   // Collection discovered item bg (#554433)

// ── Shop-specific colors (ABGR) ────────────────────────────────────
#define COLOR_SHOP_RED RGBA_TO_PSP(212, 36, 36, 255)     // brick red — SHOP banner, Next Rnd button (#D42424)
#define COLOR_SHOP_GREEN RGBA_TO_PSP(43, 168, 64, 255)   // forest green — Reroll button (#2BA840)
#define COLOR_GOLD RGBA_TO_PSP(218, 165, 32, 255)        // gold — SHOP text, marquee lights (#DAA520)
#define COLOR_SHOP_BG RGBA_TO_PSP(17, 22, 23, 255)       // dark inner panel background (#111617)
#define COLOR_YELLOW_ICON RGBA_TO_PSP(255, 215, 0, 255)  // Y icon (Next Rnd) (#FFD700)
#define COLOR_BLUE_ICON RGBA_TO_PSP(68, 136, 204, 255)   // X icon (Reroll) (#4488CC)
#define COLOR_TEAL_ACCENT RGBA_TO_PSP(88, 192, 234, 255) // teal accent (used in sidebar) (#58C0EA)
#define COLOR_DARK_PANEL RGBA_TO_PSP(14, 28, 34, 255)    // dark blue-black (price tag bg) (#0E1C22)

// ── Generic colors (ABGR) ──────────────────────────────────────────
#define COLOR_RGBA_WHITE RGBA_TO_PSP(255, 255, 255, 255)      // #FFFFFF
#define COLOR_RGBA_BLACK RGBA_TO_PSP(0, 0, 0, 255)            // #000000
#define COLOR_RGBA_GREEN RGBA_TO_PSP(0, 255, 0, 255)          // pure green (R=B=0, same in both formats) (#00FF00)
#define COLOR_RGBA_GREY RGBA_TO_PSP(136, 136, 136, 255)       // grey (R=G=B, same in both formats) (#888888)
#define COLOR_RGBA_DARK_GREY RGBA_TO_PSP(68, 68, 68, 255)     // #444444
#define COLOR_RGBA_LIGHT_GREY RGBA_TO_PSP(192, 192, 192, 255) // #C0C0C0

// ── UI accent colors (ABGR) — ponytail: replaces raw hex at call sites ──
#define COLOR_ACCENT_BLUE RGBA_TO_PSP(43, 168, 224, 255)   // shop prices, selection borders (#2BA8E0)
#define COLOR_PLAY_ORANGE RGBA_TO_PSP(180, 100, 29, 255)   // Play/Next Round/Continue button (#B4641D)
#define COLOR_PLAY_BLUE RGBA_TO_PSP(16, 87, 158, 255)      // #10579E in ABGR — PLAY button
#define COLOR_DARK_PANEL2 RGBA_TO_PSP(26, 36, 38, 255)     // blind card placeholder bg (#1A2426)
#define COLOR_BLIND_RED RGBA_TO_PSP(255, 68, 68, 255)      // blind score text (#FF4444)
#define COLOR_RANK_SUIT_BLUE RGBA_TO_PSP(0, 151, 252, 255) // Rank/Suit button text (#0097FC)
#define COLOR_OPTIONS_BLUE RGBA_TO_PSP(0, 138, 227, 255)   // Options button (#008AE3)
#define COLOR_OPTIONS_ORANGE RGBA_TO_PSP(217, 125, 0, 255) // #D97D00 in ABGR — OPTIONS button
#define COLOR_QUIT_RED RGBA_TO_PSP(207, 66, 66, 255)       // #CF4242 in ABGR — QUIT button
#define COLOR_COLL_GREEN RGBA_TO_PSP(45, 110, 84, 255)     // #2D6E54 in ABGR — COLLECTION button
#define COLOR_SHOP_GREEN2 RGBA_TO_PSP(41, 38, 35, 255)     // shop root bg (#292623)
#define COLOR_GREY_MID COLOR_GAME_GREY                     // mid grey text
#define COLOR_GREY_LIGHT2 RGBA_TO_PSP(204, 204, 204, 255)  // light grey text (#CCCCCC)
#define COLOR_GREY_BTN COLOR_GAME_GREY                     // profile button

// ── Menu screen button colors (ABGR) ──────────────────────────────
#define COLOR_NEW_RUN_RED RGBA_TO_PSP(220, 50, 50, 255)        // Vibrant red — New Run / Continue / Challenges
#define COLOR_CHALLENGE_PURPLE RGBA_TO_PSP(102, 102, 204, 255) // Challenges button (#6666CC)
#define COLOR_STATS_BLUE RGBA_TO_PSP(85, 102, 136, 255)        // Stats button (#556688)
#define COLOR_CREDITS_GREY RGBA_TO_PSP(102, 102, 136, 255)     // Credits button (#666688)

// ── Pause screen colors (ABGR) ───────────────────────────────────
#define COLOR_PAUSE_MODAL_BG RGBA_TO_PSP(38, 36, 26, 255)  // Pause modal panel background (#26241A)
#define COLOR_PAUSE_DECLINE RGBA_TO_PSP(85, 85, 204, 255)  // No/Exit Game button (#5555CC)
#define COLOR_PAUSE_RESTART RGBA_TO_PSP(68, 170, 204, 255) // Restart Run button (#44AACC)
#define COLOR_PAUSE_MENU RGBA_TO_PSP(153, 153, 153, 255)   // Main Menu button (#999999)

// ── Shop-specific colors (ABGR) — Reroll/panel colors ────────────
#define COLOR_REROLL_BG RGBA_TO_PSP(38, 35, 31, 255)  // Reroll button bg (affordable) (#26231F)
#define COLOR_REROLL_DIM RGBA_TO_PSP(51, 51, 85, 255) // Reroll button bg (unaffordable) (#333355)
#define COLOR_ZONE_PANEL RGBA_TO_PSP(42, 38, 35, 31)  // Joker/consumable zone bg (#2A2623)

// ── In-game HUD colors (ABGR) ────────────────────────────────────
#define COLOR_PLAY_GREEN RGBA_TO_PSP(46, 139, 87, 255)  // Play hand button (#2E8B57)
#define COLOR_DISCARD_RED RGBA_TO_PSP(139, 32, 32, 255) // Discard button (#8B2020)
#define COLOR_SELECT_CYAN RGBA_TO_PSP(0, 221, 255, 255) // Selected card outline (#00DDFF)

// ── Blind select colors (ABGR) ───────────────────────────────────
#define COLOR_DIM_CARD_BG RGBA_TO_PSP(32, 30, 20, 255)   // Non-current blind card bg (#201E14)
#define COLOR_SKIP_BUTTON RGBA_TO_PSP(51, 51, 102, 255)  // Skip blind button (#333366)
#define COLOR_BLIND_TEXT RGBA_TO_PSP(204, 204, 204, 255) // Blind card description text (#CCCCCC)
#define COLOR_DARK_GREY_2 RGBA_TO_PSP(68, 68, 68, 255)   // Blind reroll button bg (used) (#444444)
#define COLOR_BOSS_BLIND RGBA_TO_PSP(64, 96, 255, 255)   // Boss blind skull fill (#4060FF)

// ── Collection overlay colors (ABGR) ─────────────────────────────
#define COLOR_OVERLAY_BG RGBA_TO_PSP(17, 17, 17, 204)      // Collection detail panel bg (#111111)
#define COLOR_COLL_BACKDROP RGBA_TO_PSP(16, 4, 8, 136)     // Collection main backdrop (#100408)
#define COLOR_UNDISCOVERED_BG RGBA_TO_PSP(34, 34, 34, 255) // Undiscovered item row bg (#222222)
#define COLOR_PROFILE_CLOSE RGBA_TO_PSP(85, 85, 85, 255)   // Profile close button / border (#555555)

// ── Sidebar-specific colors (ABGR) ───────────────────────────────
#define COLOR_SIDEBAR_PANEL_BG RGBA_TO_PSP(84, 90, 94, 255)       // Lower panel background (#545A5E)
#define COLOR_SIDEBAR_BG RGBA_TO_PSP(46, 26, 26, 255)             // Darkest sidebar fill (#2E1A1A)
#define COLOR_SIDEBAR_PANEL RGBA_TO_PSP(68, 34, 34, 255)          // Score/chips panel background (#442222)
#define COLOR_SIDEBAR_INNER RGBA_TO_PSP(85, 51, 51, 255)          // Inner view/score elements (#553333)
#define COLOR_SIDEBAR_CHIPS_BG RGBA_TO_PSP(68, 26, 26, 255)       // Chips block background (#441A1A)
#define COLOR_SIDEBAR_MULT_BG RGBA_TO_PSP(26, 26, 68, 255)        // Mult block background (#1A1A44)
#define COLOR_SIDEBAR_ICON_DOT RGBA_TO_PSP(255, 255, 255, 230)    // Icon indicator dot (#FFFFFF)
#define COLOR_SIDEBAR_HAND_LEVEL RGBA_TO_PSP(255, 204, 136, 255)  // Hand level text (#FFCC88)
#define COLOR_SIDEBAR_BLIND_BADGE RGBA_TO_PSP(255, 136, 136, 255) // Blind badge indicator (#FF8888)
#define COLOR_SIDEBAR_CHIP_GOLD RGBA_TO_PSP(200, 160, 96, 255)    // Small blind chip indicator (#C8A060)
#define COLOR_SIDEBAR_CHIP_RED RGBA_TO_PSP(255, 96, 64, 255)      // Boss blind chip indicator (#FF6040)
#define COLOR_SIDEBAR_XMULT_AMBER RGBA_TO_PSP(255, 170, 0, 255)   // xMult value label (#FFAA00)
#define COLOR_SIDEBAR_MULT_RED COLOR_GAME_MULT                    // Alias: mult red
#define COLOR_SIDEBAR_WALLET_GOLD COLOR_GAME_MONEY                // Alias: wallet gold
#define COLOR_SIDEBAR_ANTE_GOLD COLOR_GAME_GOLD                   // Alias: ante gold
// The in-game header's objectives box (create_UIBox_HUD_blind's `G.C.DYN_UI.DARK`,
// functions/UI_definitions.lua:1213) — the sidebar's only panel that is not baked art.
#define COLOR_SIDEBAR_OBJECTIVES_BOX RGBA_TO_PSP(17, 17, 17, 255) // #111111

// ── Sidebar spec §6.3 surfaces (#2528) ──
// These are the SAMPLED hexes from the §6.3 palette. The table also records what
// RGBA4444 makes of them — #2C3536, #2B3635 and #2E3338 all land on (32,48,48),
// #1A2123 on (16,32,32) — and that collapse is what the screen shows, because the
// PSP's vertex colour is 4444. RGBA_TO_PSP only *packs* the bytes into ABGR; the
// quantisation is the hardware's and happens after it. So these constants are the
// source values, and the quantised column in the table describes the pixels they
// produce. Writing the quantised numbers here instead would be the same pixels
// plus a second copy of the arithmetic — the mismatch §6.3 warns a later reader
// not to "correct" in either direction.
#define COLOR_SIDEBAR_BAND_BG RGBA_TO_PSP(39, 47, 50, 255)    // #272F32 — the band container (G1)
#define COLOR_SIDEBAR_FIELD RGBA_TO_PSP(74, 86, 90, 255)      // #4A565A — raised value fields (G1)
#define COLOR_SIDEBAR_BLIND_TINT RGBA_TO_PSP(23, 58, 94, 255) // #173A5E — blind-select fallback
// #2737: the panel itself, for the component path. COLOR_SIDEBAR_BG above is the
// blinds screen's card art and must not be retargeted under it.
#define COLOR_SIDEBAR_FILL RGBA_TO_PSP(49, 58, 61, 255)      // #313A3D — the rail
#define COLOR_SIDEBAR_FRAME RGBA_TO_PSP(191, 199, 213, 255)  // #BFC7D5 — fallback rail rule
#define COLOR_SIDEBAR_EDGE RGBA_TO_PSP(43, 54, 53, 255)      // unused: the containers have no rims
#define COLOR_SIDEBAR_TILE RGBA_TO_PSP(31, 37, 39, 255)      // #1F2527 — a stat tile (G1)
#define COLOR_SIDEBAR_RAIL_EDGE RGBA_TO_PSP(43, 54, 53, 255) // fallback left edge of the rail

// #2744: Balatro's G.C.L_BLACK (#4F6367) — the action-tray container shared by the
// main menu (#2455/#2732) and the in-game bottom rail.
#define COLOR_TRAY_L_BLACK RGBA_TO_PSP(79, 99, 103, 255)

// ── In-game bottom rail, reference source construction (prototype B) ──────
// The reference's create_UIBox_buttons() (UI_definitions.lua:976-1014) reads its
// fills straight from G.C: Play Hand = BLUE, Discard = RED, Rank/Suit = ORANGE;
// disabled verbs = UI.BACKGROUND_INACTIVE; shadows = 0.3 black; the Sort Hand
// container = UI.TRANSPARENT_DARK fill with a 1.5u outline mixed white/JOKER_GREY.
// Kept as named rail constants so the screen never spells a literal and the
// semantic G.C. aliases can move without moving the rail.
#define COLOR_RAIL_PLAY RGBA_TO_PSP(0, 157, 255, 255)           // #009DFF G.C.BLUE
#define COLOR_RAIL_DISCARD RGBA_TO_PSP(254, 95, 85, 255)        // #FE5F55 G.C.RED
#define COLOR_RAIL_SORT RGBA_TO_PSP(253, 162, 0, 255)           // #FDA200 G.C.ORANGE
#define COLOR_RAIL_INACTIVE RGBA_TO_PSP(102, 102, 102, 255)     // #666666 G.C.UI.BACKGROUND_INACTIVE
#define COLOR_RAIL_SORT_FILL RGBA_TO_PSP(34, 34, 34, 34)        // #22222222 G.C.UI.TRANSPARENT_DARK
#define COLOR_RAIL_SORT_OUTLINE RGBA_TO_PSP(236, 238, 242, 255) // #ECEEF2 mix(WHITE, JOKER_GREY, 0.7)
#define COLOR_RAIL_SORT_EMBOSS RGBA_TO_PSP(165, 167, 169, 255)  // #A5A7A9 darken(outline, 0.3) — line_emboss=1
#define COLOR_RAIL_SHADOW RGBA_TO_PSP(0, 0, 0, 77)              // 30% black shadow

// ── Sidebar spec §6.3 accents (the palette that supersedes §4's text hexes) ──
// §4 described the build before the 21 Oct palette was agreed; where the two
// disagree, §6.3 is the design. Chips, mult and money are the three accents the
// player reads at a glance, and they are sampled from the reference rather than
// picked from a text theme.
#define COLOR_SIDEBAR_CHIPS_TEXT RGBA_TO_PSP(0, 153, 255, 255)  // #0099FF — chips value (§6.3)
#define COLOR_SIDEBAR_MULT_TEXT RGBA_TO_PSP(255, 85, 85, 255)   // #FF5555 — mult value (§6.3)
#define COLOR_SIDEBAR_MONEY_TEXT RGBA_TO_PSP(255, 187, 85, 255) // #FFBB55 — cash value / ante numerator (§6.3)
#define COLOR_SIDEBAR_SIGN_GOLD RGBA_TO_PSP(243, 200, 40, 255)  // #F3C828 — shop marquee subtitle (§3)

// ── Sidebar spec §4 runtime label colour ──
#define COLOR_SIDEBAR_LABEL RGBA_TO_PSP(160, 160, 160, 255)    // #A0A0A0 — "Round score" label
#define COLOR_SIDEBAR_TARGET_RED RGBA_TO_PSP(242, 68, 68, 255) // #F24444 — blind target score (in-game header)

// ── Enhancement/Edition card colors (ABGR) ───────────────────────
#define COLOR_ENH_FOIL_BORDER RGBA_TO_PSP(68, 136, 204, 255) // Foil edition border (blue) (#4488CC)
#define COLOR_ENH_HOLO_BORDER RGBA_TO_PSP(182, 89, 155, 255) // Holographic edition border (purple) (#B6599B)
#define COLOR_ENH_POLY_BORDER RGBA_TO_PSP(218, 165, 32, 255) // Polychrome edition border (gold) (#DAA520)

// ── Collection category button colors (ABGR) ────────────────────
#define COLOR_COLL_CAT_PURPLE RGBA_TO_PSP(182, 89, 155, 255) // Collection cat 3 — purple (#B6599B)
#define COLOR_COLL_CAT_PINK RGBA_TO_PSP(255, 136, 176, 255)  // Collection cat 4 — light pink (#FF88B0)
#define COLOR_COLL_CAT_BLUE RGBA_TO_PSP(34, 126, 230, 255)   // Collection cat 5 — blue (#227EE6)
#define COLOR_COLL_CAT_GREEN RGBA_TO_PSP(113, 204, 46, 255)  // Collection cat 6 — green (#71CC2E)
#define COLOR_COLL_CAT_ORANGE RGBA_TO_PSP(219, 152, 52, 255) // Collection cat 7 — orange (#DB9834)

// ── Settings tab colors (ABGR) ──────────────────────────────────
#define COLOR_SETTINGS_BG RGBA_TO_PSP(60, 79, 86, 255) // Slate teal (#3C4F56) — settings panel bg
#define COLOR_BACK_AMBER RGBA_TO_PSP(217, 119, 6, 255) // Amber (#D97706) — legacy back button bg
// #2770: the reference's sub-page palette (globals.lua G.C): RED is the default
// button (UI_definitions.lua:614), GOLD the primary CTA, L_BLACK the inner surface.
#define COLOR_SUBPAGE_SURFACE RGBA_TO_PSP(79, 99, 103, 255) // #4F6367 L_BLACK
#define COLOR_BUTTON_RED RGBA_TO_PSP(254, 95, 85, 255)      // #FE5F55 RED
#define COLOR_BUTTON_GOLD RGBA_TO_PSP(234, 192, 88, 255)    // #EAC058 GOLD
#define COLOR_BUTTON_ORANGE RGBA_TO_PSP(253, 162, 0, 255)   // #FDA200 ORANGE — the reference's Back row
#define COLOR_BACK_ORANGE RGBA_TO_PSP(255, 136, 68, 255)    // Orange (#FF8844) — back button bg (settings-modal spec)
#define COLOR_STEPPER_BG RGBA_TO_PSP(170, 136, 68, 255)     // Brown/orange (#AA8844) — stepper buttons
#define COLOR_TOGGLE_BG RGBA_TO_PSP(68, 170, 68, 255)       // Green — toggle buttons (#44AA44)

// ── Shadow colors (ABGR) ─────────────────────────────────────────
#define COLOR_SHADOW_DEFAULT RGBA_TO_PSP(0, 0, 0, 96)    // Default node shadow (#000000)
#define COLOR_SHADOW_MODAL RGBA_TO_PSP(0, 0, 0, 144)     // Modal/overlay shadow (#000000)
#define COLOR_BORDER_HINT RGBA_TO_PSP(255, 255, 255, 64) // Hint/prompt border (25% white) (#FFFFFF)
#define COLOR_BUTTON_BG RGBA_TO_PSP(85, 85, 85, 255)     // #555555

// ── Enhancement badge colors (ABGR) ──────────────────────────────
#define COLOR_ENH_BONUS RGBA_TO_PSP(90, 175, 107, 255)           // Green  — Bonus +30 chips (#5AAF6B)
#define COLOR_ENH_MULT RGBA_TO_PSP(212, 36, 36, 255)             // Red    — Mult +4 (#D42424)
#define COLOR_ENH_WILD RGBA_TO_PSP(182, 89, 155, 255)            // Purple — Wild (#B6599B)
#define COLOR_ENH_GLASS RGBA_TO_PSP(43, 168, 224, 255)           // Blue   — Glass (#2BA8E0)
#define COLOR_ENH_STEEL COLOR_GAME_GREY                          // Grey   — Steel
#define COLOR_ENH_STONE RGBA_TO_PSP(136, 102, 68, 255)           // Brown  — Stone (#886644)
#define COLOR_ENH_GOLD RGBA_TO_PSP(255, 215, 0, 255)             // Gold   — Gold (#FFD700)
#define COLOR_ENH_LUCKY RGBA_TO_PSP(90, 175, 107, 255)           // Green  — Lucky (#5AAF6B)
#define COLOR_EDITION_FOIL RGBA_TO_PSP(68, 136, 204, 255)        // Blue (#4488CC)
#define COLOR_EDITION_HOLOGRAPHIC RGBA_TO_PSP(182, 89, 155, 255) // Purple (#B6599B)
#define COLOR_EDITION_POLYCHROME RGBA_TO_PSP(218, 165, 32, 255)  // Gold (#DAA520)
#define COLOR_EDITION_NEGATIVE RGBA_TO_PSP(0, 0, 0, 255)         // Black (#000000)

// ── In-game screen colors (ABGR) ─────────────────────────────────
// #2746: the joker/consumable zone's fill. It read as "the tray's shadow" at
// 0.40; the shadow is only a 2 px sliver behind it, so the fill is what the eye
// weighs. 0.28 keeps the zone distinct from the felt without the dark mass.
#define COLOR_ZONE_BG RGBA_TO_PSP(0, 0, 0, 71)          // Joker/consumable zone bg (#000000)
#define COLOR_HAND_AREA_SHADOW RGBA_TO_PSP(0, 0, 0, 51) // Hand area shadow (#000000)
#define COLOR_DROP_SHADOW RGBA_TO_PSP(0, 0, 0, 64)      // Drop shadow (#000000)
// #2746: the play area's shadow — the hand band and the joker/consumable trays
// share it (0.20 black; pad, radius and offset are the one `panel_shadow`
// config, so the objects cannot drift apart).
#define COLOR_SHADOW_SOFT RGBA_TO_PSP(0, 0, 0, 51)
#define COLOR_TEXT_OVERLAY RGBA_TO_PSP(255, 255, 255, 170)      // Semi-transparent white text (#FFFFFF)
#define COLOR_TEXT_OVERLAY_HIGH RGBA_TO_PSP(255, 255, 255, 204) // Higher opacity overlay text (#FFFFFF)
#define COLOR_HAND_SEL_OUTLINE RGBA_TO_PSP(255, 136, 68, 255)   // Blue selection outline (#FF8844)
#define COLOR_TEXT_WARNING RGBA_TO_PSP(102, 102, 255, 255)      // Warning/danger text (#6666FF)
#define COLOR_REROLL_CHIP_BG RGBA_TO_PSP(170, 68, 119, 170)     // Reroll chip icon bg (in-game) (#AA4477)

// ── In-game: card selection (ABGR) ───────────────────────────────
#define COLOR_SEL_RANK_SUIT RGBA_TO_PSP(136, 68, 255, 255) // Card selection border (rank/suit highlight) (#8844FF)
#define COLOR_SEL_DOT_GOLD RGBA_TO_PSP(0, 204, 255, 255)   // Selection dot — gold (#00CCFF)
#define COLOR_SEL_DOT_RED RGBA_TO_PSP(255, 68, 68, 255)    // Selection dot — red (#FF4444)
#define COLOR_SEL_DOT_GREY RGBA_TO_PSP(136, 136, 136, 255) // Selection dot — grey (unselected) (#888888)
#define COLOR_FELT_STANDARD                                                                                            \
    RGBA_TO_PSP(80, 132, 110, 255) // Real Balatro felt #50846e (was 0xFF1B5E20 — too dark to read on screen)
#define COLOR_FELT_BOSS RGBA_TO_PSP(32, 46, 58, 255)        // Boss blind — redder/brown felt (#202E3A)
#define COLOR_PROGRESS_GREEN RGBA_TO_PSP(0, 255, 0, 255)    // Progress bar — full (#00FF00)
#define COLOR_PROGRESS_YELLOW RGBA_TO_PSP(255, 255, 0, 255) // Progress bar — partial (#FFFF00)
#define COLOR_PROGRESS_BLUE RGBA_TO_PSP(0, 136, 255, 255)   // Progress bar — boss (#0088FF)

// ── Shop screen colors (ABGR) ────────────────────────────────────
#define COLOR_SHOP_PANEL_BG RGBA_TO_PSP(42, 38, 35, 31)       // Joker/consumable zone bg (#2A2623)
#define COLOR_SHOP_REROLL_BG RGBA_TO_PSP(38, 35, 31, 255)     // Reroll button bg (#26231F)
#define COLOR_SHOP_VPRICE_BG RGBA_TO_PSP(17, 17, 17, 255)     // Voucher price tag bg (#111111)
#define COLOR_SHOP_SHIMMER RGBA_TO_PSP(255, 255, 255, 18)     // Card shimmer overlay (#FFFFFF)
#define COLOR_SHOP_SHADOW RGBA_TO_PSP(0, 0, 0, 68)            // Zone shadow (#000000)
#define COLOR_SHOP_TEXT_MUTED RGBA_TO_PSP(255, 255, 255, 128) // Muted counter text (#FFFFFF)
#define COLOR_SHOP_OUTLINE RGBA_TO_PSP(204, 204, 204, 128)    // Card outline (#CCCCCC)
#define COLOR_SHOP_BORDER_HINT RGBA_TO_PSP(255, 255, 255, 64) // Hint/prompt border (#FFFFFF)
// Balatro G.C.RARITY: blue=common, green=uncommon, red=rare, purple=legendary
#define COLOR_RARITY_COMMON RGBA_TO_PSP(0, 157, 255, 255)      // G.C.RARITY[1] — blue (#009DFF)
#define COLOR_RARITY_UNCOMMON RGBA_TO_PSP(75, 194, 146, 255)   // G.C.RARITY[2] — green (was 0xFF44AA44) (#4BC292)
#define COLOR_RARITY_RARE RGBA_TO_PSP(254, 95, 85, 255)        // G.C.RARITY[3] — red (was 0xFF4488CC) (#FE5F55)
#define COLOR_RARITY_LEGENDARY RGBA_TO_PSP(178, 108, 187, 255) // G.C.RARITY[4] — purple (was 0xFFDDA800) (#B26CBB)
#define COLOR_SHOP_UNAFFORDABLE RGBA_TO_PSP(51, 51, 85, 255)   // Dimmed red for unaffordable items (#333355)

// ── Blind select (#2750) ───────────────────────────────────────────────────
// The reference's own palette, computed from G.C in globals.lua: the card is
// mix(BLACK, L_BLACK, .5) mixed with the blind's colour, Small is
// mix(BLUE, BLACK, .6), Big is
// mix(ORANGE, BLACK, .6), the boss takes its own boss_colour, and the skip row
// uses UI.BACKGROUND_INACTIVE / TEXT_INACTIVE.
#define COLOR_BLIND_CARD RGBA_TO_PSP(67, 83, 86, 255)         // #435356 — the base the tint mixes from
#define COLOR_BLIND_SMALL RGBA_TO_PSP(22, 121, 180, 255)      // #1679B4
#define COLOR_BLIND_BIG RGBA_TO_PSP(174, 124, 27, 255)        // #AE7C1B
#define COLOR_BLIND_SKIP_BG RGBA_TO_PSP(102, 102, 102, 255)   // #666666
#define COLOR_BLIND_SKIP_TEXT RGBA_TO_PSP(136, 136, 136, 255) // #888888

// ── Joker rarity indicator colors (used in shop for rarity box on joker cards) ──
#define COLOR_JOKER_RARITY_COMMON RGBA_TO_PSP(204, 204, 204, 255)  // Grey — common joker rarity (#CCCCCC)
#define COLOR_JOKER_RARITY_UNCOMMON RGBA_TO_PSP(68, 170, 68, 255)  // Green — uncommon joker rarity (#44AA44)
#define COLOR_JOKER_RARITY_LEGENDARY RGBA_TO_PSP(0, 168, 221, 255) // Gold — legendary joker rarity (#00A8DD)

// ── Card face & scoring colors (ABGR) ────────────────────────────
#define COLOR_CARD_FACE_BG RGBA_TO_PSP(240, 248, 255, 255) // Card face off-white (#F0F8FF)
#define COLOR_CARD_OVERLAY_TINT                                                                                        \
    RGBA_TO_PSP(255, 0, 0, 80) // Card overlay tint — RED (was 0x50FF0000 = blue, ABGR bug) (#FF0000)
#define COLOR_CARD_PLAYED_TINT                                                                                         \
    RGBA_TO_PSP(102, 102, 102, 102)                          // Played/greyed overlay — dark grey, ~40% alpha (#666666)
#define COLOR_CARD_DEBUFF_X RGBA_TO_PSP(255, 0, 0, 176)      // Debuff X bars — red, ~69% alpha (#FF0000)
#define COLOR_SCORE_SLOT_BG RGBA_TO_PSP(92, 58, 26, 255)     // Scored card slot bg (blue) (#5C3A1A)
#define COLOR_SCORE_SLOT_OUT1 RGBA_TO_PSP(140, 90, 42, 255)  // Scored slot outline (mid blue) (#8C5A2A)
#define COLOR_SCORE_SLOT_OUT2 RGBA_TO_PSP(172, 122, 58, 255) // Scored slot outline (bright blue) (#AC7A3A)
#define COLOR_SCORE_MODAL_CHIPS RGBA_TO_PSP(74, 58, 26, 255) // Scoring modal — chips side bg (#4A3A1A)
#define COLOR_SCORE_MODAL_MULT RGBA_TO_PSP(26, 26, 58, 255)  // Scoring modal — mult side bg (#1A1A3A)

// ─── Stake chip colors (ui_run_setup.c) ──────────────────────────────────
#define COLOR_STAKE_GREEN RGBA_TO_PSP(68, 204, 68, 255)   // Green stake (#44CC44)
#define COLOR_STAKE_BLUE RGBA_TO_PSP(136, 136, 255, 255)  // Blue stake (#8888FF)
#define COLOR_STAKE_PURPLE RGBA_TO_PSP(204, 68, 204, 255) // Purple stake (#CC44CC)
#define COLOR_STAKE_ORANGE RGBA_TO_PSP(255, 136, 68, 255) // Orange stake (#FF8844)
#define COLOR_STAKE_GOLD RGBA_TO_PSP(255, 204, 0, 255)    // Gold stake (#FFCC00)

// ─── RGBA→ABGR conversion macro ──────────────────────────────────────
// Input: RGBA byte values (e.g. R=52, G=99, B=67, A=255 for #346343)
// Output: 32-bit ABGR value for PSP (AABBGGRR byte order)
#ifndef RGBA_TO_PSP
#define RGBA_TO_PSP(r, g, b, a)                                                                                        \
    ((uint32_t)((a) & 0xFF) << 24 | (uint32_t)((b) & 0xFF) << 16 | (uint32_t)((g) & 0xFF) << 8 | (uint32_t)((r) & 0xFF))
#endif

// ─── Game Background Colors ───────────────────────────────────────────
// Original Balatro background: dark green felt (#346343, R=52 G=99 B=67)
#define COLOR_BG_GAME RGBA_TO_PSP(52, 99, 67, 255) // Dark green felt
#define COLOR_BG_SHOP RGBA_TO_PSP(52, 99, 67, 255) // Same felt for shop
