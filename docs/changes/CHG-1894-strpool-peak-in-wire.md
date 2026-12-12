# CHG-1894-strpool-peak-in-wire
## The string ring's overflow instrumentation was never read by anything

## What the code claims

`src/ui/ui_builders.c` documents two protections for the 128-slot UI string ring:

```c
//   * peak tracking (ui_strpool_peak) — sizes the ring from measured need
//     rather than the old guess of 128;
//   * a LOG_WARN on the first wrap (ui_strpool_wraps) — recycling a slot is
//     the one thing that can still corrupt a same-frame reader.
#define UI_STRPOOL_SLOTS 128
```

The first claim is false. `UI_STRPOOL_SLOTS` is a compile-time constant, and
`g_ui_strpool_peak` is written but never read: `ui_strpool_peak()` is exported in
`src/ui.h:204` and has **no callers**. Neither does `ui_strpool_wraps()`.

So the ring never grows. The warning fires, which is genuinely useful, but the
half of the design that was supposed to make the warning *unnecessary* was never
implemented — a measurement was taken, published as an API, and then never used.

## Why it matters

The ring exists because a slot evicted a live node's string and the screen showed
the wrong text, silently. The fix made the corruption loud but did nothing to
prevent it. A caller that exceeds 128 formats in one frame is still corrupting
text; it is merely logging about it now.

This is not hypothetical. A live run on `v3203_37e4a1fd` logged
`ui string ring wrapped (128 slots in one frame) — a caller may still hold an
earlier slot`. That build reached 128 formats in a single frame during ordinary
play.

Note the logged value is the constant `UI_STRPOOL_SLOTS`, not the measured peak,
so the warning cannot say *how far* past the limit it went. `g_ui_strpool_peak`
held that number at the time and it went unread.

## Correction: the hazard the warning describes cannot occur in current code

Checking every consumer of a `ui_strpool_fmt()` / `ui_strpool_str()` result
(50 sites) shows each one **copies immediately**. There are exactly three routes,
and all three end in `ui_set_text()` (`src/ui/ui.c:534`), which `memcpy`s into
the node's own `text_buf`:

```
ui_set_text(n, X)   -> copies into text_buf
ui_label(X, ...)    -> ui_set_text              (ui.c:1166-1169)
ui_button(X, ...)   -> ui_set_text              (ui.c:1148)
```

The one that looks like a retention site is not:
`ui_builders.c:1584` assigns the result to a local `const char *label`, but
passes it to `ui_button` two lines later with only `ui_zstack` in between, which
does not touch the ring. So the pointer is live for two statements and copied
within them.

This matters because #1335 already removed the real hazard. `ui.c:513-517`
records it: 39 sites used to park a `ui_strpool_fmt()` result in `node->text`,
and the ring reused those slots under live nodes — one node silently showing
another's string. `ui_set_text` was the fix, and the invariant is now
`node->text` always points at `node->text_buf`, never at a caller buffer or a
recycled slot.

**So the warning is currently a false alarm.** A wrap still recycles slots, but
no node holds one, so there is nothing to corrupt. The text —
"a caller may still hold an earlier slot" — describes a hazard that #1335 closed
and that no current call site can re-open without deliberately bypassing
`ui_set_text`.

That does not make the instrumentation useless: the warning is the tripwire that
would fire if someone reintroduced a retention site. But it does mean the
overflow is **not** currently corrupting text, and this record's earlier
framing — that play is "still corrupting text, now with a log line attached" —
is wrong and is corrected here.

## Fix order

`g_ui_strpool_idx` and `g_ui_strpool_peak` are **only** reset inside
`ui_strpool_slot()` when the ring wraps — `g_ui_strpool_idx = 0` at
`ui_builders.c:1489`, and `g_ui_strpool_peak` is never reset at all. There is no
per-frame UI reset anywhere in `src/ui/`; the closest thing,
`ui_clear_all_focus()`, is focus-only and is called from `src/screen/shop.c:1399`.

Two consequences:

1. **`g_ui_strpool_peak` is a lifetime total, not a peak.** It climbs with every
   format the process ever does, so it cannot be used to size a per-frame ring
   even once it is read. A live run reached 4761 frames without a wrap, which is
   consistent with the index still counting from process start.

2. **The hazard is not same-frame, as the comment states.** With no per-frame
   reset, a slot is recycled every 128 formats *however many frames that spans* —
   in the observed run, tens of frames. So the corruption window a caller must
   worry about is much wider than "the same frame", and the warning's own
   wording understates it.

The fix therefore needs a real per-frame reset first; sizing the ring from the
peak is not possible until the peak means per frame. That is a larger change
than this record, and it is the change that should be made.

Given the correction above, this is a **hygiene** fix rather than a corruption
fix: the ring wraps, the measurement behind the comment is dead, and the warning
overstates a hazard #1335 already closed.

## Evidence

- `grep -rn "ui_strpool_peak()" src/` returns no callers
- `grep -rn "ui_strpool_wraps()" src/` returns no callers
- `UI_STRPOOL_SLOTS` is a fixed `#define`, not a computed size
- `g_ui_strpool_idx` reset only at the wrap site; no per-frame reset in `src/ui/`
- device log on `v3203_37e4a1fd`: `ui string ring wrapped (128 slots in one frame)`
- device run on `v3211_1d1a16e1`: 4761 frames, 0 wraps — so the overflow is
  screen-specific, not general play
