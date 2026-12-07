#include "game/room.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace pp {
namespace {

constexpr int kTile = 16;
constexpr int kCols = 30;
constexpr int kRows = 20;
constexpr int kWallH = 64;

constexpr uint16_t kWood = rgb565(138, 94, 61);
constexpr uint16_t kWoodLight = rgb565(170, 122, 82);
constexpr uint16_t kWoodDark = rgb565(94, 62, 40);
constexpr uint16_t kCream = rgb565(246, 235, 216);
constexpr uint16_t kShadow = rgb565(74, 56, 44);
constexpr uint16_t kGlass = rgb565(168, 208, 226);
constexpr uint16_t kBrass = rgb565(220, 186, 110);
constexpr uint16_t kWhite = rgb565(252, 250, 244);
constexpr uint16_t kPot = rgb565(184, 104, 76);
constexpr uint16_t kLeaf = rgb565(84, 128, 78);
constexpr uint16_t kLeafLight = rgb565(112, 158, 100);

constexpr uint16_t kFloorWoodA = rgb565(203, 160, 112);
constexpr uint16_t kFloorWoodB = rgb565(190, 146, 99);
constexpr uint16_t kSeamWood = rgb565(166, 124, 82);
constexpr uint16_t kWallCream = rgb565(214, 194, 168);
constexpr uint16_t kWallCreamTop = rgb565(230, 213, 190);
constexpr uint16_t kWallCreamDark = rgb565(196, 174, 148);
constexpr uint16_t kBaseWood = rgb565(120, 88, 62);

void drawBed(Framebuffer& fb, const Rect& b, uint16_t accent) {
    fb.fillRect({b.x + 3, b.y + b.h - 4, b.w - 3, 4}, kShadow);
    fb.fillRect({b.x, b.y, b.w, b.h - 2}, kWood);
    fb.fillRect({b.x, b.y, b.w, 10}, kWoodDark);
    fb.fillRect({b.x + 4, b.y + 10, b.w - 8, b.h - 16}, kCream);
    fb.fillRect({b.x + 4, b.y + b.h / 2, b.w - 8, b.h / 2 - 8}, accent);
    fb.fillRect({b.x + 4, b.y + b.h / 2, b.w - 8, 2}, rgb565(96, 130, 148));
    fb.fillRect({b.x + 8, b.y + 14, 22, 9}, kWhite);
}

void drawTable(Framebuffer& fb, const Rect& b) {
    fb.fillRect({b.x + 3, b.y + b.h - 4, b.w - 3, 4}, kShadow);
    fb.fillRect({b.x + 3, b.y + 18, 4, b.h - 18}, kWoodDark);
    fb.fillRect({b.x + b.w - 7, b.y + 18, 4, b.h - 18}, kWoodDark);
    fb.fillRect({b.x, b.y + 4, b.w, 16}, kWood);
    fb.fillRect({b.x, b.y + 4, b.w, 3}, kWoodLight);
    fb.fillCircle(b.x + b.w - 11, b.y + 12, 4, rgb565(214, 214, 206));
    fb.fillCircle(b.x + b.w - 11, b.y + 12, 2, rgb565(120, 84, 58));
}

void drawSofa(Framebuffer& fb, const Rect& b, uint16_t accent) {
    const uint16_t dark = rgb565(static_cast<uint8_t>(((accent >> 11) & 0x1F) * 255 / 31 * 0.72),
                                 static_cast<uint8_t>(((accent >> 5) & 0x3F) * 255 / 63 * 0.72),
                                 static_cast<uint8_t>((accent & 0x1F) * 255 / 31 * 0.72));
    fb.fillRect({b.x + 3, b.y + b.h - 4, b.w - 3, 4}, kShadow);
    fb.fillRect({b.x, b.y + 6, b.w, b.h - 6}, accent);
    fb.fillRect({b.x, b.y, b.w, 14}, dark);
    fb.fillRect({b.x + 4, b.y + 14, b.w / 2 - 6, 12}, rgb565(255, 255, 255));
    fb.fillRect({b.x + b.w / 2 + 2, b.y + 14, b.w / 2 - 6, 12}, rgb565(255, 255, 255));
    fb.fillRect({b.x, b.y + 6, 5, b.h - 10}, dark);
    fb.fillRect({b.x + b.w - 5, b.y + 6, 5, b.h - 10}, dark);
}

void drawShelf(Framebuffer& fb, const Rect& b) {
    fb.fillRect({b.x + 3, b.y + b.h - 4, b.w - 3, 4}, kShadow);
    fb.fillRect(b, kWood);
    fb.fillRect({b.x + 3, b.y + 3, b.w - 6, b.h - 6}, kWoodDark);
    const uint16_t books[] = {rgb565(196, 100, 100), rgb565(122, 158, 177),
                              rgb565(214, 178, 96), rgb565(136, 164, 128)};
    for (int shelf = 0; shelf < 3; ++shelf) {
        int y = b.y + 5 + shelf * 9;
        fb.fillRect({b.x + 4, y + 7, b.w - 8, 2}, kWood);
        for (int i = 0; i < 4; ++i) {
            fb.fillRect({b.x + 7 + i * 8, y, 5, 7}, books[(shelf + i) % 4]);
        }
    }
}

void drawPlant(Framebuffer& fb, const Rect& b) {
    fb.fillRect({b.x + 2, b.y + b.h - 4, b.w - 2, 4}, kShadow);
    fb.fillRect({b.x + 3, b.y + 20, 10, b.h - 22}, kPot);
    fb.fillRect({b.x + 2, b.y + 20, 12, 3}, rgb565(206, 126, 96));
    fb.fillCircle(b.x + 8, b.y + 14, 6, kLeaf);
    fb.fillCircle(b.x + 4, b.y + 10, 4, kLeafLight);
    fb.fillCircle(b.x + 12, b.y + 10, 4, kLeaf);
    fb.fillCircle(b.x + 8, b.y + 7, 4, kLeafLight);
}

void drawBowl(Framebuffer& fb, const Rect& b) {
    fb.fillRect({b.x + 2, b.y + b.h - 3, b.w - 2, 3}, kShadow);
    fb.fillCircle(b.x + b.w / 2, b.y + b.h / 2, b.h / 2, rgb565(226, 218, 200));
    fb.fillCircle(b.x + b.w / 2, b.y + b.h / 2 - 1, b.h / 2 - 3, rgb565(150, 92, 62));
    fb.fillCircle(b.x + b.w / 2 - 2, b.y + b.h / 2 - 2, 1, rgb565(190, 130, 88));
    fb.fillCircle(b.x + b.w / 2 + 2, b.y + b.h / 2 - 2, 1, rgb565(190, 130, 88));
}

void drawCounter(Framebuffer& fb, const Rect& b) {
    fb.fillRect({b.x + 3, b.y + b.h - 4, b.w - 3, 4}, kShadow);
    fb.fillRect(b, kWoodDark);
    fb.fillRect({b.x, b.y, b.w, 8}, rgb565(198, 198, 190));
    fb.fillRect({b.x + 4, b.y + 12, b.w / 2 - 6, b.h - 18}, kWood);
    fb.fillRect({b.x + b.w / 2 + 2, b.y + 12, b.w / 2 - 6, b.h - 18}, kWood);
    fb.fillRect({b.x + b.w / 2 - 6, b.y + 14, 10, 8}, rgb565(168, 176, 180));
    fb.fillRect({b.x + b.w / 2 - 4, b.y + 15, 6, 5}, rgb565(120, 132, 138));
    fb.fillRect({b.x + b.w / 2, b.y + 6, 3, 7}, rgb565(150, 158, 162));
}

void drawFridge(Framebuffer& fb, const Rect& b) {
    fb.fillRect({b.x + 3, b.y + b.h - 4, b.w - 3, 4}, kShadow);
    fb.fillRect(b, rgb565(226, 230, 228));
    fb.fillRect({b.x + 2, b.y + 2, b.w - 4, b.h - 4}, rgb565(240, 243, 241));
    fb.fillRect({b.x + 2, b.y + b.h / 2 - 1, b.w - 4, 2}, rgb565(190, 196, 194));
    fb.fillRect({b.x + b.w - 7, b.y + 8, 3, 10}, rgb565(150, 158, 158));
    fb.fillRect({b.x + b.w - 7, b.y + b.h / 2 + 5, 3, 10}, rgb565(150, 158, 158));
}

void drawTree(Framebuffer& fb, const Rect& b) {
    fb.fillRect({b.x + 4, b.y + b.h - 6, b.w - 8, 6}, kShadow);
    fb.fillRect({b.x + b.w / 2 - 5, b.y + b.h - 26, 10, 24}, rgb565(112, 80, 54));
    fb.fillCircle(b.x + b.w / 2, b.y + 18, 18, kLeaf);
    fb.fillCircle(b.x + b.w / 2 - 12, b.y + 26, 12, kLeafLight);
    fb.fillCircle(b.x + b.w / 2 + 12, b.y + 24, 12, rgb565(72, 112, 68));
    fb.fillCircle(b.x + b.w / 2, b.y + 8, 12, kLeafLight);
}

void drawFlowerbed(Framebuffer& fb, const Rect& b) {
    fb.fillRect({b.x + 2, b.y + b.h - 3, b.w - 2, 3}, kShadow);
    fb.fillRect(b, rgb565(110, 78, 52));
    fb.fillRect({b.x + 2, b.y + 2, b.w - 4, b.h - 6}, rgb565(134, 98, 66));
    const uint16_t petals[] = {rgb565(232, 130, 150), rgb565(244, 206, 120),
                               rgb565(228, 148, 196), rgb565(248, 248, 240)};
    for (int i = 0; i < 6; ++i) {
        int x = b.x + 8 + (i * 13) % (b.w - 16);
        int y = b.y + 8 + (i * 7) % (b.h - 16);
        fb.fillRect({x, y + 2, 2, 4}, rgb565(88, 128, 72));
        fb.fillCircle(x + 1, y, 2, petals[i % 4]);
    }
}

void drawToy(Framebuffer& fb, const Rect& b) {
    fb.fillRect({b.x + 1, b.y + b.h - 2, b.w - 2, 2}, kShadow);
    fb.fillCircle(b.x + b.w / 2, b.y + b.h / 2, b.w / 2, rgb565(214, 96, 96));
    fb.fillRect({b.x + 2, b.y + b.h / 2 - 1, b.w - 4, 2}, kCream);
    fb.fillCircle(b.x + b.w / 2 - 3, b.y + b.h / 2 - 3, 2, rgb565(240, 170, 170));
}

void drawWindow(Framebuffer& fb, const Rect& w) {
    fb.fillRect(w, kCream);
    Rect g{w.x + 4, w.y + 4, w.w - 8, w.h - 8};
    fb.fillRect(g, kGlass);
    fb.fillRect({g.x, g.y + g.h / 2 - 1, g.w, 2}, kCream);
    fb.fillRect({g.x + g.w / 2 - 1, g.y, 2, g.h}, kCream);
    fb.fillRect({w.x - 2, w.y + w.h, w.w + 4, 3}, kWoodLight);
}

void drawDoor(Framebuffer& fb, const Rect& d) {
    fb.fillRect({d.x - 3, d.y, d.w + 6, d.h}, kWoodDark);
    Rect o{d.x + 3, d.y + 4, d.w - 6, d.h - 4};
    fb.fillRect(o, rgb565(58, 42, 32));
    fb.fillRect({o.x, o.y, o.w, 3}, rgb565(78, 58, 44));
    fb.fillCircle(o.right() - 6, o.y + o.h / 2, 2, kBrass);
}

void drawRug(Framebuffer& fb, const Rect& r, uint16_t accent) {
    fb.fillRect(r, rgb565(232, 206, 178));
    Rect inner{r.x + 5, r.y + 5, r.w - 10, r.h - 10};
    fb.fillRect(inner, accent);
    for (int y = inner.y + 8; y < inner.bottom() - 4; y += 16)
        for (int x = inner.x + 8; x < inner.right() - 4; x += 16)
            fb.fillRect({x, y, 4, 4}, rgb565(240, 224, 200));
}

void drawWall(Framebuffer& fb, const RoomDef& def) {
    fb.fillRect({0, 0, 480, 13}, def.wallTop);
    fb.fillRect({0, 13, 480, kWallH - 13 - 12}, def.wall);
    for (int x = 0; x < 480; x += 40) {
        fb.fillRect({x, 13, 1, kWallH - 25}, def.wallDark);
    }
    fb.fillRect({0, kWallH - 12, 480, 12}, def.baseboard);
    fb.fillRect({0, kWallH - 1, 480, 1}, rgb565(58, 42, 32));
}

}  // namespace

const RoomDef& roomDef(RoomId id) {
    static const RoomDef kLiving{
        RoomId::Living,
        "LIVING ROOM",
        true,
        false,
        kFloorWoodA,
        kFloorWoodB,
        kSeamWood,
        kWallCream,
        kWallCreamTop,
        kWallCreamDark,
        kBaseWood,
        rgb565(188, 108, 108),
        {208, 16, 48, 28},
        {424, 12, 32, 52},
        {176, 152, 144, 96},
        RoomId::Bedroom,
        {
            {{120, 72, 56, 32}, FurnitureKind::Shelf, "SHELF", "inspect"},
            {{32, 88, 72, 40}, FurnitureKind::Bed, "BED", "sleep"},
            {{408, 88, 24, 36}, FurnitureKind::Plant, "PLANT", nullptr},
            {{256, 160, 56, 36}, FurnitureKind::Table, "TABLE", "eat"},
            {{72, 232, 80, 40}, FurnitureKind::Sofa, "SOFA", "cuddle"},
            {{196, 240, 14, 14}, FurnitureKind::Toy, "BALL", "play"},
        }};

    static const RoomDef kBedroom{
        RoomId::Bedroom,
        "BEDROOM",
        false,
        false,
        rgb565(198, 160, 126),
        rgb565(186, 148, 114),
        rgb565(162, 126, 96),
        rgb565(198, 178, 182),
        rgb565(216, 198, 202),
        rgb565(178, 158, 164),
        rgb565(110, 86, 84),
        rgb565(160, 116, 128),
        {216, 16, 48, 28},
        {424, 12, 32, 52},
        {168, 208, 144, 88},
        RoomId::Kitchen,
        {
            {{32, 80, 88, 60}, FurnitureKind::Bed, "BED", "sleep"},
            {{160, 72, 56, 32}, FurnitureKind::Shelf, "SHELF", "inspect"},
            {{408, 88, 24, 36}, FurnitureKind::Plant, "PLANT", nullptr},
            {{336, 216, 48, 32}, FurnitureKind::Table, "NIGHTSTAND", "inspect"},
            {{240, 216, 14, 14}, FurnitureKind::Toy, "BALL", "play"},
        }};

    static const RoomDef kKitchen{
        RoomId::Kitchen,
        "KITCHEN",
        false,
        false,
        rgb565(206, 200, 186),
        rgb565(194, 188, 174),
        rgb565(170, 164, 150),
        rgb565(178, 200, 186),
        rgb565(198, 218, 204),
        rgb565(156, 178, 166),
        rgb565(96, 116, 106),
        rgb565(196, 156, 96),
        {216, 16, 48, 28},
        {424, 12, 32, 52},
        {},
        RoomId::Garden,
        {
            {{32, 80, 112, 34}, FurnitureKind::Counter, "SINK", "wash"},
            {{396, 72, 44, 60}, FurnitureKind::Fridge, "FRIDGE", nullptr},
            {{176, 176, 72, 40}, FurnitureKind::Table, "TABLE", "eat"},
            {{304, 232, 20, 15}, FurnitureKind::Bowl, "BOWL", "feed"},
            {{432, 224, 24, 36}, FurnitureKind::Plant, "PLANT", nullptr},
        }};

    static const RoomDef kGarden{
        RoomId::Garden,
        "GARDEN",
        false,
        true,
        rgb565(116, 158, 96),
        rgb565(106, 148, 88),
        rgb565(92, 132, 78),
        rgb565(74, 106, 72),
        rgb565(96, 130, 88),
        rgb565(58, 88, 58),
        rgb565(48, 74, 50),
        rgb565(196, 120, 108),
        {},
        {424, 12, 32, 52},
        {},
        RoomId::Living,
        {
            {{56, 80, 56, 72}, FurnitureKind::Tree, "TREE", nullptr},
            {{168, 88, 88, 32}, FurnitureKind::Flowerbed, "FLOWERS", nullptr},
            {{296, 168, 64, 30}, FurnitureKind::Table, "BENCH", "inspect"},
            {{400, 232, 20, 15}, FurnitureKind::Bowl, "BOWL", "feed"},
            {{440, 88, 24, 36}, FurnitureKind::Plant, "BUSH", nullptr},
            {{208, 248, 14, 14}, FurnitureKind::Toy, "BALL", "play"},
        }};

    switch (id) {
        case RoomId::Living: return kLiving;
        case RoomId::Bedroom: return kBedroom;
        case RoomId::Kitchen: return kKitchen;
        case RoomId::Garden: return kGarden;
    }
    return kLiving;
}

RoomId nextRoom(RoomId id) {
    switch (id) {
        case RoomId::Living: return RoomId::Bedroom;
        case RoomId::Bedroom: return RoomId::Kitchen;
        case RoomId::Kitchen: return RoomId::Garden;
        case RoomId::Garden: return RoomId::Living;
    }
    return RoomId::Living;
}

RoomId previousRoom(RoomId id) {
    switch (id) {
        case RoomId::Living: return RoomId::Garden;
        case RoomId::Bedroom: return RoomId::Living;
        case RoomId::Kitchen: return RoomId::Bedroom;
        case RoomId::Garden: return RoomId::Kitchen;
    }
    return RoomId::Living;
}

const char* roomSlug(RoomId id) {
    switch (id) {
        case RoomId::Living: return "living";
        case RoomId::Bedroom: return "bedroom";
        case RoomId::Kitchen: return "kitchen";
        case RoomId::Garden: return "garden";
    }
    return "living";
}

RoomId roomIdFromSlug(const std::string& slug, RoomId fallback) {
    static constexpr RoomId kRooms[] = {RoomId::Living, RoomId::Bedroom,
                                        RoomId::Kitchen, RoomId::Garden};
    for (RoomId id : kRooms) {
        if (slug == roomSlug(id)) return id;
    }
    return fallback;
}

Room::Room(RoomId id) : def_(roomDef(id)) { buildTiles(); }

void Room::buildTiles() {
    std::array<uint16_t, kTile * kTile> t{};

    auto add = [&](auto fill) {
        fill();
        tiles_.addTile(t.data());
    };

    // 0: base floor A
    add([&] {
        for (auto& p : t) p = def_.floorA;
        if (def_.grass) {
            for (int i = 0; i < 18; ++i) {
                int x = (i * 7 + 3) % 16;
                int y = (i * 11 + 5) % 16;
                t[y * 16 + x] = def_.seam;
                if (i % 3 == 0) t[y * 16 + (x + 1) % 16] = def_.floorB;
            }
        } else {
            for (int i = 0; i < 16; ++i) t[i * 16] = def_.seam;
        }
    });

    // 1: base floor B, offset seams
    add([&] {
        for (auto& p : t) p = def_.floorB;
        if (def_.grass) {
            for (int i = 0; i < 14; ++i) {
                int x = (i * 5 + 9) % 16;
                int y = (i * 13 + 2) % 16;
                t[y * 16 + x] = def_.seam;
            }
        } else if (def_.planks) {
            for (int i = 0; i < 16; ++i) t[i * 16 + 8] = def_.seam;
        } else {
            for (int i = 0; i < 16; ++i) t[8 * 16 + i] = def_.seam;
        }
    });

    // 2: accent tile (rug border, decorative)
    add([&] {
        for (auto& p : t) p = def_.accent;
        for (int i = 0; i < 16; ++i) {
            t[i] = def_.wallDark;
            t[15 * 16 + i] = def_.wallDark;
        }
    });

    // 3: floor shadow strip used under walls
    add([&] {
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x)
                t[y * 16 + x] = y < 3 ? rgb565(92, 72, 58) : def_.floorA;
    });
}

void Room::drawFurniture(Framebuffer& fb, const Furniture& f) const {
    switch (f.kind) {
        case FurnitureKind::Bed: drawBed(fb, f.bounds, def_.accent); break;
        case FurnitureKind::Table: drawTable(fb, f.bounds); break;
        case FurnitureKind::Sofa: drawSofa(fb, f.bounds, def_.accent); break;
        case FurnitureKind::Shelf: drawShelf(fb, f.bounds); break;
        case FurnitureKind::Plant: drawPlant(fb, f.bounds); break;
        case FurnitureKind::Bowl: drawBowl(fb, f.bounds); break;
        case FurnitureKind::Counter: drawCounter(fb, f.bounds); break;
        case FurnitureKind::Fridge: drawFridge(fb, f.bounds); break;
        case FurnitureKind::Tree: drawTree(fb, f.bounds); break;
        case FurnitureKind::Flowerbed: drawFlowerbed(fb, f.bounds); break;
        case FurnitureKind::Toy: drawToy(fb, f.bounds); break;
    }
}

void Room::bake(Framebuffer& fb) const {
    fb.clear(def_.floorA);

    // Floor rows (the wall band is painted over them).
    for (int y = 0; y < kRows; ++y) {
        for (int x = 0; x < kCols; ++x) {
            int id;
            if (def_.grass) {
                id = ((x * 7 + y * 13) % 5 == 0) ? 1 : 0;
            } else {
                id = ((x / 2 + y / 2) % 2) ? 0 : 1;
            }
            const uint16_t* px = tiles_.tile(id);
            if (px) fb.blit(px, kTile, kTile, x * kTile, y * kTile, kTransparent);
        }
    }

    fb.fillRect({0, kWallH, 480, 8}, rgb565(72, 54, 42));

    drawWall(fb, def_);

    if (!def_.window.empty()) drawWindow(fb, def_.window);
    if (!def_.door.empty()) drawDoor(fb, def_.door);
    if (!def_.rug.empty()) drawRug(fb, def_.rug, def_.accent);

    std::vector<const Furniture*> sorted;
    sorted.reserve(def_.furniture.size());
    for (const auto& f : def_.furniture) sorted.push_back(&f);
    std::sort(sorted.begin(), sorted.end(), [](const Furniture* a, const Furniture* b) {
        return a->bounds.bottom() < b->bounds.bottom();
    });
    for (const Furniture* f : sorted) drawFurniture(fb, *f);
}

bool Room::walkable(int px, int py) const {
    if (px < 10 || px >= 470 || py < kWallH + 4 || py >= 312) return false;
    for (const auto& f : def_.furniture) {
        if (f.kind == FurnitureKind::Toy) continue;
        Rect b{f.bounds.x - 3, f.bounds.y - 2, f.bounds.w + 6, f.bounds.h + 6};
        if (b.contains(px, py)) return false;
    }
    return true;
}

bool Room::walkableTile(int tx, int ty) const {
    return walkable(tx * kTile + kTile / 2, ty * kTile + kTile / 2);
}

Point Room::nearestWalkable(int px, int py) const {
    // A* navigates on tile centres, so a pixel is only a valid destination when
    // its own tile centre is walkable too. Accepting a pixel whose tile is
    // blocked (map borders, furniture corners) made findPath() receive a goal
    // it could never reach, which surfaced as "NO PATH".
    const auto reachable = [this](int x, int y) {
        return walkable(x, y) && walkableTile(x / kTile, y / kTile);
    };

    if (reachable(px, py)) return {px, py};
    for (int r = 8; r <= 220; r += 8) {
        for (int a = 0; a < 360; a += 12) {
            const double rad = a * 3.14159265358979 / 180.0;
            int nx = px + static_cast<int>(std::cos(rad) * r);
            int ny = py + static_cast<int>(std::sin(rad) * r);
            if (reachable(nx, ny)) return {nx, ny};
        }
    }

    // No reachable pixel around the point: fall back to the centre of the
    // first walkable tile so the "valid tile" contract still holds.
    for (int ty = 0; ty < kRows; ++ty) {
        for (int tx = 0; tx < kCols; ++tx) {
            if (walkableTile(tx, ty)) {
                return {tx * kTile + kTile / 2, ty * kTile + kTile / 2};
            }
        }
    }
    return {240, 240};
}

const Furniture* Room::furnitureAt(int px, int py) const {
    for (const auto& f : def_.furniture) {
        if (f.bounds.contains(px, py)) return &f;
    }
    return nullptr;
}

const Furniture* Room::findAction(const char* action) const {
    if (!action) return nullptr;
    for (const auto& f : def_.furniture) {
        if (f.action && std::string(f.action) == action) return &f;
    }
    return nullptr;
}

Point Room::interactionPoint(const Furniture& f) const {
    const int cx = f.bounds.x + f.bounds.w / 2;
    // Prefer standing in front (below) of the furniture.
    Point p = nearestWalkable(cx, f.bounds.bottom() + 16);
    if (p.y > f.bounds.bottom() + 4) return p;
    return nearestWalkable(cx, f.bounds.y - 16);
}

}  // namespace pp
