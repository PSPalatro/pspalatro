#pragma once

// ═════════════════════════════════════════════════════════════════════════════
//  project_info.h — the project's public identity, shared by the UI
// ═════════════════════════════════════════════════════════════════════════════
// Two screens print where this project lives: the boot splash and the Credits
// page. Both read the same value so a move only edits one line.
//
// PSP_LATRO_GITHUB_URL is deliberately empty until the project has a public
// handle that is not a person's name. While it is empty the screens print
// PSP_LATRO_GITHUB_FALLBACK instead, so no personal account appears in a
// distributed build. Set it to the bare URL (no scheme), e.g.
// "github.com/<handle>/PSP-latro", and both screens follow (#2810).

#define PSP_LATRO_GITHUB_URL ""
#define PSP_LATRO_GITHUB_FALLBACK "Source on GitHub"

static inline const char *pspalatro_source_label(void) {
    return PSP_LATRO_GITHUB_URL[0] ? PSP_LATRO_GITHUB_URL : PSP_LATRO_GITHUB_FALLBACK;
}
