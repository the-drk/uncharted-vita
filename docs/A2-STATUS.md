# A2 status: PS4 CMake target

Draft written in `CMakeLists.txt`. Not yet verified.

Verified so far (on the development host, without OpenOrbis):
- `scripts/import-abyssport.sh` runs twice to the same tree hash.
- The patch step applies a test patch and reverts cleanly.

Still to do on a host with the PS4 toolchain (`/opt/pacbrew/ps4/openorbis`):
1. Configure with `cmake -S . -B build -G Ninja`. Expect failures from abyssport files that use SDL, pthreads
   names or Windows-only APIs. Record each in the table below with the fix.
2. Build without the game (no `game/` folder): the runtime should compile, or each failure is listed.
3. Build with the generated game once C1 has run.

| File | Failure | Fix (task) |
|---|---|---|
| (to fill) | | |
