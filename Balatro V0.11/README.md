# Balatro V0.11 assets

This directory used to be a git symlink to a developer-machine path
(`/Users/Scott/PSP-latro-1/Balatro V0.11`), which was broken on every other
clone. The Balatro game assets are **not** part of this repository — provide
them locally when you need them:

- `game.love` — the Balatro archive. The Makefile `deploy` target copies it to
  the PPSSPP game folder as `Balatro.exe`; `tests/integration/build_and_run_ppsspp.sh`
  uses it to create the archive the emulator launches. Optional — the build
  succeeds without it.
- `settings.ini` — optional runtime settings override (e.g. `archive_file_name`).
- unpacked Lua sources — run `scripts/unpack_all_love.sh` after placing
  `game.love`, for reference during porting.

If you have a Balatro install, copy or symlink these files in here. Do **not**
commit them (`Balatro V0.11/game.love` and `Balatro V0.11/settings.ini` are
gitignored, see .gitignore).
