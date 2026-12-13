# Lua to C Port

## Role: Porting Engineer / C Developer

Port a Lua game module from Balatro to PSP C. The Lua source is in `Balatro V0.11/game_unpacked/`.

## Porting approach

- Read the Lua module first for behavior reference
- Map LÖVE APIs to PSP equivalents:
  - `love.graphics` → `sceGu` (display lists)
  - `love.audio` → `pspaudiolib`
  - `love.filesystem` → `sceIo`
  - `love.timer` → `sceKernelLibcClock`
  - `love.keyboard` → `sceCtrl`
- Performance-critical paths → rewrite in C
- Dynamic Lua features (loadstring, coroutines) → embed Lua runtime
- Use existing C patterns in `src/` as reference

## PSP constraints

- Unity build: add new `.c` files to `main.c` includes
- No dynamic allocation in hot paths — use static pools
- Fixed-point math preferred over float on R4000
- 32MB total RAM budget

## Tasks

- [ ] Read Lua source module for reference
- [ ] Map LÖVE APIs to PSP equivalents
- [ ] Design C data structures matching Lua tables
- [ ] Implement in `src/` following unity build pattern
- [ ] Build: `make clean && make -j$(nproc)`
- [ ] Run tests: `make -C tests/unit run`
- [ ] Verify in PPSSPP
