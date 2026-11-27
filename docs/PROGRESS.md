# TOLOS — Progress

## Phase A0 — Visualizer + local game

Status: in progress (closing). Two commits in place; tree clean.

### Implemented
- [x] Repo layout (`shared/`, `sim/`, `tests/`, `docs/`, `tools/`, `assets/`)
- [x] AGENTS.md, TEAM.md, PROGRESS.md
- [x] SDL2 visualizer (480x320, 2x scale, RGB565 texture, dirty-rect upload)
- [x] 4 rooms (living, bedroom, kitchen, garden) with tiles, walls, doors, rugs, furniture
- [x] Mascot (24x24 cat, 5 frames, A* pathfinding, FSM: idle/wander/walk-to/act/sleep)
- [x] Needs (5) with decay; away-decay (grace 0.25, cap 24h, floor 15)
- [x] Fake local server (idempotent act, monotonic cursor, save/load)
- [x] Touch-equivalent input (mouse), gestures, HUD, toast, debug overlay
- [x] Offline queue (in-memory)
- [x] Asset packer (PNG -> 8-bit indexed .pak) + format docs
- [x] 59 host tests
- [x] Specialized agents configured in `.opencode/agents/`

### Verified
- [x] `make` succeeds (GCC 16.2 + SDL2 2.32)
- [x] `make test` -> 59 checks, 0 failures
- [x] Asset packer smoke test (gen-test -> pack -> check)
- [x] Git: 2 commits, clean tree
- [x] Dirty rect steady state: 27x28 = 1.5 KB (44 KB/s at 30 FPS)

### Pending / not verified
- [ ] ESP32-S3 firmware target (no `firmware/`, no `platformio.ini`, PlatformIO not installed)
- [ ] GitHub Actions execution (workflow defined, never run; no remote)
- [ ] Real FPS/frame-time measurement (no hardcoded values)
- [ ] Interactive visual verification by a human (window opened, input exercised)
- [ ] Tests: pet FSM wandering, autonomous actions, offline queue, lock/wake
- [ ] Audio (synthesizer) — not implemented
- [ ] `.pak` loader in C++ — not implemented
- [ ] Furniture placement mode — not implemented
- [ ] Messages / activity feed / day-night tint — not implemented

### A0 acceptance criteria (original)
| Criterion | Status |
|---|---|
| Visualizer opens | Implemented, not visually verified by human |
| Tile + sprite render at 30 FPS | Compatible with design; FPS not measured |
| Asset packer works | Verified |
| CI builds both targets | Not met (only native target exists) |

## Phase A1 — Local game (planned, not started)
1. `.pak` loader in C++
2. Furniture placement mode
3. Messages between devices (local first)
4. Activity history
5. Day/night tint
6. Persistence of required data

Do not start A1 until A0 is closed and approved.
