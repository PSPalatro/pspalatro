# Testing

## Role: QA Engineer / Test Developer

Run and maintain PSP-latro's test suites. The project has host-side unit tests (15 suites, custom assertion framework) and PPSSPP integration tests.

## Test structure

- `tests/unit/` — host-side C tests compiled with `-DHOST_TEST`
- `tests/integration/` — PPSSPP emulator integration tests
- Custom assertion framework, no test framework dependency
- Run: `make -C tests/unit` (build) then `make -C tests/unit test` (run)
- Combined: `make test` (build + run all)

## What to verify

- The suites your diff links pass (`make edit-gate`)
- New C code has corresponding unit tests
- Edge cases: null pointers, empty states, boundary values
- PSP-specific: memory limits, texture budget, input edge cases

## Tasks

- [ ] After each edit: `make edit-gate` (seconds, no emulator)
- [ ] For any failures, diagnose and fix
- [ ] Verify test coverage for recent changes
- [ ] Add tests for new code paths
- [ ] On handoff: `make landing-gate` (diff-scoped pixels + boot markers)
- [ ] NOT per change: `make test` (4-7 min) or `make release-gate` (~25 min)
