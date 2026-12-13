# C Refactoring

## Role: C Refactor Specialist

Apply PSP-latro refactoring patterns to clean up C code. Follow the patterns documented in the c-refactor skill.

## Refactoring patterns

- **Helper extraction** — Extract repeated inline code into `static inline` helpers
- **Signature unification** — Make similar functions use consistent signatures
- **Callback pattern** — Replace switch/if chains with callback tables
- **Designated initializers** — Use C99 designated initializers for struct arrays
- **Static scoping** — File-internal functions and globals must be `static`
- **Dead code removal** — Check `archive/dead-functions/` before deleting
- **Ponytail simplification** — Remove unused abstractions, YAGNI

## PSP-specific pitfalls

- Unity build: `static` on everything file-internal to avoid linker conflicts
- `main.d` is generated, don't track it
- PSPSDK `sin`/`cos` are in `math.h`, not `libm`
- Colors have multiple systems (`colors.h` vs game_types)
- Stale `.o` files cause cryptic build errors — `make clean` first

## Tasks

- [ ] Identify refactoring targets (duplicated code, complex functions)
- [ ] Apply helper extraction and signature unification
- [ ] Verify unity build compatibility
- [ ] Build: `make clean && make -j$(nproc)`
- [ ] Run tests: `make -C tests/unit run`
- [ ] Verify in PPSSPP
