---
type: issue
status: closed
area: ui
priority: p2
tags: [issue, ui, text]
date: 2026-09-20
---

# #1689 - Text Fit Followups

**Historical** — a closed issue's record, kept for the thread from the fix back to its cause.

## TL;DR
> Fix blind card's objective label drawing at card's own face, not 1.0.

## Problem
The blind card's objective label was being drawn at position 1.0 instead of at the card's own face position.

## Solution
Adjust the label drawing coordinates to use the card's face position.

## References
- [[HOME|Back to Home]]
- [[boards/project-board|Project Board]]
