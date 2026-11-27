# AGENTS.md

This file is read by AI coding agents working in the **TOLOS** repository. Keep it short
and keep it accurate: update it whenever the build commands, architecture or
hard rules change.

## Project

TOLOS — a shared virtual pet handheld for two people (Tolos Handheld device,
Tolos World shared world, Tolos Pet mascot category). Visualizer-first:
the desktop SDL2 build is the test platform. No hardware prototypes.
Historical name: "Pocket Pal".

## Team (OpenCode subagents)

Specialized agents live in `.opencode/agents/` and are invoked via the `subagent`
tool. Project Lead (this session) coordinates.

| Agent | File | Mode | Scope |
|---|---|---|---|
| firmware-engineer | `.opencode/agents/firmware-engineer.md` | subagent | `firmware/`, `shared/` (portability) |
| game-engineer | `.opencode/agents/game-engineer.md` | subagent | `sim/`, `shared/`, `tests/` |
| backend-engineer | `.opencode/agents/backend-engineer.md` | subagent | `shared/net/`, `docs/` |
| asset-designer | `.opencode/agents/asset-designer.md` | subagent | `assets/`, `tools/`, `docs/` |
| qa-engineer | `.opencode/agents/qa-engineer.md` | subagent | read-only + `tests/` |

Rules:
- Project Lead divides work into small, verifiable units and defines interfaces
  before delegating interdependent tasks.
- Avoid concurrent edits to the same files.
- Each specialist documents changes and tests; Project Lead reviews and integrates.
- QA is independent: verifies, does not rubber-stamp.
- No automatic commits without review.

## Build and test

```sh
make            # builds build/pocket-pal.exe (needs w64devkit + SDL2 MinGW)
make test       # builds and runs build/pocket-pal-tests.exe (no SDL needed)
make clean
```

Run:

```sh
build/pocket-pal.exe --profile a --room 0
build/pocket-pal.exe --profile a --shot shots/a.png --frames 150 --debug
```

Toolchain lives under `.tools/` (gitignored): `w64devkit` (GCC 16.2) and
`SDL2-2.32.10`. Do not commit `.tools/`.

## Architecture

- Shared C++ in `shared/` is compiled both by the visualizer (GCC/SDL2) and,
  later, by the firmware (PlatformIO/Arduino). Keep it free of OS, GUI and
  hardware calls. The only platform coupling is `Framebuffer` (a plain memory
  buffer) and `LocalServer` (file I/O).
- `sim/` is the presenter: SDL2 window, texture upload, input, screenshots.
- `tests/` links the shared code only.
- Renderer: custom tile/sprite renderer on an RGB565 framebuffer, dirty-rect
  partial updates. Never full-frame every frame.
- Backend: Supabase-shaped. `LocalServer` mimics `/rest/v1/rpc/sync` and
  `/rest/v1/rpc/act`. All writes go through it; clients submit intents.
- Offline: LittleFS-shaped save files; action queue is in-memory for now.

## Hard rules

1. No `delay()` in any loop. No network calls on the render task.
2. No full-frame redraws. Use dirty rects and restore from the baked room layer.
3. No per-frame allocation in the render path.
4. Server-authoritative state. Clients never write state directly.
5. The pet never dies and never drops below 15 in any need, even when a device
   is absent for weeks (lazy decay with 0.25 grace multiplier, 24 h cap).
6. Original art only. No copyrighted characters.
7. No soldering, no 3D printer, no self-hosted cloud.
8. Touch-only controls. Only the onboard PWR button is physical.

## Conventions

- Coordinates are logical 480×320. Tiles are 16×16, mascot is 24×24.
- RGB565 everywhere; magenta `0xF81F` is the transparency key.
- Rooms are data: tile layers + furniture instances + collision grid + doors.
- Needs are indexed 0..4: hunger, energy, hygiene, fun, affection.
- Actions: feed, sleep, wash, play, cuddle, eat, inspect.
- Room slugs: living, bedroom, kitchen, garden.

## Definition of done for a change

- `make` and `make test` both pass.
- No new warnings in the changed files.
- The visualizer still opens and renders at 30 FPS.
- If you changed rendering, regenerate a screenshot and check it.
- If you changed sync/server, add or update a test in `tests/test_main.cpp`.
- Update this file and `docs/` when architecture changes.

## Current status

Phase A0 (visualizer + local game) in progress. Working today:

- 480×320 window, 2× scale, SDL2, RGB565 texture, dirty-rect upload.
- 4 rooms (living, bedroom, kitchen, garden) with tile floors, walls, doors,
  windows, rugs, furniture.
- Mascot FSM: idle, wander, walk-to, act, sleep; needs decay; A* pathfinding.
- Touch-equivalent input (mouse), gestures, HUD, toast, debug overlay.
- Fake local server with idempotent actions, monotonic cursor, save/load,
  away-decay.
- Offline queue (in-memory), online toggle.
- 59 host tests.
- Asset packer (PNG → 8-bit indexed .pak) with a self-test; format documented.

Next: .pak loader in C++, furniture placement, messages, activity feed,
day/night tint, then Phase B multiplayer.
