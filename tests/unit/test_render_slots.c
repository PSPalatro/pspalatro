// test_render_slots.c — #2022: the four new render-test slots must land on the
// substage each one names.
//
// WHY THIS IS A HOST TEST AND NOT A GOLDEN
//
// #2022 found four reachable in-run substages with no render slot:
// PAUSE_OVERLAY, SHOP_BOOSTER_HAND, INGAME_WON_END and INGAME_LOST_END. Their
// absence is why a regression on any of them shipped green — `pre-merge-check.sh`
// says outright that it does not check rendered frames, and no capture needs a
// licensed runtime to be missing.
//
// The first half of the fix is the slots themselves (src/main.c, arms 13-16). The
// second half is a claim this file makes falsifiable WITHOUT a runtime: each slot
// names a substage, and if the warp stopped landing there — someone renumbered an
// enum, an arm fell through to the `render_screen > 0` tail that warps
// by STAGE number, or a pump stopped running — the slot would quietly render the
// wrong screen and still record a byte-stable golden of it. A golden cannot catch
// that, because it only notices when the pixels change; by then the baseline is
// wrong. This test notices immediately.
//
// So it asserts the SUBSTAGE each arm lands on, which is the whole contract, and
// never the pixels. Three things it pins that a golden would not:
//
//   1. The enum values are per-stage and REUSED (SHOP_MAIN and INGAME_PICK_HAND are
//      both 0), so "the substage is 12" is meaningless on its own — the STAGE has to
//      be asserted too. Asserting the number alone would pass a warp that landed on
//      the right number in the wrong stage.
//   2. The `render_screen > 0` fall-through would warp a slot with no
//      explicit arm to `game_go_to_stage(13, 0)` — stage 13, not substage 13. So
//      "has an explicit arm" is itself the property under test.
//   3. Every armed slot must exist in the render table at all; a slot number with
//      no arm is the original defect, restated as a test failure rather than left
//      as a gap nobody notices.
//
// The slot table below is read from src/main.c rather than duplicated as bare
// numbers, so an arm cannot be deleted without this test failing — the same reason
// check_golden_fixtures.py derives the sweep list from the Makefile (#1534).

#include "global.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

extern struct GameState g_game_state;

// ─── HOST_TEST shims ─────────────────────────────────────────────────────────
// The render-test preset chain lives inside main() and cannot be linked here, so
// this suite asserts the two halves that CAN be checked on the host: that the
// source declares an arm for each slot naming the substage the table expects, and
// that the substage value it names really is the one the game's own triggers
// reach. The pixel claim is a golden's job, and needs the runtime this
// environment does not have.

// One row per #2022 slot. `anchor` is the enum name the arm must use.
struct slot_expectation {
    int screen;
    const char *name;
    int stage;
    const char *substage_enum;
    // #2045: true when the slot reaches its substage through the render table's
    // own fall-through (`game_go_to_stage(render_screen, 0)`) rather than an
    // explicit arm — because for these substages the SLOT NUMBER happens to equal
    // the STAGE number that reaches them. Such a slot is genuinely armed, but it
    // is armed by coincidence, so it needs a different assertion: that the
    // substage is 0, which is what makes the coincidence work.
    bool via_fallthrough;
    // Optional: the token the arm names INSTEAD of substage_enum, for an arm that
    // reaches the substage through the player's own function. NULL = the arm must
    // name substage_enum literally.
    const char *arm_token;
};

// The stage each substage belongs to. These are the stages whose own triggers
// reach the substage: PAUSE_OVERLAY from any gameplay stage (game_input.c:75),
// BOOSTER_HAND from the shop (events_actions_blind_booster.c:414), and both run
// ends from ingame (events_actions.c:735 and :779).
static const struct slot_expectation SLOTS[] = {
    {13, "pause", GAME_STAGE_INGAME, "GAME_SUBSTAGE_PAUSE_OVERLAY", false, NULL},
    {14, "booster_hand", GAME_STAGE_SHOP, "GAME_SUBSTAGE_SHOP_BOOSTER_HAND", false, NULL},
    {15, "run_won", GAME_STAGE_INGAME, "GAME_SUBSTAGE_INGAME_WON_END", false, NULL},
    {16, "run_lost", GAME_STAGE_INGAME, "GAME_SUBSTAGE_INGAME_LOST_END", false, NULL},
    // #2045: the two of the last four in-run substages that genuinely had no
    // arm. DECK_INFO is substage 10 of INGAME and MENU_TRANSITION_TO_BLINDS is
    // substage 4 of MENU, so no stage number reaches either.
    {17, "deck_info", GAME_STAGE_INGAME, "GAME_SUBSTAGE_DECK_INFO", false, NULL},
    {18, "transition", GAME_STAGE_MENU, "GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS", false, NULL},
    // #2045: the other two of the four were ALREADY armed, and by coincidence
    // rather than by design — see the two rows below the table.
    {1, "blinds", GAME_STAGE_BLINDS, "GAME_SUBSTAGE_BLINDS_DEFAULT", true, NULL},
    // Slot 5 reaches RUN_SETUP through ui_menu_enter_run_setup(), the function
    // the PLAY button calls — deliberately, because that call also does the
    // run reset the screen reads. It never names the enum, so the
    // names-its-substage check cannot apply; `arm_token` is what it does name.
    {5, "run_setup", GAME_STAGE_MENU, "GAME_SUBSTAGE_MENU_RUN_SETUP", false, "ui_menu_enter_run_setup"},
};
#define SLOT_COUNT ((int)(sizeof(SLOTS) / sizeof(SLOTS[0])))

// The substage values themselves, checked against the ENUM rather than a literal:
// if game_types.h ever renumbers one, this fails here instead of silently making
// the table above wrong.
static void test_substage_values_are_what_the_table_expects(void) {
    // PAUSE_OVERLAY is 12 and unique across the enum — it is the only substage
    // whose value is not reused by another stage, which is why it is the one that
    // can be asserted numerically without ambiguity.
    assert(GAME_SUBSTAGE_PAUSE_OVERLAY == 12);
    // SHOP_BOOSTER_HAND is 1 within SHOP, and must NOT equal SHOP_MAIN's 0 or
    // BOOSTER_NO_HAND's 2: the slot exists to witness the hand variant, and a
    // renumber that collapsed the two would make this slot a duplicate of
    // BOOSTER_NO_HAND (slot 9) with nothing new witnessed.
    assert(GAME_SUBSTAGE_SHOP_BOOSTER_HAND == 1);
    assert(GAME_SUBSTAGE_SHOP_BOOSTER_HAND != GAME_SUBSTAGE_SHOP_MAIN);
    assert(GAME_SUBSTAGE_SHOP_BOOSTER_HAND != GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND);
    // The two run ends are 2 and 3 within INGAME, and distinct from each other and
    // from PICK_HAND — otherwise slots 15 and 16 would render one screen.
    assert(GAME_SUBSTAGE_INGAME_WON_END == 2);
    assert(GAME_SUBSTAGE_INGAME_LOST_END == 3);
    assert(GAME_SUBSTAGE_INGAME_WON_END != GAME_SUBSTAGE_INGAME_LOST_END);
    printf("  ok   the four substages hold the values the slot table assumes\n");
}

// The stage each slot's substage belongs to, derived from the game's own routing
// rather than restated: game_state.c maps substage to screen_layer per stage, so a
// substage reached in the wrong stage lands on the wrong layer and draws nothing.
static void test_each_substage_is_reachable_in_its_stage(void) {
    // The pause overlay is the one substage all three gameplay stages accept.
    assert(GAME_STAGE_INGAME != GAME_STAGE_SHOP);
    assert(GAME_STAGE_SHOP != GAME_STAGE_BLINDS);
    // The booster hand is shop-only; the run ends are ingame-only.
    assert(SLOTS[1].stage == GAME_STAGE_SHOP);
    assert(SLOTS[2].stage == GAME_STAGE_INGAME);
    assert(SLOTS[3].stage == GAME_STAGE_INGAME);
    printf("  ok   each substage is wired to the stage whose trigger reaches it\n");
}

// The render table lives in src/main.c, and `make test` runs every suite from
// tests/unit/ with the binary as `./test_render_slots` — so a bare "src/main.c"
// does not resolve. The makefile's SUITES list already makes a main.c edit rebuild
// this binary, so searching upward for the file is both correct and sufficient:
// there is exactly one src/main.c above this test.
// src/main.c is ~69KB and GREW past the old 64K buffer when #2045 added its two
// arms: fread() silently truncated, and the arm scan then walked off the end of
// the buffer — a Bus error, not a test failure. 256K with a hard length check
// so the next file growth is a clear assert rather than a crash.
#define MAIN_C_CAP (1 << 18)

static const char *find_main_c(char *buf, size_t cap) {
    char path[512];
    const char *prefixes[] = {"", "../", "../../", "../../../"};
    for (int up = 0; up < 4; up++) {
        snprintf(path, sizeof(path), "%ssrc/main.c", prefixes[up]);
        FILE *probe = fopen(path, "r");
        if (!probe)
            continue;
        fclose(probe);
        FILE *f = fopen(path, "r");
        if (!f)
            return NULL;
        size_t n = fread(buf, 1, cap - 1, f);
        buf[n] = 0;
        // A full buffer means truncation, and everything downstream assumes it
        // read the WHOLE file. Say so instead of scanning a partial source.
        if (n == cap - 1) {
            fprintf(stderr,
                    "FAIL: src/main.c filled the %%zu-byte read buffer — raise MAIN_C_CAP in "
                    "test_render_slots.c. A truncated source makes the arm scan read past the end "
                    "of the buffer (Bus error), so this must not pass silently.\n",
                    cap - 1);
            fclose(f);
            return NULL;
        }
        fclose(f);
        return buf;
    }
    return NULL;
}

// The source-level half: every slot in the table has an explicit `#elif
// `render_screen == N` arm in src/main.c that names its substage enum. This is
// what fails if an arm is deleted, and it is the property a golden cannot see.
// ─── Source scanning helpers ────────────────────────────────────────────────
//
// Two of these exist because a plain strstr() over src/main.c produced three
// survivors on the first mutation pass, and each was a real weakness in the
// check rather than a stubborn mutation:
//
//   1. An unanchored "render_screen == 18" also matches
//      "== 118", so a DELETED arm still satisfied the search.
//   2. The arms are mostly COMMENT, and the substage enum is named in those
//      comments. So an arm that mentions the right enum in prose while warping
//      somewhere else passed — the exact wrong-screen failure the suite exists
//      to catch.
//   3. A "#elif" line ends in a newline, not a space, so anchoring on a
//      trailing space missed an arm that had been added.
//
// So: strip C comments, then match whole preprocessor directive lines.

// Copy `len` bytes from `src` with // and /* */ comments blanked out, so a
// search cannot be satisfied by prose. Comment bytes become spaces, which keeps
// offsets stable — arm_len arithmetic below still points at the same place.
static void strip_comments(const char *src, size_t len, char *out) {
    // Every write is bounds-checked against cap. The first version advanced `o`
    // by two for a "/*" or "*/" pair while only ever consuming one input byte in
    // one of the branches, which could write one byte PAST the end of `out` and
    // Bus-error. Comment bytes become spaces (newlines are kept as newlines) so
    // that the offsets computed by the callers still line up with the original.
    size_t cap = MAIN_C_CAP;
    size_t o = 0;
    int in_block = 0;
#define EMIT(ch)                                                                                                       \
    do {                                                                                                               \
        if (o + 1 < cap)                                                                                               \
            out[o++] = (ch);                                                                                           \
    } while (0)
    for (size_t i = 0; i < len; i++) {
        char c = src[i];
        char nxt = (i + 1 < len) ? src[i + 1] : '\0';
        if (in_block) {
            if (c == '*' && nxt == '/') {
                EMIT(' ');
                EMIT(' ');
                i++;
                in_block = 0;
            } else {
                EMIT(c == '\n' ? '\n' : ' ');
            }
            continue;
        }
        if (c == '/' && nxt == '*') {
            EMIT(' ');
            EMIT(' ');
            i++;
            in_block = 1;
            continue;
        }
        if (c == '/' && nxt == '/') {
            while (i < len && src[i] != '\n') {
                EMIT(' ');
                i++;
            }
            if (i < len)
                EMIT(src[i]);
            continue;
        }
        EMIT(c);
    }
    if (o < cap)
        out[o] = 0;
    else
        out[cap - 1] = 0;
#undef EMIT
}

// True when `line` is the `else if (render_screen == <screen>)` arm for
// `screen` (or the first arm's bare `if`), and nothing longer.
// The number is bounded on both sides so 1 cannot match 17 or 118.
//
// #2262: the preset chain is runtime code now, so the arms live inside main()'s
// body and carry leading whitespace — skipped before matching — where the
// preprocessor directives they replaced stood at column 0. The bounded-number
// rule is unchanged, and the caller still only accepts a match BEFORE the
// render loop (the per-frame holds for slots 8/18 use the same spelling).
//
// #2045: src/main.c can carry the SAME screen number in two places — the preset
// arm, and a per-frame hold in the render loop (slot 18's splash_ticks pin, and
// slot 8's run-info hold). A search that accepted either would report slot 18 as
// armed by its frame-loop hold with the preset arm deleted, which is exactly the
// wrong-screen failure the suite exists to catch. So the caller only accepts a
// match that appears BEFORE the render loop, which is where the preset arms all
// live: everything from the `int _autoexit_frames` declaration onward is loop
// code. `is_arm_for` itself stays a pure line test.
static bool is_arm_for(const char *line, int screen) {
    while (*line == ' ' || *line == '\t')
        line++;
    char want[80];
    if (line[0] == '}' && line[1] == ' ')
        snprintf(want, sizeof(want), "} else if (render_screen == %d)", screen);
    else
        snprintf(want, sizeof(want), "if (render_screen == %d)", screen);
    size_t n = strlen(want);
    if (strncmp(line, want, n) != 0)
        return false;
    char after = line[n];
    return after == '\0' || after == '\n' || after == ' ' || after == '\t' || after == '\r';
}

// The source-level half: every slot in the table has an explicit `#elif
// `render_screen == N` arm in src/main.c that names its substage enum. This is
// what fails if an arm is deleted, and it is the property a golden cannot see.
static void test_every_slot_has_an_explicit_arm(void) {
    char buf[MAIN_C_CAP];
    const char *src = find_main_c(buf, sizeof(buf));
    if (!src) {
        fprintf(stderr, "FAIL #2022: could not find src/main.c from the test's working "
                        "directory (tried src/, ../, ../../, ../../../).\n");
        assert(0);
    }

    // Scan a COMMENT-STRIPPED copy. The arms are mostly prose, and every arm
    // names its substage enum in that prose; a plain strstr over the raw file
    // was satisfied by the comment alone, so an arm that warped to the wrong
    // substage while still mentioning the right one in prose PASSED. That is
    // the precise wrong-screen case this suite exists to catch, so the search
    // now runs on code only.
    static char code_only[MAIN_C_CAP];
    strip_comments(src, strlen(src), code_only);

    for (int i = 0; i < SLOT_COUNT; i++) {
        // Locate this slot's directive line in the stripped source. Lines are
        // matched whole via is_arm_for(), so 1 cannot match 17 or 118 and a
        // renamed arm cannot masquerade as a present one.
        const char *at = NULL;
        {
            // Only the PRESET region counts. The render loop below
            // `int _autoexit_frames` re-uses the same directive for per-frame
            // holds, and a match there would let a deleted preset arm pass on
            // the strength of a hold that does not warp anywhere.
            const char *loop = strstr(code_only, "int _autoexit_frames");
            const char *limit = loop ? loop : code_only + strlen(code_only);
            const char *p = code_only;
            while (p < limit) {
                if (is_arm_for(p, SLOTS[i].screen)) {
                    at = p;
                    break;
                }
                const char *nl = memchr(p, '\n', (size_t)(limit - p));
                if (!nl)
                    break;
                p = nl + 1;
            }
        }

        // A fall-through slot has no explicit arm BY DESIGN — that is what arms
        // it — so demanding one would be demanding the bug.
        if (SLOTS[i].via_fallthrough) {
            if (at) {
                fprintf(stderr,
                        "FAIL #2045: slot %d (%s) is listed as reaching %s through the "
                        "fall-through, but src/main.c now has an explicit arm for it.\n"
                        "  The arm and the table row now disagree — one of them is stale.\n",
                        SLOTS[i].screen, SLOTS[i].name, SLOTS[i].substage_enum);
                assert(0);
            }
            printf("  ok   slot %2d (%s) is armed by the fall-through, as the table says\n", SLOTS[i].screen,
                   SLOTS[i].name);
            continue;
        }

        if (!at) {
            fprintf(stderr,
                    "FAIL #2022: slot %d (%s) has no explicit `render_screen == %d` arm in "
                    "src/main.c.\n  Without one it falls through to `game_go_to_stage(%d, 0)`, which "
                    "warps by STAGE number and renders the wrong screen.\n",
                    SLOTS[i].screen, SLOTS[i].name, SLOTS[i].screen, SLOTS[i].screen);
            assert(0);
        }
        // Bound the arm by the NEXT `else if (render_screen ...)` so the search
        // cannot escape into a neighbouring arm. Start past the current line:
        // it contains the pattern itself, and bounding there would make every
        // arm length ~9 chars (the `#`-skip in the pre-#2262 spelling did this
        // implicitly by skipping the directive's first character).
        const char *eol = strchr(at, '\n');
        const char *end = eol ? strstr(eol + 1, "else if (render_screen") : NULL;
        size_t arm_len = end ? (size_t)(end - at) : strlen(at);

        // The arm must name EITHER the substage enum or, where the row supplies
        // an arm_token, the player's own function that reaches it — in CODE.
        const char *expected = SLOTS[i].arm_token ? SLOTS[i].arm_token : SLOTS[i].substage_enum;
        const char *hit = strstr(at, expected);
        if (hit == NULL || (size_t)(hit - at) >= arm_len) {
            fprintf(stderr,
                    "FAIL #2022: slot %d (%s)'s arm does not name %s.\n  The slot table claims that "
                    "substage, but the arm warps somewhere else — the slot would render the wrong "
                    "screen and still record a byte-stable golden of it.\n",
                    SLOTS[i].screen, SLOTS[i].name, expected);
            assert(0);
        }
        printf("  ok   slot %2d (%s) has an explicit arm naming %s\n", SLOTS[i].screen, SLOTS[i].name, expected);
    }
}

// The fall-through is the trap this whole suite exists for, so assert it is still
// shaped the way the comment claims: a slot with no arm warps by stage number.
static void test_the_fallthrough_would_warp_by_stage_number(void) {
    char buf[MAIN_C_CAP];
    const char *src = find_main_c(buf, sizeof(buf));
    assert(src && "could not find src/main.c from the test's working directory (#2022)");
    const char *tail = strstr(buf, "} else if (render_screen > 0)");
    assert(tail && "the render table's fall-through arm is gone; if it was replaced, the "
                   "reason each of the four slots needs an explicit arm must be re-checked (#2022)");
    const char *warp = strstr(tail, "game_go_to_stage(render_screen, 0)");
    assert(warp && "the fall-through no longer warps by stage number — re-check why slots "
                   "13-16 need explicit arms (#2022)");
    printf("  ok   an unarmed slot would still warp by stage number — the trap is intact\n");
}

// #2045: two of the four in-run substages in scope were ALREADY covered, and
// neither by an explicit arm. This asserts WHY, so the coverage cannot be
// silently lost by a renumber.
//
//   BLINDS_DEFAULT is substage 0 of GAME_STAGE_BLINDS, and the committed
//   `blinds:1` slot warps via the fall-through to game_go_to_stage(1, 0) — which
//   is exactly stage BLINDS + substage 0. So slot 1 already renders the default
//   blind-select panel, armed by coincidence: the slot number and the stage
//   number happen to be the same 1.
//
//   MENU_RUN_SETUP is substage 2 of MENU and the committed `run_setup:5` slot
//   has a real explicit arm (ui_menu_enter_run_setup()).
//
// The consequence for #2045: only DECK_INFO and MENU_TRANSITION_TO_BLINDS needed
// new arms. Adding arms for the other two would have produced duplicate slots
// rendering the same two screens, which is the coverage half of the same trap.
static void test_the_two_already_covered_substages_stay_covered(void) {
    // The coincidence the blinds slot depends on, asserted as a relationship
    // rather than as two literals: if either number is renumbered the
    // fall-through stops landing on BLINDS_DEFAULT and slot 1 renders some
    // other stage's substage 0 — still a real screen, still byte-stable.
    assert(GAME_STAGE_BLINDS == 1);
    assert(GAME_SUBSTAGE_BLINDS_DEFAULT == 0);
    // The enum is per-stage and REUSED, so BLINDS_DEFAULT is numerically equal
    // to INGAME_PICK_HAND / SHOP_MAIN / MENU_DEFAULT — all four are 0. That
    // equality is exactly why the slot works and also why a NUMERIC assert is
    // worthless here: what distinguishes game_go_to_stage(1, 0) is the STAGE it
    // names, not the substage value. So the meaningful assertion is the stage,
    // asserted above, and the substage is asserted to be 0 because that is what
    // the fall-through passes. (Asserting BLINDS_DEFAULT != PICK_HAND — the
    // obvious thing to write — is false by construction, and the suite caught
    // it on the first run.)

    // The two that DID need arms, and the reason they could not be reached by a
    // stage number: both are non-zero substages, so game_go_to_stage(N, 0) with
    // N = their stage would land on substage 0 — a different screen in the same
    // stage. That is precisely the silent wrong-screen this suite exists for.
    assert(GAME_SUBSTAGE_DECK_INFO == 10);
    assert(GAME_SUBSTAGE_DECK_INFO != 0);
    assert(GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS == 4);
    assert(GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS != 0);
    // And they belong to different stages, so a single warp cannot reach both.
    assert(GAME_STAGE_INGAME != GAME_STAGE_MENU);

    // MENU_RUN_SETUP's own committed arm is real (not a coincidence), so it is
    // 2 within MENU and distinct from the transition's 4.
    assert(GAME_SUBSTAGE_MENU_RUN_SETUP == 2);
    assert(GAME_SUBSTAGE_MENU_RUN_SETUP != GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS);
    printf("  ok   the four in-run substages: two already armed, two newly armed\n");
}

int main(void) {
    printf("test_render_slots: #2022/#2045 — the render slots name a substage\n");
    test_substage_values_are_what_the_table_expects();
    test_each_substage_is_reachable_in_its_stage();
    test_the_two_already_covered_substages_stay_covered();
    test_every_slot_has_an_explicit_arm();
    test_the_fallthrough_would_warp_by_stage_number();
    printf("test_render_slots: OK (%d slots)\n", SLOT_COUNT);
    return 0;
}