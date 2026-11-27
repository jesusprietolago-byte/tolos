#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "game/needs.h"
#include "game/path.h"
#include "game/pet.h"
#include "game/room.h"
#include "gfx/font.h"
#include "gfx/framebuffer.h"
#include "net/server.h"

namespace {

int gFailures = 0;
int gChecks = 0;

void check(bool ok, const char* what, int line) {
    ++gChecks;
    if (!ok) {
        ++gFailures;
        std::printf("FAIL line %d: %s\n", line, what);
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)
#define CHECK_NEAR(a, b, eps) check(std::fabs((a) - (b)) <= (eps), #a " ~= " #b, __LINE__)

void testNeeds() {
    pp::Needs n;
    n.hunger = 95.0f;
    pp::applyNeedEffect(n, "feed");
    CHECK_NEAR(n.hunger, 100.0f, 0.001f);

    n.hygiene = 1.0f;
    pp::applyNeedEffect(n, "feed");
    CHECK(n.hygiene >= 0.0f);

    pp::Needs away;
    pp::applyAwayDecay(away, 7.0 * 24.0 * 3600.0);
    for (int i = 0; i < 5; ++i) CHECK(away[i] >= 15.0f);

    pp::Needs zero;
    pp::decayNeeds(zero, 1.0f);
    for (int i = 0; i < 5; ++i) CHECK(zero[i] >= 0.0f);
}

void testRooms() {
    pp::Room living(pp::RoomId::Living);
    CHECK(living.walkable(240, 200));
    CHECK(!living.walkable(10, 10));
    CHECK(!living.walkable(60, 100));  // inside the bed

    const pp::Furniture* bed = living.findAction("sleep");
    CHECK(bed != nullptr);
    if (bed) {
        const pp::Point p = living.interactionPoint(*bed);
        CHECK(living.walkable(p.x, p.y));
    }

    const pp::Point target = living.nearestWalkable(40, 100);
    CHECK(living.walkable(target.x, target.y));

    const pp::Point a{240, 200};
    const pp::Point b{240, 280};
    CHECK(pp::lineWalkable(living, a, b));

    const std::vector<pp::Point> path = pp::findPath(living, a, b);
    CHECK(!path.empty());
    for (const auto& p : path) CHECK(living.walkable(p.x, p.y));
    if (!path.empty()) {
        const pp::Point end = path.back();
        CHECK(std::abs(end.x - b.x) < 24 && std::abs(end.y - b.y) < 24);
    }

    for (int id = 0; id < 4; ++id) {
        pp::Room r(static_cast<pp::RoomId>(id));
        CHECK(r.walkable(240, 280));
        CHECK(!r.walkable(0, 0));
    }
}

void testServer(const std::string& dir) {
    const std::string path = dir + "/server.sav";
    std::error_code ec;
    std::filesystem::remove(path, ec);

    pp::LocalServer server;
    server.configure(path);
    CHECK(!server.load());

    const float before = server.needs().hunger;
    const pp::ActResult first = server.act("act-1", "feed");
    CHECK(first.ok);
    CHECK(first.seq == 1);
    const float afterFirst = server.needs().hunger;
    CHECK(afterFirst > before);

    const pp::ActResult replay = server.act("act-1", "feed");
    CHECK(replay.ok);
    CHECK(replay.seq == 1);
    CHECK_NEAR(server.needs().hunger, afterFirst, 0.001f);

    const pp::ActResult second = server.act("act-2", "play");
    CHECK(second.ok);
    CHECK(second.seq == 2);

    CHECK(server.save());
    pp::LocalServer restored;
    restored.configure(path);
    CHECK(restored.load());
    CHECK(restored.seq() == 2);
    CHECK_NEAR(restored.needs().fun, server.needs().fun, 2.0f);

    const pp::ActResult bad = server.act("", "feed");
    CHECK(!bad.ok);
}

void testGraphics() {
    CHECK(pp::Font::textWidth("AB", 1) == 11);
    CHECK(pp::Font::textWidth("", 1) == 0);

    pp::Framebuffer fb(100, 100);
    fb.clear(0);
    CHECK(fb.dirty().w == 100 && fb.dirty().h == 100);

    fb.clearDirty();
    fb.fillRect({10, 10, 5, 5}, 0xFFFF);
    CHECK(fb.dirty().x == 10 && fb.dirty().y == 10);
    CHECK(fb.dirty().w == 5 && fb.dirty().h == 5);

    fb.fillRect({20, 20, 2, 2}, 0xFFFF);
    CHECK(fb.dirty().x == 10 && fb.dirty().y == 10);
    CHECK(fb.dirty().w == 12 && fb.dirty().h == 12);

    pp::Framebuffer layer(100, 100);
    layer.clear(0x1234);
    fb.clearDirty();
    fb.copyFrom(layer, {5, 5, 10, 10});
    CHECK(fb.dirty().w == 10 && fb.dirty().h == 10);
    CHECK(fb.pixels()[5 * 100 + 5] == 0x1234);
}

void testPet() {
    pp::Room living(pp::RoomId::Living);
    pp::Pet pet;
    pet.placeAt({240, 220});
    pet.adjustNeed(0, -100.0f);
    CHECK_NEAR(pet.needs().hunger, 0.0f, 0.001f);

    pet.adjustNeed(0, 100.0f);
    CHECK_NEAR(pet.needs().hunger, 100.0f, 0.001f);

    pet.adjustNeed(0, -60.0f);
    const pp::Furniture* table = living.findAction("eat");
    CHECK(table != nullptr);
    if (table) {
        CHECK(pet.interactWith(living, *table));
        for (int i = 0; i < 600; ++i) pet.update(1.0f / 30.0f, living);
        CHECK(pet.needs().hunger > 45.0f);
    }

    pet.sleepNow(0.5f);
    const float energy = pet.needs().energy;
    for (int i = 0; i < 30; ++i) pet.update(1.0f / 30.0f, living);
    CHECK(pet.needs().energy >= energy);
}

}  // namespace

int main() {
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "pocket-pal-tests";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);

    testNeeds();
    testRooms();
    testServer(dir.string());
    testGraphics();
    testPet();

    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
