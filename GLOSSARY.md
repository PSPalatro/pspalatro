# Glossary

| Term | Definition |
|------|------------|
| dead helper | A C helper with zero `git grep -- src` hits besides its own definition. |
| motion channel | One animation's contribution to a card's painted transform, held on `struct DrawObject` as a multiplier (scale) or addend (angle) and composed at draw by `src/card_motion.h` — never written into the base transform. Six exist: `pop_scale`, `flip_scale`, `flip_angle`, `burn_scale`, `shake_angle`, `exit_scale`. Neutral is the identity (1.0 scale, 0.0 angle), except `exit_scale`, which is gated by `exit_scale_active` because its honest terminal value is 0. |
| base transform | The card's `x/y/angle/scale` on `struct DrawObject` as the **layout** sets it — the hand fan (`src/hand_layout.c`) or an arrange path. Owned by layout, read by the draw, never written by an animation. What remains when every motion channel is at its neutral. |
| sequence clock | The one rate a card sequence runs at: `card_motion_clock_scale()` = `1 / GAMESPEED` from settings, clamped to the shipped speed range. It scales both the movement spring (`move_springs_tick`) and the seeding of the coroutine's count clock (`g_current_speedup`, which `inc_score_count()` may then decay for the scoring numbers only). Distinct from the count clock, which motion does not read. |
| gate-required bookkeeping | Baseline, citation, or fixture churn needed to keep the gates green alongside a src-only change. |
| screen-root slot | Router-owned storage for one screen's node-tree root. Distinct from joker slot (a game-mechanics position in the joker row). |
| node lookup | Resolving a node by integer id through the screen router. Scoped to one screen's tree, not the global table. |
| UI tree core | Node lifecycle plus parent/child linking, layout computation, and lookup. |
| integration line | The line the repo builds from — the canonical repository's `main`, resolved by `scripts/lib/mainline.sh`. A remote is the line by URL, not by name; a local `main` is never it. |
| shadowed ref | A local branch whose name equals a remote-qualified one (`refs/heads/github/main` beside `refs/remotes/github/main`). Git prefers the local branch, so a bare name answers about another commit (#1470, #1559). The resolver returns `SHADOWED`; gates must refuse rather than judge through it. |
| integration refusal | The one documented sentence a resolver state produces (`mainline_refusal`): shadowed, missing, or unavailable. Callers choose the prefix and how loudly to print it; they do not invent a reason. |
| verdict | The machine-readable state a check emits beside its prose (`ok`, `findings`, `could-not-audit`, `skipped`, `missing`, `shadowed`, `stale`, `at-risk`, `error`), declared as data in `scripts/lib/verdict.sh`. Callers read the state, not the summary sentence. |
| tracked-dirty | A checkout whose index or working tree differs from HEAD, ignoring untracked files — what `git checkout .` can discard. `worktree_tracked_dirty` is the single predicate; `worktree_dirty` adds untracked files. |
| edit gate | The verification that answers "did this diff compile, and do the suites it links still pass?" — asked after an edit, answered without the emulator. |
| landing gate | The verification that answers "did this diff move a rendered screen, or stop the game booting?" — asked once when work leaves an agent's hands. |
| release gate | The verification that answers "is this artifact shippable?" — asked once per distributed PBP, and the only tier that runs the whole suite. |
| path map | The relation from a changed path to the host suites that link it and whether it reaches the binary — derived from the suites' own source declarations, never curated. |
| coverage gap | A source in the diff that no host suite links. A verdict, not a silence: it names the path rather than reporting a pass over nothing. |
| sidebar | The parent container of the in-game HUD panel: one column, full screen height, owning the background and the inset that holds its contents. It is **not** the same as the bands inside it. |
| band | A collection of elements inside the sidebar, occupying one fixed rect for the life of the panel and keeping that rect in every phase. Four exist: blind body, score, hand, foot. |
| element | A leaf inside a band — a label, a pill, a button, a sprite. Elements move between bands; bands do not. |
| table | The upper zone of the in-game panel (53), `112,82 300×116`. Holds the player's hand while a hand is being chosen, and the played cards while they score. |
| dock | The lower zone of the in-game panel (54), `112,202 300×70`. Holds the action bar while a hand is being chosen, and the remaining hand once a hand is played. Never both at once — which is why it is not called the hand zone. |
