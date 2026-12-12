---
type: doc
status: done
area: project
tags: [templates, codegen, boilerplate]
priority: p1
---

# Code Generation Templates

**Reference** — the boilerplate a new screen, joker or consumable starts from.

**TL;DR:** Templates for new screens, jokers, consumables, and other game objects.

## Overview

Use templates to ensure consistency and reduce boilerplate when adding new game objects.

## Screen Template

### File: `src/screen/[screen_name].c`

```c
#include "global.h"
#include "screen.h"

// ── State ────────────────────────────────────────────────────────────
static struct {
    int initialized;
    // Screen-specific state
} screen_state;

// ── Lifecycle ────────────────────────────────────────────────────────
void screen_[name]_init(void) {
    memset(&screen_state, 0, sizeof(screen_state));
    screen_state.initialized = 1;
    // Initialize screen
}

void screen_[name]_update(int dt) {
    if (!screen_state.initialized) return;
    // Update screen logic
}

void screen_[name]_draw(void) {
    if (!screen_state.initialized) return;
    // Draw screen
}

void screen_[name]_cleanup(void) {
    // Cleanup resources
    screen_state.initialized = 0;
}

// ── Input ────────────────────────────────────────────────────────────
void screen_[name]_input(SceCtrlData *pad) {
    if (!screen_state.initialized) return;
    // Handle input
}
```

### Header: `src/screen/[screen_name].h`

```c
#ifndef SCREEN_[NAME]_H
#define SCREEN_[NAME]_H

void screen_[name]_init(void);
void screen_[name]_update(int dt);
void screen_[name]_draw(void);
void screen_[name]_cleanup(void);
void screen_[name]_input(SceCtrlData *pad);

#endif
```

## Joker Template

### File: `src/joker/[joker_name].c`

```c
#include "global.h"
#include "joker.h"

// ── Definition ───────────────────────────────────────────────────────
static const JokerDef joker_[name] = {
    .id = JOKER_[NAME],
    .name = "[Display Name]",
    .rarity = JOKER_RARITY_COMMON,
    .cost = 4,
    .description = "+X Mult",
    .effect_type = JOKER_EFFECT_MULT,
    .effect_value = 4,
};

// ── Effect ───────────────────────────────────────────────────────────
int joker_[name]_effect(Joker *joker, HandResult *hand) {
    // Apply effect
    return joker_[name].effect_value;
}

// ── Registration ─────────────────────────────────────────────────────
void joker_[name]_register(void) {
    joker_register(&joker_[name], joker_[name]_effect);
}
```

## Consumable Template

### File: `src/consumable/[consumable_name].c`

```c
#include "global.h"
#include "consumable.h"

// ── Definition ───────────────────────────────────────────────────────
static const ConsumableDef consumable_[name] = {
    .id = CONSUMABLE_[NAME],
    .name = "[Display Name]",
    .type = CONSUMABLE_TYPE_TAROT,
    .description = "[Effect description]",
    .effect_target = CONSUMABLE_TARGET_CARD,
};

// ── Effect ───────────────────────────────────────────────────────────
void consumable_[name]_effect(Card *card) {
    // Apply effect to card
}

// ── Registration ─────────────────────────────────────────────────────
void consumable_[name]_register(void) {
    consumable_register(&consumable_[name], consumable_[name]_effect);
}
```

## Screen Spec Template

### File: `docs/design/specs/[screen_name].md`

```markdown
---
type: spec
status: draft
area: gameplay
tags: [screen, [screen_name]]
priority: p1
---

# Screen: [Screen Name]

**TL;DR:** One-line summary.

## Overview

What this screen does.

## Layout

ASCII art or description of layout.

## Components

| Component | Position | Behavior |
|-----------|----------|----------|
| Button A | x, y | Action |
| Button B | x, y | Action |

## Input

| Button | Action |
|--------|--------|
| Cross | Confirm |
| Circle | Cancel |
| Up/Down | Navigate |

## State Machine

```
IDLE → SELECTING → CONFIRMED → TRANSITION
```

## Implementation Notes

- Use component library
- Follow visual style guide
- Reference game mechanics spec

## See Also

- [[docs/design/component-library|Component Library]]
- [[docs/design/visual-style-guide|Visual Style Guide]]
- [[HOME|Back to Home]]
```

## Usage

There is no generator to run and no file to copy: `templates/` in this repository holds Obsidian
note templates (a doc, an issue, an ADR), not C skeletons. The blocks above are the shape a screen
or a joker takes, to be typed into the file that owns it:

- A new screen is a `src/screen/` `.c` + `.h` pair built into the node tree, added to the include
  set in `src/main.c`, and spec'd under `docs/design/specs/`.
- A new joker is a row in the effect table in `src/joker_effect_table.c`, with any new trigger wired
  into the dispatch in `src/events_joker_table.c` — not a new file.

`docs/project/guide.md` walks both through step by step.

## See Also

- [[docs/design/component-library|Component Library]]
- [[docs/design/specs/_template|Spec Template]]
- [[HOME|Back to Home]]
