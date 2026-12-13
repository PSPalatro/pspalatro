Testing scaffolding

Unit tests (host):

- Run from `tests/unit`:

```sh
make
make run
```

The unit tests compile with `-DHOST_TEST` to avoid PSP headers.

Scoring regression — golden scripted hands (#955):

- `tests/unit/test_events_score.c` plays scripted hands through the REAL
  scoring chain (hand detection `game_get_selected_poker_hand`, base tables
  `game_init_logic` in game_state.c, per-card chips `game_util_get_card_chips`,
  and the score coroutine `automated_event_score` via the unity build) and
  asserts golden chips/mult/score — high card, pair, straight, flush,
  full house, flush five, plus enhancement / edition / joker / xmult
  interactions. Any drift in scoring math fails with an assertion.

- Fast standalone target (~10ms, no emulator):

```sh
make -C tests/unit golden
```

- Also wired into `make -C tests/unit run` (suite `test_events_score`).

Integration (emulator):

- `tests/integration/build_and_run_ppsspp.sh` is a helper script that demonstrates how to pack/run the PSP build on PPSSPP. Edit the script to point to your `PPSSPP` executable and to the built `EBOOT.PBP`.

- `tests/integration/ppsspp_headless_smoke.sh` is the headless CI smoke. Two modes:

  - `golden` (default) — deterministic pspautotests-style frame test: boots a
    `RENDER_TEST=1 FRAMEBUFFER_DUMP=1` EBOOT headless, waits for the game's own
    frame-120 framebuffer dump, and compares it against the committed golden in
    `tests/integration/golden/`. See `tests/integration/golden/README.md` for
    provisioning, regeneration and the current black-frame known limit.

    ```sh
    make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1
    bash tests/integration/ppsspp_headless_smoke.sh \
      --eboot EBOOT.PBP --runtime <deployed-game-dir> --home /tmp/smoke-home
    ```

  - `test_results` — legacy in-emulator assert protocol: boots a `TEST_MODE=1`
    EBOOT and asserts `test_results.json` status is `ok`.

    ```sh
    make EBOOT.PBP TEST_MODE=1
    bash tests/integration/ppsspp_headless_smoke.sh \
      --mode test_results --eboot EBOOT.PBP --assets assets --home /tmp/smoke-home
    ```
