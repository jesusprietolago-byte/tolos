# Export API Summary

This document lists all **public APIs** exported by the TOLOS shared library (`shared/`) 
for potential use by other projects or documentation purposes.

These functions are compiled with both GCC (SDL2) and PlatformIO (ESP32).

---

## Core Types (`core/types.h`)

### `Point`
- Fields: `x`, `y` (int)
- Simple 2D point structure.

### `Rect`
- Fields: `x`, `y`, `w`, `h` (int)
- Methods:
  - `empty()` → bool
  - `right()` → int
  - `bottom()` → int
  - `contains(px, py)` → bool
  - `include(o)` → void
  - `intersect(o)` → Rect

### `rgb565(r, g, b)` 
- Convenience macro for packing 24-bit RGB into 16-bit RGB565.

### `kTransparent`
- Magenta constant `0xF81F` used as transparency key.

---

## Graphics (`gfx/`)

### `Framebuffer` (`gfx/framebuffer.h`)
```cpp
Framebuffer(int width, int height);
~Framebuffer();

// Read-only
int width() const;
int height() const;
uint16_t* pixels();          // mutable pointer
const uint16_t* pixels() const;

// Fill primitives
void clear(uint16_t colour);
void setPixel(int x, int y, uint16_t colour);
void fillRect(const Rect& r, uint16_t colour);
void fillCircle(int cx, int cy, int radius, uint16_t colour);
void fillEllipse(int cx, int cy, int rx, int ry, uint16_t colour);

// Blit
void blit(const uint16_t* src, int sw, int sh, int dx, int dy, uint16_t key);
void blitFlipX(const uint16_t* src, int sw, int sh, int dx, int dy, uint16_t key);
void copyFrom(const Framebuffer& src, const Rect& r);

// Dirty-rect tracking
void markDirty(const Rect& r);
Rect dirty() const;
void clearDirty();
```

### `Font` (`gfx/font.h`)
```cpp
int textWidth(const char* s, int face);     // 1 = mono, 2 = bold
void draw(Framebuffer& fb, int x, int y, const char* s, uint16_t c, int face);
```

### `Tileset` (`gfx/tileset.h`)
```cpp
class Tileset {
public:
    explicit Tileset(uint8_t bitDepth);  // e.g. 4 or 8
    ~Tileset();

    bool addTile(const uint16_t* px, int w, int h);
    void addColorMap(const uint16_t* srcPx, int sw, int sh, const uint16_t* dstColors);

    const uint16_t* tile(uint8_t id) const;
    void reset();

private:
    std::vector<const uint16_t*> pool_;
};
```

---

## Game (`game/`)

### `Needs` (`game/needs.h`)
```cpp
struct Needs {
    // Constructor default-initialises to healthy values.
    
    float& operator[](int i);              // mutable: 0=hunger,4=affection
    float operator[](int i) const;         // read-only
    
    float average() const;                  // mean of all five

    void adjust(int i, float delta);        // set(i, this[i] + delta)
};

// Effect functions (called after actions)
void applyNeedEffect(Needs& n, const std::string& action);

// Decay helpers (shared by client and server simulation)
void decayNeeds(Needs& n, float dt);       // per-second decay
void applyAwayDecay(Needs& n, double seconds);  // catch-up for offline time
```

### `Room` (`game/room.h`)
```cpp
enum class RoomId { Living, Bedroom, Kitchen, Garden };
enum class FurnitureKind { Bed, Table, Sofa, Shelf, Plant, Bowl, Counter, Fridge, Tree, Flowerbed, Toy };

const RoomDef& roomDef(RoomId id);         // returns static config for a room
RoomId nextRoom(RoomId id);                // clockwise rotation
RoomId previousRoom(RoomId id);            // counter-clockwise

class Room {
public:
    explicit Room(RoomId id);

    // Read-only access
    RoomId id() const;                      // current room ID enum
    const RoomDef& def() const;             // full definition struct
    const char* name() const;               // human-readable name

    // Bake the room layer once (for dirty-rect restoration)
    void bake(Framebuffer& fb) const;

    // Navigation and collision
    bool walkable(int px, int py) const;    // true if point is not in furniture/collision
    bool walkableTile(int tx, int ty) const;// alias using 16x16 tile grid
    Point nearestWalkable(int px, int py) const;

    // Furniture queries
    const Furniture* furnitureAt(int px, int py) const;
    const Furniture* findAction(const char* action) const;  // e.g. "eat", "wash"
    Point interactionPoint(const Furniture& f) const;       // spawn point for mascot

    bool inDoor(int px, int py) const;   // check if point is inside door frame
    Rect doorRect() const { return def_.door; }  // door rectangle (empty when none)
};
```

### `Pet` (`game/pet.h`)
```cpp
enum class PetState { Idle, Walking, Acting, Sleeping };

class Pet {
public:
    Pet();                                  // new pet at default location
    ~Pet();

    void placeAt(Point feet);              // teleport mascot to point
    void update(float dt, const Room& room);  // FSM, movement, needs decay

    bool moveTo(const Room& room, Point target);        // start walking
    bool interactWith(const Room& room, const Furniture& f);  // trigger action
    void cancel();                              // abort current movement/action

    // State
    void setNeeds(const Needs& n);             // reconcile server state
    void adjustNeed(int index, float delta);   // debug: change a need
    
    PetState state() const;                    // current FSM state
    bool walking() const;                      // true if state==Walking
    const char* mood() const;                  // e.g. "MOODY", "HAPPY"
    const char* activity() const;              // e.g. "idle wander"
    std::string takeCompletedAction();         // returns action name when done, "" otherwise
    Rect bounds() const;                       // bounding rectangle for hit test

    void draw(Framebuffer& fb) const;          // render mascot sprite

private:  // implementation details only
};
```

### `World` (`game/world.h`)
```cpp
class World {
public:
    World(std::string profile, std::string saveDir);

    // Main loop
    void update(float dt);
    void render(Framebuffer& fb);

    // Input (touch-equivalent)
    void tap(int x, int y);                  // short press
    void longPress(int x, int y);            // gesture use item
    
    // Room navigation
    void changeRoom(RoomId id, bool arriveAtDoor = false);  // teleport or walk through door
    void swipeRoom(int direction);           // left/right to rotate room order

    // Online/offline
    void toggleOnline();                      // switch modes
    bool online() const;                      // true when sync-enabled
    
    // Debug / misc
    void toggleDebug() { debug_ = !debug_; }  // enable debug overlay
    void setLocked(bool locked);              // lock screen (sleep mode)
    bool locked() const;
    void wake();                              // unlock from sleep
    void debugWeakenPet();                    // -30 to all needs for testing
    
    // Accessors
    bool debug() const { return debug_; }
    const Pet& pet() const { return pet_; }
    const Room& room() const { return *room_; }
    const LocalServer& server() const { return server_; }
    size_t queueSize() const;                 // offline action queue length
    
    const std::string& profile() const;
    const std::string& lastMessage() const;   // recent server message or status
    Rect lastDirty() const;                   // region changed this frame

    void setFrameStats(float fps, float frameMs);  // for debug overlay
    void saveNow();                            // force immediate save

private:
};
```

### `LocalServer` (`net/server.h`)
```cpp
struct ActResult {
    bool ok;                      // true if action succeeded
    std::string code;            // error or "OK" text
    int seq;                     // monotonic action counter (idempotency key)
};

class LocalServer {
public:
    void configure(const std::string& path);   // load/save file path
    bool load();                                // restore state from file
    bool save() const;                          // persist to disk
    
    // Action handling
    ActResult act(const std::string& actionId, const std::string& type);  // idempotent

    // Simulation helpers
    void tick(float dt);                        // decay needs, schedule events

    // State access
    const Needs& needs() const;                 // current pet stats
    int seq() const;                            // monotonic cursor
    int eventCount() const;                     // number of acted events
    
    const std::string& room() const;            // "living"|"bedroom"|...
    void setRoom(const std::string& slug);      // change current room
    const std::string& lastAction() const;      // name of last action type
    
    void pushSnapshotTo(Needs& out) const;      // copy needs for client reconcile

private:
};
```

---

## Usage Example

```cpp
#include "gfx/framebuffer.h"
#include "game/room.h"
#include "game/pet.h"
#include "game/world.h"

int main() {
    Framebuffer fb(480, 320);
    
    World world("momo", "./saves");
    world.update(1.0f / 60.0f);
    world.render(fb);
    
    // Copy fb.pixels() to SPI transfer or SDL texture as needed.
}
```

---

## Notes

- All functions are **public** and intended for external use (or future firmware).
- Some members like `tap(longPress)` are touch-equivalent; the visualizer uses mouse events.
- The server is local-only in this phase; `LocalServer` mimics Supabase RPC semantics.
- Framebuffer manages dirty rects and allocation; don't clear it manually.
