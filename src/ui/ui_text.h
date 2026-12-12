#pragma once

// ui_text.h — the node text seam (#2422)
//
// One owner for everything that happens when text is assigned to a node:
//
//   * the bounded copy — text lands in the node's own storage, never a caller's
//     stack buffer and never a recycled slot of ui_builders.c's string ring
//     (#1335). Before that copy existed, 39 sites parked a ui_strpool_fmt()
//     result in node->text and the ring's 128 slots were reused under live
//     nodes: one node silently rendered another's string.
//   * the ref-buffer alias rule — assigning a node's own text back to it is a
//     re-point, not a self-copy. This is the ref-based refill path; the rule
//     lives here so no caller writes it.
//   * truncation reporting — an over-long string is cut to capacity - 1 and
//     *reported* once per distinct node name (LOG_WARN), and counted for tests.
//     Silent truncation is how the old path hid its evictions.
//
// Builders assign through ui_text_set() and never see the capacity; readers keep
// reading node->text directly (a read is not an ownership question). The
// interface is three calls wide, and ui_text_capacity() is the only place a
// caller can learn the byte bound — so a caller that must stage a string asks
// the seam instead of knowing "64".
//
// Every builder calls the seam directly as of #2423; the legacy `ui_set_text`
// forwarder is gone, so `ui_text_set` is the only name for assignment and this
// header is the whole surface.

struct UINode;

// Assign text to a node. Copies at most ui_text_capacity() - 1 bytes into the
// node's own storage and points node->text at it, so the node owns its text. A
// source at or over capacity is truncated to capacity - 1 and reported. A NULL
// node is ignored; NULL text is empty text. A source that is already the node's
// own text is a re-point, not a copy.
void ui_text_set(struct UINode *n, const char *s);

// The node text capacity in bytes, including the NUL terminator. This is the
// bound the seam owns: a string of ui_text_capacity() bytes or more is
// truncated to ui_text_capacity() - 1.
int ui_text_capacity(void);

// How many over-long strings the seam has truncated (0 = every string fit).
int ui_text_truncations(void);
