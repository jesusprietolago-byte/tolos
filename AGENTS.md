# AGENTS.md

Instructions for coding agents working in the TOLOS repository. Keep this file
operational and update it when commands, architecture, controls, or hard rules
change.

## Project

TOLOS is a shared virtual pet game for two people, designed first for the
ESP32-S3 handheld. The SDL2 desktop simulator is a development and verification
tool, not the final product. The game core is shared C++ so future platforms,
including a standalone mobile app, can reuse it; mobile implementation is not
part of the current work. Historical name: Pocket Pal.

## Team and collaboration

Specialist definitions are in `.opencode/agents/`; team responsibilities and
the collaboration protocol are in [`docs/TEAM.md`](docs/TEAM.md). Avoid
concurrent edits to the same files. Review and integrate specialist changes;
do not make automatic commits.

## Build and verification

Run from the repository root with the bundled w64devkit tools available:

```sh
make
make test
build/pocket-pal.exe --profile a --room 0
build/pocket-pal.exe --profile a --shot shots/a.png --frames 150 --debug
```

`make test` runs the host suite and does not need an SDL window. CLI options,
controls, firmware checks, and manual verification steps are documented in
[`docs/verification.md`](docs/verification.md).

The Makefile does not track header dependencies. After changing a header, do a
clean rebuild so stale objects are not reused. **`make clean` removes both
`build/` and `shots/`; preserve any screenshots before running it.** The
toolchain is under `.tools/` (gitignored): w64devkit and SDL2 MinGW. Do not
commit `.tools/`.

## Architecture

- `shared/` contains portable game, graphics, networking-model and platform
  interfaces. Keep SDL, OS and hardware calls out of shared game logic.
- `sim/` provides the SDL2 window, input, texture uploads and screenshots.
- `firmware/` targets ESP32-S3 / PlatformIO and supplies platform services.
- `tests/` exercises shared logic and the CLI startup adapter without opening
  the SDL window.
- The framebuffer uses RGB565 and four fixed dirty-rectangle slots. `dirty()`
  remains the bounding-box compatibility view; SDL uploads individual regions.
- The local server models the sync/action contract. Writes go through it;
  clients submit intents. Offline actions queue in memory and drain before
  server reconciliation.

## Simulator controls and CLI

Mouse click on release taps; holding left for over 450 ms or right click
long-presses. `1`–`4` select rooms, `[` / `]` cycle rooms, SPACE feeds, P locks,
F1 toggles debug, F2 toggles online/offline, F5 weakens needs for debugging,
F12 saves a screenshot, and ESC exits. These are development controls, not
physical device controls.

Supported flags: `--help`/`-h`, `--profile`, `--save`, `--shots`, `--shot`,
`--headless`, `--frames`, `--room` (0..3), `--scale` (1..4, default 2),
`--tap` (X 0..479, Y 0..319), `--debug`, and `--offline`. Exact defaults,
validation, combinations and exit codes are in `docs/verification.md`.

## Hard rules

1. No `delay()` in a loop and no network calls on the render task.
2. Do not redraw the full frame every frame. Restore damaged areas from the
   baked room layer. A full paint is appropriate on the initial render, room
   change, or unlock; unlocking must repaint because the lock screen replaced
   the presented image.
3. No per-frame allocations in rendering or dirty-region tracking.
4. Server-authoritative needs; clients submit actions, not direct state writes.
5. Needs stay in `[15, 100]` through `kNeedMin`/`clampNeeds()` and the shared
   needs functions. Away decay uses the 0.25 grace multiplier and 24-hour cap.
6. Original art only. Do not copy copyrighted characters, code, art or game
   mechanics. CatWalk egg is a technical learning reference only; TOLOS does
   not use step counting, accelerometers or activity-linked rewards.
7. No soldering, 3D printer or self-hosted cloud.
8. Device controls are touch-only apart from the onboard PWR button. Simulator
   keyboard shortcuts are development conveniences.

## Game contracts

- Logical screen: 480×320; tiles: 16×16; mascot: 24×24; RGB565; transparency
  key `0xF81F`.
- Needs indices: hunger, energy, hygiene, fun, affection.
- `advanceNeeds(n, dt, asleep)` is the single live decay/recovery rule.
- Sleep starts at `kNeedMin`, normally wakes at energy 96, has a 180-second
  safety cap and a 10-second re-entry cooldown. Direct interaction wakes before
  applying its effect.
- A* walks on tile centres. Pet destinations must come from
  `nearestWalkable()`.
- Reconnect order is load-bearing: drain offline actions before syncing. Action
  IDs make replay retries idempotent.
- Room slugs are `living`, `bedroom`, `kitchen`, `garden`; use
  `roomSlug()`/`roomIdFromSlug()` as the sole mapping.

## Current project status

The local game, ESP32-S3 firmware foundation, SPACE feed shortcut (D7), strict
CLI parser (D9), and multi-region dirty rendering (D8) are present. D8/D9 test
and build verification should be checked against the current sources before
relying on a cached binary; header dependencies are not tracked by Make.

Current local-game work remains: a functional C++ `.pak` loader, furniture
placement, messages/activity history, and day/night tint. Phase B multiplayer
is later. Firmware has no display/touch drivers yet, and a mobile app is a
future platform effort, not current implementation scope.
