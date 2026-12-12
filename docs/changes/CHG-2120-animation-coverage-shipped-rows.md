---
type: doc
status: done
area: project
tags: [animation, coverage, docs-drift]
---

# CHG-2120-animation-coverage-shipped-rows

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

`docs/design/animation-coverage-2026-09-15.md` is the motion-coverage map
`docs/STATUS.md:84` nominates as authoritative. It listed two items as unimplemented that
had landed: §5.6's jiggle accumulator as *zero callers*, and §4's ranked item 2 as *add the
pitch parameter*.

Every figure in #2120 reproduced on `github/main`:

| claim | issue | measured |
|---|---|---|
| `screen_shake_add_jiggle` call sites | 8 | **8** (3 `events_joker_table.c`, 1 `automated_events.c`, 3 `joker_independent.c`, 1 `screen/booster.c`) |
| `audio_play_sfx_pitched` wired | 15 | **14** call sites + the definition |
| jiggle definition line | `draw_core.c:545` | **`draw_core.c:554`** |
| `audio_play_sfx_pitched` declared | — | `audio_api.h:219` |

The pitch count differs because the issue's figure includes the definition and the
`_from` wrapper's neighbours; 14 is the number of real call sites. Recorded so the next
reader does not re-derive it.

## Approach

The document already has the right mechanism — a `**Corrected <date> (#NNNN):**` marker,
used on §3.5 (#1537) and §5 note 5 (#1543/#1548) — and it states at line 17 that its own
staleness is handled that way. It had simply not been applied here. So every correction
follows the existing convention rather than inventing one, and **each keeps the original
claim visible**, because this document is a dated record of what was missing on 2026-09-15.

**Corrected, with the drifted claim named:**

- **§5.6 row** → *wired*, 8 call sites, definition/declaration lines re-cited.
- **§3.1 row** → *wired*. This one is not in the issue: it carried the *same* two stale
  facts (*`jiggle += 0.7` has no call site*, *eval-type pitch unimplementable*) in a second
  row. Leaving it would have made the table contradict itself.
- **§4 ranked items 1 and 2** → struck through, marked shipped. §5.6's ranked list was
  sending a reader to re-do completed work — the failure #2103 describes on `STATUS.md`.
- **§5 items 1 and 3** → same two facts again, in the section's own list. §5 item 3 (*the
  audio layer cannot vary pitch*) is likewise not named in the issue; found by grepping the
  document's own claims rather than only the rows the report listed.
- **§1 verdict** → re-derived from the table: **37 rows, 31 wired, 5 partial
  (§2.5, §3.3, §3.8, §3.16, §5.8), 0 unimplemented, 1 not audited (§2.2)**. Its shortfall
  sentence named all three places — two of which no longer exist — so the shortfall is now a
  single place, §5.8.

I re-derived the counts by parsing the table rather than editing a number by hand, which is
how the verdict gets to contradict its own table in the first place.

## Two corrections to my own work, both caught by checking rather than assuming

**Row 3.1's status.** I first wrote that the eval-type pitch nuance was *still not
exercised*. Reading the call sites showed `automated_events.c:198`,`:233`,`:275` calling
`audio_play_sfx_pitched(SFX_CHIPS, 0.4f, eval_sound_pitch())` — pitch rising with the score
count, which **is** the eval-type ramp §3.1 called unimplementable. The row is *wired*, not
*partial*, and asserting otherwise would have left a fresh false claim in a document whose
entire subject is not doing that.

**The pitch count.** I wrote 15 into §5 item 3 from the issue's figure before measuring;
the call-site count is 14. Corrected in place.

## What I did not fix

**The 33-vs-37 row total** is a separate disagreement, tracked as **#2113** and not settled
here. My verdict states the counts I derived from the table and names #2113 for the total.

**§3.3 still contradicts its own §5 note 5.** The row reads *hand-counter pulse **no call
site found**; blind sprite `juice_up(0.05,0.02)` **no call site found***, while §5 note 5
was corrected on 2026-09-19 to record both as wired (#1543, #1548) — and both landed
(`934b1fee`, `042fccb4`). I recorded the contradiction in the document rather than rewriting
the row: §3.3's status is #1537's subject, and settling a row needs the call-site grep
applied to *that row*, which is real work I have not done. **This is left open and should be
picked up, not treated as handled.**

## Tasks

- [x] Verify every figure in #2120 against `src/`
- [x] Correct §5.6 and §3.1 rows with dated markers, keeping the original claim
- [x] Correct §4 ranked items 1–2; mark item 3 as the only one outstanding
- [x] Correct §5 items 1 and 3 (same two facts, found by grepping the doc's own claims)
- [x] Re-derive the §1 verdict from the table rather than by hand
- [x] Correct my own row-3.1 and pitch-count errors
- [x] Record the §3.3 vs §5-note-5 contradiction rather than silently rewriting #1537's row
- [ ] Settle the 33-vs-37 row total (#2113)
- [ ] Re-derive §3.3's status from its own call sites (#1537)

## Verification

| | before | after |
|---|---|---|
| §5.6 status | partial, *zero callers* | **wired**, 8 sites |
| §3.1 status | partial, *jiggle no call site* + *pitch unimplementable* | **wired**, both cited |
| §4 items 1–2 | presented as next work | **shipped**, struck through |
| §5 items 1, 3 | dead accumulator / no pitch | **RESOLVED** |
| §1 shortfall | "concentrated in three places" | **one place (§5.8)** |
| stale `zero callers` / `unimplementable` claims | 4 | **0** |

Every `file:line` I wrote was re-grepped against `src/` after the edit: 8 jiggle sites,
14 pitched call sites, `draw_core.c:554`, `draw_api.h:245`, `audio_api.h:219`.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

The root cause is the issue's own point 3 and it is not addressed here: this document is
hand-maintained with no gate, so every landed row is a future stale row. #2103, #2113,
#2114, #2121 and #2123 are the same class, and the class note's conclusion — one checker
that extracts `"<number>"` claims with a nearby named source and compares each against the
file it cites — is the durable fix. #2113's generator (verdict computed from its own table)
is the template for the *wrong-when-written* subclass.

Finding the two unlisted instances (§3.1, §5 items 1 and 3) is the argument for doing this
by grepping the document's claims rather than by editing the rows a report names. Both
extra instances were the *same two facts* appearing elsewhere; a row-scoped fix would have
left the table contradicting itself in three places.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]