# TOLOS visualizer — interactive verification (A0.4)

Manual procedure for a human reviewer to verify the SDL2 visualizer.
Run from the repo root with the w64devkit on PATH.

## Build

```sh
make
make test
```

Both must succeed (0 failures).

## Launch

```sh
build\pocket-pal.exe --profile a --room 0
```

Expected: a 960x640 window (480x320 at 2x) titled "Pocket Pal - a" opens,
showing the living room. The pet (cat) is visible. HUD shows needs bars.
Debug overlay is off by default.

Toggle debug overlay with `F1` to see FPS/frame time and dirty rect.

## Checks

1. **Rooms and tiles** — verify floor tiles, walls, doors, windows, rugs and
   furniture are drawn without magenta bleed or missing tiles.
2. **Pet movement** — wait; the pet should wander between tiles, occasionally
   walk to furniture and perform an action (feed/sleep/etc.), with a completion
   toast.
3. **Furniture interaction** — left-click the pet to cuddle (toast "cuddle");
   right-click furniture to inspect/use. Pet walks to the interaction point.
4. **Room change** — press `1`/`2`/`3`/`4` or swipe with mouse drag; the room
   swaps with a door transition; pet repositions at the arrival door.
5. **Lock / wake** — press `P` to lock; screen dims and input is ignored except
   wake. Press `P` again or tap to wake; full redraw restores.
6. **Offline / online** — `F2` toggles; queued actions drain when back online.
7. **Screenshot** — `F12` writes `shots/a-NNN.png`.
8. **Exit summary** — close the window (ESC or window close); console prints
   `session: N frames, mean FPS X, mean frame Y ms, worst frame Z ms`.

## Headless measurement

```sh
build\pocket-pal.exe --profile a --shot shots/a.png --frames 150 --debug
```

Prints measured FPS/frame-time numbers (not constants). Example observed:
`measured: 150 frames, mean FPS 7996.3, mean frame 0.12 ms, worst frame 0.49 ms`.

Windowed example observed:
`session: 60 frames, mean FPS 29.7, mean frame 3.36 ms, worst frame 58.06 ms`.

## Pass criteria

- Window opens and renders without crash.
- Pet moves and completes at least one autonomous action within ~30 s.
- Room change works for all 4 rooms.
- Lock/wake round-trips.
- `make test` reports 0 failures.
