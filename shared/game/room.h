#pragma once

#include <string>
#include <vector>

#include "core/types.h"
#include "gfx/framebuffer.h"
#include "gfx/tileset.h"

namespace pp {

enum class RoomId { Living, Bedroom, Kitchen, Garden };

enum class FurnitureKind {
    Bed,
    Table,
    Sofa,
    Shelf,
    Plant,
    Bowl,
    Counter,
    Fridge,
    Tree,
    Flowerbed,
    Toy,
};

struct Furniture {
    Rect bounds;
    FurnitureKind kind;
    const char* name;
    // Server action triggered when the mascot reaches it. nullptr = decoration.
    const char* action;
};

struct RoomDef {
    RoomId id;
    const char* name;
    bool planks;  // floor seam direction: true = vertical planks
    bool grass;
    uint16_t floorA, floorB, seam;
    uint16_t wall, wallTop, wallDark, baseboard;
    uint16_t accent;
    Rect window;   // empty when absent
    Rect door;
    Rect rug;      // empty when absent
    RoomId doorTarget;
    std::vector<Furniture> furniture;
};

const RoomDef& roomDef(RoomId id);
RoomId nextRoom(RoomId id);
RoomId previousRoom(RoomId id);

// Serialised room name used by saves and the server snapshot. Defined next to
// RoomId so there is exactly one mapping between the enum and its slug.
const char* roomSlug(RoomId id);

// Resolves a stored slug back to a room. Unknown, empty or corrupted values
// (older saves, hand-edited files) fall back to `fallback`, Living by default.
RoomId roomIdFromSlug(const std::string& slug,
                      RoomId fallback = RoomId::Living);

// A single-screen room. The static layer is baked once into a framebuffer;
// each frame only the dirty region is restored from it, which is what keeps
// the SPI bandwidth low enough for 30 FPS.
class Room {
public:
    explicit Room(RoomId id);

    RoomId id() const { return def_.id; }
    const RoomDef& def() const { return def_; }
    const char* name() const { return def_.name; }

    void bake(Framebuffer& fb) const;

    bool walkable(int px, int py) const;
    bool walkableTile(int tx, int ty) const;
    Point nearestWalkable(int px, int py) const;

    const Furniture* furnitureAt(int px, int py) const;
    const Furniture* findAction(const char* action) const;
    Point interactionPoint(const Furniture& f) const;

    Rect doorRect() const { return def_.door; }
    bool inDoor(int px, int py) const { return def_.door.contains(px, py); }

private:
    void buildTiles();
    void drawFurniture(Framebuffer& fb, const Furniture& f) const;

    RoomDef def_;
    Tileset tiles_{16};
};

}  // namespace pp
