# TOLOS — Progress

## Current status (D10 documentation sync)

- The local game and SDL2 development simulator are present at 480×320 logical
  resolution. The ESP32-S3 firmware foundation builds the shared game core;
  display and touch drivers remain future work.
- D7 (SPACE feed), D8 (four fixed dirty-rectangle slots with SDL per-region
  uploads), and D9 (strict CLI parser, including `--scale 1..4` and bounded
  `--tap`) are implemented in the repository.
- Latest D8 test result supplied to this task: **3280 checks, 0 failures**.
  It was not independently rerun during D10: existing framebuffer objects
  predate the current `framebuffer.h`, and Make does not track header
  dependencies. Treat the count as the last reported result, not a fresh D10
  verification.
- The D8 change was built and its test result was reported; a clean build/test
  against the current headers remains to be rerun. Human verification of the
  SDL window is distinct from host tests. GitHub Actions execution status was
  not checked during D10.
- D10 updates documentation only; it does not add game functionality.

## Phase A0 — Visualizer + local game

Status: local game and development simulator in progress; the tree at the start
of D10 was clean. Milestone history below records earlier verification results.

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
- [x] Single-decay fix: server-authoritative needs (Pet no longer decays locally; World reconciles pet/server every frame)
- [x] Asset packer (PNG -> 8-bit indexed .pak) + format docs
- [x] 2564 checks
- [x] Specialized agents configured in `.opencode/agents/`

### A0.4 — FPS measurement (done)
- [x] Real per-frame timing in both modes: `std::chrono` (headless) and
      `SDL_GetPerformanceCounter` (windowed). No fixed/estimated values.
- [x] Windowed `frameMs` now includes `world.update()` + render + present,
      matching the headless path.
- [x] `World::fps()` / `World::frameMs()` accessors so the injected stats are
      testable (debug overlay reads real values, not constants).
- [x] Pacing fix: VSync removed, 1 ms timer resolution (`timeBeginPeriod`), and
      a 16 ms spin budget after `SDL_Delay` so the loop hits 30.0 FPS instead of
      drifting to ~27. Measured: mean 30.0 FPS, mean frame ~1.3 ms.
- [x] New tests: `testFrameStats` (stats round-trip) and `testRenderPerformance`
      (real update+render timing, dirty rect < full frame).

### Verified
- [x] `make` succeeds (GCC 16.2 + SDL2 2.32)
- [x] `make test` -> 2564 checks, 0 failures
- [x] Asset packer smoke test (gen-test -> pack -> check)
- [x] Git: 2 commits, clean tree
- [x] Dirty rect steady state: 27x28 = 1.5 KB (44 KB/s at 30 FPS)
- [x] Real FPS/frame-time measurement (headless + windowed, no constants)
- [x] Interactive verification procedure documented (`docs/verification.md`)

### A0.1 — Firmware ESP32-S3 (done)
- [x] Custom board `firmware/boards/tolos_esp32s3.json` (N16R8, 16 MB flash,
      8 MB OPI PSRAM, `-DBOARD_HAS_PSRAM`, `qio_opi`, default_16MB partitions).
- [x] `firmware/extra_script.py` compiles all of `shared/` into the firmware
      (excluding host-only `default.cpp`).
- [x] `shared/platform/platform.h/.cpp` extended with alloc/free function
      pointers so firmware can route large buffers to PSRAM; `default.cpp` is
      now guarded by `#if !defined(ARDUINO)`.
- [x] `firmware/src/platform_esp32.{h,cpp}` installs PSRAM allocation,
      `esp_timer` clock and LittleFS storage.
- [x] `firmware/src/main.cpp` constructs `pp::World` + PSRAM `Framebuffer`,
      runs a 30 FPS loop, logs real FPS + dirty rect, persists to LittleFS.
- [x] `shared/game/world.cpp` `snprintf` format fixed for xtensa (`uint32_t`
      is `long unsigned int`).
- [x] Verified build: 0 warnings, 0 errors, BOARD_HAS_PSRAM in compile flags,
      firmware.bin 579 KB. No hardware available; runtime not tested on device.
- [x] ESP32-S3 firmware target: `firmware/` created, custom board `tolos_esp32s3`
    (N16R8: 16 MB QIO flash + 8 MB OPI PSRAM), `platformio.ini` + `extra_script.py`
    compile the *same* `shared/` code as the visualizer. Firmware now constructs a
    `pp::World` + PSRAM `Framebuffer` in `setup()`, runs `update`/`render` at
    30 FPS in `loop()`, persists to LittleFS through `LocalServer` + the ESP32
    platform hooks, and logs real FPS + dirty-rect size. No display/touch drivers
    wired yet (ST7796 push + touch next). Verified build: 0 warnings, 0 errors,
    579 KB flash, 28 KB RAM, firmware.bin produced.
- [~] GitHub Actions: workflow `.github/workflows/build.yml` improved (host: setup-python,
      tool verification; firmware: platformio cache, upload artifact). Validated
      locally (equivalent steps: host build+test 183/0, asset packer smoke,
      firmware 0 warnings). GitHub execution status is not recorded here; the
      repository now has an `origin` remote, which alone does not verify a run.
- [ ] Interactive visual verification by a human (window opened, input exercised) — procedure in `docs/verification.md`
- [x] Tests: pet FSM wandering, autonomous actions, offline queue, lock/wake, FPS stats + render perf (94 checks)
- [ ] Audio (synthesizer) — not implemented
- [ ] `.pak` loader in C++ — not implemented
- [ ] Furniture placement mode — not implemented
- [ ] Messages / activity feed / day-night tint — not implemented

### A0.2 - Portabilidad del codigo compartido (done)
- [x] Auditoria de dependencias: `shared/` no incluye SDL2, Windows, Arduino ni
      ESP-IDF directamente. La unica dependencia de plataforma esta en
      `shared/platform/default.cpp` (host, guardada con `#if !defined(ARDUINO)`).
- [x] Ambas plataformas compilan las mismas 12 unidades de `shared/`
      (game: needs, path, pet, room, world; gfx: font, framebuffer, sprite,
      tilemap, tileset; net: server; platform: platform). El simulador anade
      `sim/main.cpp`; el firmware anade `platform_esp32.cpp`.
- [x] `allocLarge`/`freeLarge` usan `std::nothrow` en el host, por lo que ambas
      plataformas devuelven `nullptr` en caso de fallo (contrato comun).
- [x] Pruebas nuevas: `testPlatformServices` (contrato de alloc/free, reloj,
      persistencia round-trip) y `testDeterministicBehaviour` (decaimiento del
      Pet identico dadas las mismas entradas).
- [x] Verificado: `make` (0 warnings), `make test` (103 checks, 0 failures),
      firmware PlatformIO (0 warnings, 0 errores, firmware.bin 579 KB).

### A0.5 - Ampliacion de pruebas y cobertura (done)
- [x] `testNeedsAllActions`: cobertura de `applyNeedEffect` para las 8 acciones
      (feed, eat, sleep, wash, play, cuddle, inspect, desconocida) + clamping
      15/100, `decayNeeds` (5 necesidades), `applyAwayDecay` (suelo 15, cap 24h).
- [x] `testPetFSM`: transiciones (Idle->Sleeping por energia baja), `cancel()`,
      `sleepNow`, `setNeeds`, `adjustNeed` en limites, `mood()`/`activity()`,
      `position()`/`bounds()`.
- [x] `testPetAllActions`: las 7 acciones del mascota completan y afectan
      necesidades (hasta 1200 frames por accion).
- [x] `testServerExtended`: `tick()` decae, `setRoom`/`room`, `lastAction`,
      `eventCount`, `pushSnapshotTo`.
- [x] `testWorldInput`: tap puerta (cambio de habitacion), `changeRoom`,
      `swipeRoom`, tap espacio vacio, `debugWeakenPet`, `saveNow`, render en
      bloqueo (full redraw).
- [x] `testRoomExtended`: limites de `walkable`, `doorRect`, `inDoor`,
      `furnitureAt`, `findAction` desconocido.
- [x] Verificado: `make` (0 warnings), `make test` (183 checks, 0 failures),
      firmware PlatformIO (0 warnings, 0 errores).

### A0.8 - Correccion D1/D2 (done)
- [x] D1 (recuperacion mientras duerme): la energia se recupera en
      `LocalServer::tick(dt, asleep)` (`applySleepRecovery`), no en `Pet`. El
      cliente solo refleja el valor autoritativo, asi que `setNeeds()` ya no
      puede descartar la recuperacion. `World::update` reconcilia **antes** de
      la FSM para que dormir/despertar use valores del servidor.
- [x] D2 (suelo 15): limites centralizados en `needs.h` (`kNeedMin = 15`,
      `kNeedMax = 100`) y aplicados por `clampNeeds()` / `clampNeed()` en
      decay normal, decay durmiendo, away-decay, efectos de accion, ajustes de
      debug, `LocalServer::adjustNeed`, `setNeeds` y normalizacion al cargar
      un `.sav`.
- [x] El gato se despierta al interactuar (tap) y sigue despertando solo al
      llegar a 96 de energia o al expirar `sleepTimer_`. *(Corregido en A1.3: en
      A0.8 el temporizador era de 30 s y el umbral de 96 era inalcanzable; el tap
      directo sobre el gato tampoco lo despertaba.)*
- [x] Tests nuevos (`testSleepAndNeedBounds`): 11 regresiones que cubren
      recuperacion progresiva, decay del resto de necesidades durmiendo,
      coherencia server/pet, despertar por interaccion, suelo en decay,
      acciones, techo 100, away-decay, saves antiguos, offline y ausencia de
      doble aplicacion en sync.
- [x] Verificado: `make` (0 warnings), `make test` (263 checks, 0 failures),
      `platformio run -e esp32s3` ([SUCCESS], firmware.bin 610 KB, 0 warnings).
- [x] Revalidado en headless: energia 15 -> duerme -> sube progresivamente;
      guardado a los 10 s con energia ~25.1; sin bajadas por debajo de 15.

### A0.9 - Correccion D3 (done)
- [x] Causa: `wake()` solo hacia `locked_ = false`; no activaba `fullRedraw_`.
      Como la pantalla de bloqueo se pinta directamente en el frame presentado,
      el siguiente render solo restauraba los dirty rects y dejaba zonas negras.
- [x] `wake()` ahora delega en `setLocked(false)` cuando esta bloqueado, que es
      la unica ruta que ya activaba el repintado completo. Sin logica duplicada
      y sin repintados extra si ya estaba despierto.
- [x] Cubre las tres rutas de desbloqueo: tecla P (`setLocked`), toque (`tap`)
      y pulsacion larga (`longPress`).
- [x] Nueva prueba `testUnlockFullRedraw`: bloqueo/desbloqueo con P, bloqueo +
      toque, bloqueo + pulsacion larga, `lastDirty` a pantalla completa y
      comparacion pixel a pixel contra el frame previo al bloqueo; verificacion
      de que el render normal sigue usando dirty rects.
- [x] Verificado: `make` (0 warnings), `make test` (282 checks, 0 failures),
      `platformio run -e esp32s3` ([SUCCESS], 0 warnings). Mutacion de control:
      restaurar el `wake()` antiguo hace fallar 4 comprobaciones.
- [x] Comprobacion visual con capturas `shots/d3_locked.png` y
      `shots/d3_after_tap.png` (diff = 0 pixeles contra el frame previo).

### A1.0 - Correccion D4 (done)
- [x] Causa: el constructor de `World` creaba siempre `Room(Living)` y despues
      llamaba a `server_.setRoom("living")`, sobrescribiendo la habitacion que
      `LocalServer::load()` acababa de leer del `.sav`.
- [x] Mapeo unico `RoomId <-> slug` movido a `shared/game/room.{h,cpp}`:
      `roomSlug()` y `roomIdFromSlug(slug, fallback = Living)`. Se elimino la
      copia local que vivia en `world.cpp`.
- [x] El constructor carga el snapshot, resuelve el slug guardado a una
      habitacion valida, construye `room_` con ella y solo entonces escribe de
      vuelta el slug canonico en el servidor. Partida nueva -> "living";
      desconocida/vacia/ausente -> Living. Necesidades, `seq` y `events` no se
      tocan.
- [x] El spawn usa `nearestWalkable(240, 220)` para no aparecer dentro de muebles
      en habitaciones distintas de Living. `roomLayer_` se hornea en el primer
      render (full redraw) como antes.
- [x] Nueva prueba `testRoomRestore` (42 checks): partida nueva -> Living;
      round-trip real Kitchen/Bedroom/Garden; habitacion invalida, vacia y sin
      clave -> Living con necesidades/`seq` intactos; cambio de habitacion tras
      cargar y guardar de nuevo; comprobacion de que el frame restaurado es el
      de la habitacion correcta y de que el render vuelve a dirty rects.
- [x] Verificado: `make` (0 warnings), `make test` (324 checks, 0 failures),
      `platformio run -e esp32s3` ([SUCCESS], 0 warnings). Mutacion de control:
      forzar Living hace fallar 10 comprobaciones.
- [x] Comprobado con el simulador: save con `room=kitchen` -> arranca en
      `room=KITCHEN`, `seq=9` intacto (`shots/d4_kitchen.png`).

### A1.1 - Correccion D5 (done)
- [x] Causa: `walkable()` valida por pixel (margen 10 px, banda de pared y
      muebles inflados) pero A* navega por centros de tile
      (`walkableTile(tx,ty) = walkable(tx*16+8, ty*16+8)`). `nearestWalkable()`
      solo comprobaba el pixel, asi que podia devolver puntos de la columna 0/29
      o fila 19 (centro bloqueado) y esquinas de muebles cuyo centro de tile esta
      bloqueado. `findPath()` recibia un objetivo inalcanzable y respondia
      `NO PATH`; su reintento volvia a pedir `nearestWalkable` del mismo punto
      invalido.
- [x] `nearestWalkable()` solo acepta candidatos con pixel **y** centro de tile
      transitables; si no encuentra ninguno en espiral, devuelve el centro del
      primer tile transitable. Contrato: nunca devuelve un tile invalido.
- [x] `findPath()` ya no reintenta sobre el mismo destino (garantizado por
      `nearestWalkable`) y `World::tap` normaliza siempre el destino con
      `nearestWalkable` antes de mover.
- [x] Nueva prueba `testPathfindingEdges` (321 checks): bordes izquierdo/derecho,
      cuatro esquinas del suelo, puntos alrededor de todos los muebles de las
      cuatro habitaciones, destino dentro de zona bloqueada, fuera del mapa,
      navegacion normal, mismo tile (unico "sin camino" legitimo) e invariante
      exhaustivo sobre toda la superficie de cada habitacion.
- [x] Verificado: `make` (0 warnings), `make test` (645 checks, 0 failures),
      `platformio run -e esp32s3` ([SUCCESS], 0 warnings). Mutacion de control:
      volver a `nearestWalkable` solo-pixel hace fallar 94 comprobaciones.
- [x] Simulador: `--tap 12,240`, `--tap 468,240` y el antiguo `--tap 3,300`
      terminan en `pet=WALKING` (antes `NO PATH`); a los 240 frames el gato llega
      al borde izquierdo (`shots/d5_left_arrived.png`).

### A1.2 - Correccion D6 (done)
- [x] Causa: `toggleOnline()` llamaba a `syncFromServer()` antes de drenar la
      cola offline, asi que el pet copiaba las necesidades **previas** a las
      acciones pendientes (salto visible) y luego volvia a saltar una vez por
      accion al drenarse de a una cada 0,2 s con el pet espejando al servidor.
      El servidor nunca habia visto las intenciones offline; el pet era el unico
      con sus efectos.
- [x] Nuevo `World::drainQueue()`: aplica toda la cola FIFO al servidor y para
      en el primer fallo sin descartar la accion (los ids `perfil-N` la hacen
      idempotente, `recentIds_` deduplica replays). Se reutiliza en el drenaje
      periodico de `update()`.
- [x] Orden de reconexion: `drainQueue()` **antes** de `syncFromServer()`. El
      servidor absorbe las intenciones offline y solo despues vuelve a ser la
      autoridad: una sola reconciliacion, sin saltos ni duplicados.
- [x] Sin cambios en el sistema de necesidades (rango 15..100, recuperacion de
      energia al dormir, las otras cuatro necesidades siguen decayendo durante
      el sueno).
- [x] Nueva prueba `testReconnectQueue` (106 checks): accion offline conservada
      y aplicada una sola vez, cola vacia, varias acciones, limites 15/100,
      sueno durante el periodo offline, reconexiones repetidas, operacion normal
      tras sincronizar y fallos de sincronizacion remota (`bad_request`, replay
      idempotente por id).
- [x] Verificado: `make` (0 warnings), `make test` (751 checks, 0 failures),
      `platformio run -e esp32s3` ([SUCCESS], 0 warnings). Mutacion de control:
      volver a sincronizar antes de drenar hace fallar 8 comprobaciones.
- [x] Comprobacion independiente (`shots/d6_offline.png`,
      `shots/d6_reconnected.png`): 2 cuddle offline -> `fun +16`,
      `affection 100`; al reconectar `queue=0`, `seq=2`, `events=2` y
      `needs changed on reconnect: 0`.

### A1.3 - Correccion del ciclo sueno/vigilia (done)
Hallazgos de la auditoria Codex, verificados con una sonda desechable fuera del
repo: el desvio offline es exactamente la cola pendiente (se reconcilia al
drenar), la recuperacion **si** llega a la FSM en ambos modos, pero el umbral de
96 era inalcanzable (entrada siempre a 15, temporizador de 30 s) y tocar al gato
dormido no lo despertaba.
- [x] P1 (una sola regla de avance): `advanceNeeds(Needs&, float dt, bool
      asleep)` en `needs.*` es la unica definicion de "decay + recuperacion si
      duerme". La usan `LocalServer::tick` (autoridad online y sombra offline) y
      la rama offline de `World::update`. Sin cambio numerico: mismos ritmos,
      mismo orden (`decayNeeds` y luego `applySleepRecovery`). La sombra offline
      sigue tickeando; eso es lo que hace exacta la replay al reconectar.
- [x] P2 (contrato de sueno real): constantes `kSleepWakeEnergy = 96`,
      `kSleepSafetyCap = 180 s` y `kSleepCooldown = 10 s` en `needs.h`. El
      temporizador de 30 s pasa a ser el tope de seguridad: el despertar normal
      es alcanzar 96 de energia (~76 s desde el suelo a +1,065/s netos). Si el
      tope expira antes (recuperacion bloqueada), el gato despierta igual con la
      energia que tenga y el cooldown impide el ping-pong dormir/despertar.
- [x] P3 (despertar por interaccion directa): `Pet::wake()` sale de `Sleeping`
      sin tocar necesidades; `World::tap` y `World::longPress` lo llaman antes
      de aplicar el cuddle, asi que el efecto se aplica exactamente una vez y el
      cooldown evita que vuelva a dormirse en el acto.
- [x] Invariantes sin cambios: rango 15..100 en todo camino (decay, recuperacion,
      acciones, offline, replay), recuperacion progresiva, las otras cuatro
      necesidades siguen decayendo durante el sueno, autoridad del servidor
      online y orden drenar-antes-de-sincronizar.
- [x] Tests nuevos: `testNeedsAdvanceCentralised`, `testSleepParity`,
      `testOfflineSleepCycle`, `testSleepWakeByEnergy`, `testSleepSafetyFallback`,
      `testTapWakesSleepingPet`, `testReconnectDuringSleep`,
      `testRepeatedReconnectWhileAsleep`, `testOfflineReplayConservation`,
      `testSleepEntryBoundary`.
- [x] Verificado: `make` (0 warnings), `make test` (2564 checks, 0 failures),
      `platformio run -e esp32s3` ([SUCCESS], 0 warnings). Mutaciones de control:
      quitar `applySleepRecovery` de `advanceNeeds`, quitar el despertar por
      energia, volver al temporizador de 30 s, quitar `Pet::wake()` del tap y
      duplicar el cuddle; las cuatro primeras fallan en los tests nuevos y la
      quinta tambien en `testReconnectQueue`.
- [x] La tolerancia de 1e-2 en las pruebas de reconexion esta justificada: la
      accion se aplica sobre magnitudes distintas (mascota antes del decay,
      servidor despues), asi que el residuo es redondeo float32 (~1e-3 medido),
      no una diferencia semantica.

### A0.3 - CI GitHub Actions (preparado, validado localmente)
- [x] Workflow `.github/workflows/build.yml`: triggers push + pull_request.
- [x] Job `host` (windows-latest): setup-python 3.11, descarga w64devkit 2.11.0
      + SDL2 2.32.10 con verificacion de extraccion, `make`, `make test`,
      smoke test del asset packer.
- [x] Job `firmware` (ubuntu-latest): setup-python 3.11, cache PlatformIO,
      `pip install platformio`, `platformio run -e esp32s3`, upload artifact
      `firmware.bin`.
- [x] Validacion local equivalente: host build 0 warnings, 183 checks 0 failures,
      asset packer smoke OK, firmware 0 warnings 0 errores.
- [ ] Ejecucion real en GitHub Actions: pendiente de comprobar en GitHub. El
      repositorio tiene configurado `origin`, pero su existencia no demuestra
      que estos workflows se hayan ejecutado.

### A0 acceptance criteria (original)
| Criterion | Status |
|---|---|
| Visualizer opens | Implemented, not visually verified by human |
| Tile + sprite render at 30 FPS | Measured: 30.0 FPS windowed, mean frame ~1.3 ms; headless uncapped ~58k FPS (0.02 ms/frame) |
| Asset packer works | Verified |
| CI builds both targets | Defined (native `host` + firmware `firmware` jobs); GitHub run status not verified in D10 |

## Phase A1 — Local game extensions (in progress)

The core local game and sleep/wake cycle are implemented. The following
extensions remain planned and are not represented as implemented:

1. `.pak` loader in C++
2. Furniture placement mode
3. Messages between devices (local first)
4. Activity history
5. Day/night tint

Local persistence already exists: `LocalServer::load()` restores the profile
snapshot (`.sav`), and `LocalServer::save()` writes the room, needs, counters and
save timestamp. `World` saves periodically and on normal shutdown; away decay
is applied when loading. The offline action queue remains in memory and is not
persisted across process restarts. No additional persistence requirement is
currently specified for this phase; durable offline-queue recovery would need
to be defined as a separate requirement before being treated as planned work.

## D7 — SPACE feed shortcut (implemented)

- SPACE in the SDL window calls `World::feed()`; feed effects and online/offline
  action handling use the existing world/server paths.
- The `World::feed()` behavior is covered by `testFeedShortcut`. Host test
  totals are recorded at each verified milestone above; this section makes no
  new verification claim.

## D9 — CLI parser (implemented)

- `sim/cli.*` separates argument parsing from SDL event handling. It validates
  integer syntax, duplicates, missing values and ranges; `--offline` and
  `--debug` apply to windowed and headless Worlds.
- Current limits: `--scale 1..4` (default 2), `--tap X,Y` with X `0..479` and
  Y `0..319`. See `docs/verification.md` for the option reference and help
  policy.

## D8 — Multiple dirty rectangles (implemented)

- `Framebuffer` tracks up to four fixed dirty regions and retains `dirty()` as
  their bounding envelope for compatibility. SDL uploads each region
  separately; firmware continues to use the compatibility accessor.
- The suite includes `testDirtyRects` and updates `testRenderPerformance` to
  measure summed slot area. Byte-for-byte visual parity reported outside the
  suite is a manual check, not an automated test.
