#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <vector>

#include "cli.h"
#include "game/needs.h"
#include "game/path.h"
#include "game/pet.h"
#include "game/world.h"
#include "game/room.h"
#include "gfx/font.h"
#include "gfx/framebuffer.h"
#include "net/server.h"
#include "platform/platform.h"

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
    // Hard minimum: a negative side effect can never take a need below 15.
    CHECK(n.hygiene >= 15.0f - 0.001f);
    CHECK_NEAR(n.hygiene, 15.0f, 0.001f);

    pp::Needs away;
    pp::applyAwayDecay(away, 7.0 * 24.0 * 3600.0);
    for (int i = 0; i < 5; ++i) CHECK(away[i] >= 15.0f);

    pp::Needs zero;
    pp::decayNeeds(zero, 100.0f);
    for (int i = 0; i < 5; ++i) CHECK(zero[i] >= 15.0f);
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

// D8: dirty tracking keeps a small fixed set of disjoint regions instead of one
// envelope per frame, so unrelated updates (mascot and HUD) do not drag the
// empty space between them into the transfer. dirty() stays as the bounding-box
// compatibility view for the debug overlay and the firmware logger.
void testDirtyRects(const std::string& dir) {
    const int cap = pp::Framebuffer::kMaxDirtyRects;
    CHECK(cap == 4);

    pp::Framebuffer fb(100, 100);
    fb.clearDirty();
    CHECK(fb.dirtyCount() == 0);
    CHECK(fb.dirty().empty());

    // 1: separated regions stay independent and dirty() is their envelope.
    fb.markDirty({0, 0, 10, 10});
    fb.markDirty({50, 60, 10, 10});
    CHECK(fb.dirtyCount() == 2);
    CHECK(fb.dirtyRect(0).x == 0 && fb.dirtyRect(0).y == 0);
    CHECK(fb.dirtyRect(0).w == 10 && fb.dirtyRect(0).h == 10);
    CHECK(fb.dirtyRect(1).x == 50 && fb.dirtyRect(1).y == 60);
    CHECK(fb.dirtyRect(1).w == 10 && fb.dirtyRect(1).h == 10);
    CHECK(fb.dirtyRect(-1).empty());  // out-of-range is safe and empty
    CHECK(fb.dirtyRect(2).empty());
    const pp::Rect bounds = fb.dirty();
    CHECK(bounds.x == 0 && bounds.y == 0 && bounds.w == 60 && bounds.h == 70);

    // 2: overlapping regions merge into their union (no redundant entries).
    fb.clearDirty();
    fb.markDirty({0, 0, 20, 20});
    fb.markDirty({10, 10, 20, 20});
    CHECK(fb.dirtyCount() == 1);
    CHECK(fb.dirtyRect(0).x == 0 && fb.dirtyRect(0).y == 0);
    CHECK(fb.dirtyRect(0).w == 30 && fb.dirtyRect(0).h == 30);

    // 3: a region contained in another never adds a slot, in either order.
    fb.markDirty({5, 5, 5, 5});
    CHECK(fb.dirtyCount() == 1);
    fb.clearDirty();
    fb.markDirty({5, 5, 5, 5});
    fb.markDirty({0, 0, 20, 20});
    CHECK(fb.dirtyCount() == 1);
    CHECK(fb.dirtyRect(0).w == 20 && fb.dirtyRect(0).h == 20);

    // 4: edge-touching regions with aligned spans merge at no extra cost.
    fb.clearDirty();
    fb.markDirty({0, 0, 10, 10});
    fb.markDirty({10, 0, 10, 10});
    CHECK(fb.dirtyCount() == 1);
    CHECK(fb.dirtyRect(0).w == 20 && fb.dirtyRect(0).h == 10);

    // 5: touching but very different spans stay separate when merging would add
    // a lot of untouched area.
    fb.clearDirty();
    fb.markDirty({0, 0, 98, 2});
    fb.markDirty({98, 0, 2, 20});
    CHECK(fb.dirtyCount() == 2);

    // 6: the set is bounded and every slot stays inside the envelope.
    fb.clearDirty();
    fb.markDirty({0, 0, 5, 5});
    fb.markDirty({95, 0, 5, 5});
    fb.markDirty({0, 95, 5, 5});
    fb.markDirty({95, 95, 5, 5});
    fb.markDirty({47, 47, 5, 5});
    CHECK(fb.dirtyCount() == cap);
    const pp::Rect all = fb.dirty();
    CHECK(all.x == 0 && all.y == 0 && all.w == 100 && all.h == 100);
    for (int i = 0; i < fb.dirtyCount(); ++i) {
        const pp::Rect r = fb.dirtyRect(i);
        CHECK(!r.empty());
        CHECK(r.x >= all.x && r.y >= all.y);
        CHECK(r.right() <= all.right() && r.bottom() <= all.bottom());
    }

    // 7: clipping and empty regions are preserved.
    fb.clearDirty();
    fb.markDirty({-5, -5, 20, 20});
    CHECK(fb.dirtyCount() == 1);
    CHECK(fb.dirtyRect(0).x == 0 && fb.dirtyRect(0).y == 0);
    CHECK(fb.dirtyRect(0).w == 15 && fb.dirtyRect(0).h == 15);
    fb.markDirty({-100, -100, 10, 10});
    fb.markDirty({200, 200, 10, 10});
    CHECK(fb.dirtyCount() == 1);
    CHECK(fb.dirty().w == 15 && fb.dirty().h == 15);

    // 8: drawing helpers feed the set; clear() marks the whole frame.
    fb.clearDirty();
    fb.fillRect({10, 10, 5, 5}, 0xFFFF);
    CHECK(fb.dirtyCount() == 1);
    fb.clearDirty();
    CHECK(fb.dirtyCount() == 0);
    fb.clear(0);
    CHECK(fb.dirtyCount() == 1);
    CHECK(fb.dirty().w == 100 && fb.dirty().h == 100);

    // 9: the real renderer exposes the mascot and the room-fixed panels as
    // separate regions. After a full frame, a HUD tick with the toast visible
    // damages the mascot, the HUD and the toast: the envelope spans the screen
    // height but the summed area is far smaller, which is the transfer D8 saves.
    const std::string base = dir + "/dirtyrects";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);
    {
        pp::World w("dirty", base);
        pp::Framebuffer screen(480, 320);
        screen.clearDirty();
        w.render(screen);  // first frame: full redraw
        CHECK(screen.dirtyCount() == 1);
        CHECK(screen.dirty().w == 480 && screen.dirty().h == 320);

        screen.clearDirty();
        w.update(0.26f);  // HUD tick; the toast is still visible
        w.render(screen);
        CHECK(screen.dirtyCount() >= 2);
        CHECK(screen.dirtyCount() <= pp::Framebuffer::kMaxDirtyRects);

        long total = 0;
        const pp::Rect bbox = screen.dirty();
        for (int i = 0; i < screen.dirtyCount(); ++i) {
            const pp::Rect r = screen.dirtyRect(i);
            CHECK(!r.empty());
            CHECK(r.x >= bbox.x && r.y >= bbox.y);
            CHECK(r.right() <= bbox.right() && r.bottom() <= bbox.bottom());
            total += static_cast<long>(r.w) * r.h;
        }
        const long envelope = static_cast<long>(bbox.w) * bbox.h;
        CHECK(total > 0);
        CHECK(total < envelope);
        CHECK(total < 480L * 320L);
        std::printf("dirty rects: %d slot(s), %ld px damaged vs %ld px envelope\n",
                    screen.dirtyCount(), total, envelope);

        // The compatibility view is exactly the envelope of the slots.
        CHECK(w.lastDirty().x == bbox.x && w.lastDirty().y == bbox.y);
        CHECK(w.lastDirty().w == bbox.w && w.lastDirty().h == bbox.h);
    }

    std::filesystem::remove_all(base, ec);
}

void testPet() {
    pp::Room living(pp::RoomId::Living);
    pp::Pet pet;
    pet.placeAt({240, 220});
    pet.adjustNeed(0, -100.0f);
    CHECK_NEAR(pet.needs().hunger, pp::kNeedMin, 0.001f);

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
    // Pet no longer recovers energy itself: the server owns that. It only
    // leaves the sleeping state when the timer expires (or the server says so).
    CHECK_NEAR(pet.needs().energy, energy, 0.001f);
    CHECK(pet.state() != pp::PetState::Sleeping);
}

void testPetWandering() {
    pp::Room living(pp::RoomId::Living);
    pp::Needs high;
    high.hunger = high.energy = high.hygiene = high.fun = high.affection = 90.0f;
    pp::Pet pet;
    pet.setNeeds(high);
    pet.placeAt({240, 280});

    std::string completed;
    bool sawWalking = false;
    for (int i = 0; i < 200; ++i) {
        pet.update(1.0f / 30.0f, living);
        if (pet.state() == pp::PetState::Walking) sawWalking = true;
        const std::string c = pet.takeCompletedAction();
        if (!c.empty()) completed = c;
    }
    CHECK(completed.empty());
    CHECK(pet.state() != pp::PetState::Acting);
    CHECK(sawWalking || pet.state() == pp::PetState::Idle);
}

void testPetAutonomous() {
    {
        pp::Room kitchen(pp::RoomId::Kitchen);
        pp::Needs n;
        n.hunger = 10.0f;
        n.energy = 90.0f;
        n.hygiene = 90.0f;
        n.fun = 90.0f;
        n.affection = 90.0f;
        pp::Pet pet;
        pet.setNeeds(n);
        pet.placeAt({240, 280});

        std::string completed;
        for (int i = 0; i < 600 && completed.empty(); ++i) {
            pet.update(1.0f / 30.0f, kitchen);
            const std::string c = pet.takeCompletedAction();
            if (!c.empty()) completed = c;
        }
        CHECK(completed == "feed");
        CHECK(pet.needs().hunger > 10.0f);
    }

    {
        pp::Room bedroom(pp::RoomId::Bedroom);
        pp::Needs n;
        n.hunger = 90.0f;
        n.energy = 20.0f;
        n.hygiene = 90.0f;
        n.fun = 90.0f;
        n.affection = 90.0f;
        pp::Pet pet;
        pet.setNeeds(n);
        pet.placeAt({240, 280});

        std::string completed;
        for (int i = 0; i < 600 && completed.empty(); ++i) {
            pet.update(1.0f / 30.0f, bedroom);
            const std::string c = pet.takeCompletedAction();
            if (!c.empty()) completed = c;
        }
        CHECK(completed == "sleep");
        CHECK(pet.needs().energy > 20.0f);
    }
}

void testWorld(const std::string& dir) {
    const std::string base = dir + "/world";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);

    {
        pp::World w("tester", base);
        CHECK(w.queueSize() == 0);
        CHECK(w.online());

        w.toggleOnline();
        CHECK(!w.online());

        const pp::Point p = w.pet().position();
        w.tap(p.x, p.y);
        CHECK(w.queueSize() == 1);
        CHECK(w.lastMessage() == "QUEUED cuddle");

        for (int i = 1; i < 200; ++i) w.tap(p.x, p.y);
        CHECK(w.queueSize() == 200);

        w.tap(p.x, p.y);
        CHECK(w.queueSize() == 200);
        CHECK(w.lastMessage() == "QUEUE FULL");

        const int seqBefore = w.server().seq();
        w.toggleOnline();
        CHECK(w.online());

        for (int i = 0; i < 250 && w.queueSize() != 0; ++i) w.update(0.2f);
        CHECK(w.queueSize() == 0);
        CHECK(w.server().seq() >= seqBefore + 200);
    }

    {
        const std::string ldir = base + "/lock";
        std::filesystem::remove_all(ldir, ec);
        std::filesystem::create_directories(ldir, ec);

        pp::World w("locker", ldir);
        CHECK(!w.locked());

        w.setLocked(true);
        CHECK(w.locked());

        pp::Framebuffer fb(480, 320);
        w.render(fb);
        CHECK(w.lastDirty().w == 480 && w.lastDirty().h == 320);

        w.tap(10, 10);
        CHECK(!w.locked());

        w.setLocked(true);
        CHECK(w.locked());
        w.wake();
        CHECK(!w.locked());
    }

    std::filesystem::remove_all(base, ec);
}

// A0.4: the debug overlay must display the values actually measured by the
// presenter, not a constant. setFrameStats() is the only writer; these getters
// are what the overlay reads.
void testFrameStats(const std::string& dir) {
    const std::string base = dir + "/stats";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);

    pp::World w("stats", base);
    CHECK_NEAR(w.fps(), 0.0f, 0.001f);
    CHECK_NEAR(w.frameMs(), 0.0f, 0.001f);

    w.setFrameStats(29.5f, 4.25f);
    CHECK_NEAR(w.fps(), 29.5f, 0.001f);
    CHECK_NEAR(w.frameMs(), 4.25f, 0.001f);

    w.setFrameStats(12.0f, 83.0f);
    CHECK_NEAR(w.fps(), 12.0f, 0.001f);
    CHECK_NEAR(w.frameMs(), 83.0f, 0.001f);

    std::filesystem::remove_all(base, ec);
}

// A0.4: run the real update+render path (no SDL) and time it. This proves the
// measured numbers are genuine work, and that steady-state rendering uses a
// dirty rectangle far smaller than a full frame.
void testRenderPerformance(const std::string& dir) {
    const std::string base = dir + "/perf";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);

    pp::World w("perf", base);
    pp::Framebuffer fb(480, 320);

    // Warm up: the first render bakes the static room layer.
    w.update(1.0f / 30.0f);
    fb.clearDirty();
    w.render(fb);

    const int frames = 60;
    using Clock = std::chrono::high_resolution_clock;
    const auto t0 = Clock::now();
    for (int i = 0; i < frames; ++i) {
        w.update(1.0f / 30.0f);
        fb.clearDirty();
        w.render(fb);
    }
    const auto t1 = Clock::now();

    const double totalMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    const double meanMs = totalMs / static_cast<double>(frames);

    // A real measurement is strictly positive, finite and cheap enough for 30 FPS.
    CHECK(meanMs > 0.0);
    CHECK(std::isfinite(meanMs));
    CHECK(meanMs < 100.0);  // generous ceiling; real cost is ~1-5 ms

    // Dirty-rect rendering: steady state must be well under a full frame, and
    // the summed slots must never exceed their envelope.
    const pp::Rect d = fb.dirty();
    CHECK(d.w > 0 && d.h > 0);
    CHECK(d.w * d.h < 480 * 320);
    CHECK(fb.dirtyCount() >= 1);
    CHECK(fb.dirtyCount() <= pp::Framebuffer::kMaxDirtyRects);
    long transferred = 0;
    for (int i = 0; i < fb.dirtyCount(); ++i) {
        const pp::Rect r = fb.dirtyRect(i);
        CHECK(!r.empty());
        CHECK(r.x >= d.x && r.y >= d.y);
        CHECK(r.right() <= d.right() && r.bottom() <= d.bottom());
        transferred += static_cast<long>(r.w) * r.h;
    }
    CHECK(transferred > 0);
    CHECK(transferred <= static_cast<long>(d.w) * d.h);

    std::printf("render perf: %.3f ms/frame mean over %d frames "
                "(last dirty %d rects, %dx%d envelope, %ld px)\n",
                meanMs, frames, fb.dirtyCount(), d.w, d.h, transferred);

    std::filesystem::remove_all(base, ec);
}

// A0.2: platform services contract — both host and ESP32 must agree on these
// semantics (nullptr on failure, round-trip read/write, monotonic-ish clock).
void testPlatformServices(const std::string& dir) {
    CHECK(pp::allocLarge(0) == nullptr);

    void* p = pp::allocLarge(256);
    CHECK(p != nullptr);
    std::memset(p, 0xAB, 256);
    pp::freeLarge(p);

    // A large allocation must not throw on the host; it should return nullptr
    // when memory is unavailable (ESP32 contract). We can't exhaust memory here,
    // so we just check the null path is reachable and stable.
    pp::freeLarge(nullptr);

    // Clock service must be installed by the host default registrar.
    CHECK(pp::nowSeconds() > 0.0);

    const std::string base = dir + "/plat";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);
    const std::string path = base + "/roundtrip.txt";
    const std::string payload = "tolos-portability-123";
    CHECK(pp::writeFile(path, payload));
    std::string out;
    CHECK(pp::readFile(path, out));
    CHECK(out == payload);

    std::filesystem::remove_all(base, ec);
}

// A0.2: deterministic behaviour of the shared game logic. Given identical
// inputs the Pet must decay identically on both platforms (no platform-specific
// timing or RNG divergence in the steady state).
void testDeterministicBehaviour() {
    pp::Room living(pp::RoomId::Living);
    pp::Needs n;
    n.hunger = 78.0f;
    n.energy = 82.0f;
    n.hygiene = 74.0f;
    n.fun = 70.0f;
    n.affection = 76.0f;
    pp::Pet pet;
    pet.setNeeds(n);
    pet.placeAt({240, 220});

    for (int i = 0; i < 100; ++i) pet.update(1.0f / 30.0f, living);

    // Hunger/energy no longer decay inside Pet::update (server-authoritative).
    // With needs above the action threshold no autonomous action triggers, so
    // values stay at their initial values.
    CHECK_NEAR(pet.needs().hunger, 78.0f, 0.005f);
    CHECK_NEAR(pet.needs().energy, 82.0f, 0.005f);
    CHECK(pet.state() != pp::PetState::Acting);
}

// A0.5: applyNeedEffect coverage for every action + clamping at 0/100.
void testNeedsAllActions() {
    auto base = []() {
        pp::Needs n; n.hunger=n.energy=n.hygiene=n.fun=n.affection=50.0f; return n;
    };

    // feed: hunger +30, hygiene -2
    { pp::Needs n=base(); pp::applyNeedEffect(n,"feed");
      CHECK_NEAR(n.hunger,80.0f,0.001f); CHECK_NEAR(n.hygiene,48.0f,0.001f); }
    // eat: hunger +22
    { pp::Needs n=base(); pp::applyNeedEffect(n,"eat");
      CHECK_NEAR(n.hunger,72.0f,0.001f); }
    // sleep: energy +42
    { pp::Needs n=base(); pp::applyNeedEffect(n,"sleep");
      CHECK_NEAR(n.energy,92.0f,0.001f); }
    // wash: hygiene +34, fun -2
    { pp::Needs n=base(); pp::applyNeedEffect(n,"wash");
      CHECK_NEAR(n.hygiene,84.0f,0.001f); CHECK_NEAR(n.fun,48.0f,0.001f); }
    // play: fun +30, energy -5
    { pp::Needs n=base(); pp::applyNeedEffect(n,"play");
      CHECK_NEAR(n.fun,80.0f,0.001f); CHECK_NEAR(n.energy,45.0f,0.001f); }
    // cuddle: affection +32, fun +8
    { pp::Needs n=base(); pp::applyNeedEffect(n,"cuddle");
      CHECK_NEAR(n.affection,82.0f,0.001f); CHECK_NEAR(n.fun,58.0f,0.001f); }
    // inspect: fun +10, affection +4
    { pp::Needs n=base(); pp::applyNeedEffect(n,"inspect");
      CHECK_NEAR(n.fun,60.0f,0.001f); CHECK_NEAR(n.affection,54.0f,0.001f); }
    // unknown action: affection +6
    { pp::Needs n=base(); pp::applyNeedEffect(n,"nope");
      CHECK_NEAR(n.affection,56.0f,0.001f); }

    // Clamping at 100
    { pp::Needs n=base(); n.hunger=95.0f; pp::applyNeedEffect(n,"feed");
      CHECK_NEAR(n.hunger,100.0f,0.001f); }
    // Clamping at the hard minimum (15), not 0
    { pp::Needs n=base(); n.energy=16.0f; pp::applyNeedEffect(n,"play");
      CHECK_NEAR(n.energy,15.0f,0.001f); }
    { pp::Needs n=base(); n.hygiene=16.0f; pp::applyNeedEffect(n,"feed");
      CHECK_NEAR(n.hygiene,15.0f,0.001f); }

    // decayNeeds decays all 5
    { pp::Needs n=base();
      pp::decayNeeds(n, 10.0f);
      CHECK(n.hunger < 50.0f && n.energy < 50.0f && n.hygiene < 50.0f &&
            n.fun < 50.0f && n.affection < 50.0f); }

    // applyAwayDecay: floor 15, cap 24h, grace 0.25
    { pp::Needs n=base();
      pp::applyAwayDecay(n, 100.0 * 24.0 * 3600.0); // way more than 24h
      for (int i=0;i<5;++i) CHECK(n[i] >= 15.0f); }
    { pp::Needs n=base(); n.hunger=20.0f;
      pp::applyAwayDecay(n, 1.0); // tiny absence
      CHECK(n.hunger > 15.0f); }
    { pp::Needs avg=base(); CHECK_NEAR(avg.average(), 50.0f, 0.001f); }
}

// A0.5: FSM state transitions and cancel/moveTo.
void testPetFSM() {
    pp::Room living(pp::RoomId::Living);

    // Low energy -> Sleeping (energy sits at the hard floor now)
    { pp::Needs n; n.energy = 5.0f; n.hunger=n.hygiene=n.fun=n.affection=80.0f;
      pp::Pet pet; pet.setNeeds(n); pet.placeAt({240,220});
      CHECK_NEAR(pet.needs().energy, pp::kNeedMin, 0.001f);
      pet.update(1.0f/30.0f, living);
      CHECK(pet.state() == pp::PetState::Sleeping); }

    // cancel() from Walking returns to Idle
    { pp::Pet pet; pet.placeAt({240,220});
      pp::Point target{240,280};
      if (pet.moveTo(living, target)) {
          CHECK(pet.walking());
          pet.cancel();
          CHECK(!pet.walking());
          CHECK(pet.state() == pp::PetState::Idle);
      } }

    // sleepNow forces Sleeping
    { pp::Pet pet; pet.placeAt({240,220});
      pet.sleepNow(5.0f);
      CHECK(pet.state() == pp::PetState::Sleeping);
      CHECK_NEAR(pet.needs().energy, pet.needs().energy, 0.001f); }

    // state()/walking()/position()/bounds() sanity
    { pp::Pet pet; pet.placeAt({100,200});
      CHECK(pet.position().x == 100 && pet.position().y == 200);
      const pp::Rect b = pet.bounds();
      CHECK(!b.empty());
      CHECK(pet.state() == pp::PetState::Idle);
      CHECK(!pet.walking()); }

    // mood/activity return non-null strings
    { pp::Pet pet;
      CHECK(pet.mood() != nullptr);
      CHECK(pet.activity() != nullptr);
      CHECK(std::strlen(pet.mood()) > 0); }

    // adjustNeed clamps both ends (already tested, repeat boundary)
    { pp::Pet pet; pet.adjustNeed(0, 1000.0f); CHECK_NEAR(pet.needs().hunger,100.0f,0.001f);
      pet.adjustNeed(0, -1000.0f); CHECK_NEAR(pet.needs().hunger,pp::kNeedMin,0.001f); }

    // setNeeds reconciles and normalises the input
    { pp::Pet pet; pp::Needs n; n.hunger=12.0f; n.energy=250.0f; pet.setNeeds(n);
      CHECK_NEAR(pet.needs().hunger,pp::kNeedMin,0.001f);
      CHECK_NEAR(pet.needs().energy,100.0f,0.001f); }
}

// A0.5: every pet action completes and affects needs.
void testPetAllActions() {
    struct Case { pp::RoomId room; const char* action; int needIdx; };
    // feed (kitchen bowl), sleep (bedroom bed), wash (kitchen counter),
    // play (living toy), cuddle (living sofa), eat (living table), inspect (living shelf)
    const std::pair<pp::RoomId,const char*> cases[] = {
        {pp::RoomId::Kitchen, "feed"},
        {pp::RoomId::Bedroom, "sleep"},
        {pp::RoomId::Kitchen, "wash"},
        {pp::RoomId::Living,  "play"},
        {pp::RoomId::Living,  "cuddle"},
        {pp::RoomId::Living,  "eat"},
        {pp::RoomId::Living,  "inspect"},
    };
    for (auto& c : cases) {
        pp::Room room(c.first);
        pp::Needs n; n.hunger=n.energy=n.hygiene=n.fun=n.affection=30.0f;
        pp::Pet pet; pet.setNeeds(n); pet.placeAt({240,280});
        const pp::Furniture* f = room.findAction(c.second);
        CHECK(f != nullptr);
        if (!f) continue;
        std::string completed;
        // kick off
        pet.interactWith(room, *f);
        for (int i=0;i<1200 && completed.empty();++i) {
            pet.update(1.0f/30.0f, room);
            const std::string c2 = pet.takeCompletedAction();
            if (!c2.empty()) completed = c2;
        }
        CHECK(completed == c.second);
    }
}

// A0.5: server tick, room, lastAction, eventCount, snapshot.
void testServerExtended(const std::string& dir) {
    const std::string path = dir + "/srvext.sav";
    std::error_code ec; std::filesystem::remove(path, ec);

    pp::LocalServer server; server.configure(path);
    server.act("a1","feed");
    CHECK(server.lastAction() == "feed");
    CHECK(server.eventCount() == 1);
    CHECK(server.seq() == 1);

    const float beforeTick = server.needs().hunger;
    // tick decays needs (asleep = false, so no energy recovery)
    server.tick(10.0f, false);
    CHECK(server.needs().hunger < beforeTick);

    // room round-trip
    server.setRoom("garden");
    CHECK(server.room() == "garden");

    // snapshot
    pp::Needs out; server.pushSnapshotTo(out);
    CHECK_NEAR(out.hunger, server.needs().hunger, 0.001f);

    // second act increments
    server.act("a2","play");
    CHECK(server.eventCount() == 2);
    CHECK(server.seq() == 2);
}

// A0.5: World input paths.
void testWorldInput(const std::string& dir) {
    const std::string base = dir + "/winput";
    std::error_code ec; std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);

    pp::World w("inp", base);
    // start living
    CHECK(std::string(w.room().name()) == "LIVING ROOM");

    // tap door -> bedroom
    w.tap(430, 30);
    CHECK(std::string(w.room().name()) == "BEDROOM");

    // changeRoom / swipeRoom
    w.changeRoom(pp::RoomId::Garden);
    CHECK(std::string(w.room().name()) == "GARDEN");
    w.swipeRoom(1); // garden -> living
    CHECK(std::string(w.room().name()) == "LIVING ROOM");

    // tap empty space -> pet walks
    w.tap(240, 280);
    // pet may start walking (or already there); just ensure no crash and state valid
    CHECK(w.pet().state() == pp::PetState::Idle ||
          w.pet().state() == pp::PetState::Walking);

    // debugWeakenPet
    const float hBefore = w.pet().needs().hunger;
    w.debugWeakenPet();
    CHECK(w.pet().needs().hunger <= hBefore);

    // saveNow no crash
    w.saveNow();

    // locked render full redraw
    w.setLocked(true);
    CHECK(w.locked());
    pp::Framebuffer fb(480,320);
    w.render(fb);
    CHECK(w.lastDirty().w == 480 && w.lastDirty().h == 320);
    w.wake();
    CHECK(!w.locked());

    std::filesystem::remove_all(base, ec);
}

// A0.5: Room boundaries, door, furniture.
void testRoomExtended() {
    pp::Room living(pp::RoomId::Living);
    // boundaries
    CHECK(!living.walkable(-1, 200));
    CHECK(!living.walkable(481, 200));
    CHECK(!living.walkable(240, 0));
    CHECK(!living.walkable(240, 319));
    CHECK(living.walkable(240, 200));

    const pp::Rect dr = living.doorRect();
    CHECK(!dr.empty());
    CHECK(living.inDoor(dr.x + 2, dr.y + 2));

    // furnitureAt on a known item
    const pp::Furniture* f = living.furnitureAt(256+5, 160+5);
    CHECK(f != nullptr);
    if (f) CHECK(std::string(f->name) == "TABLE");

    // findAction unknown
    CHECK(living.findAction("nope") == nullptr);
}

// A0.7: single source of truth for needs (server-authoritative decay).
void testSingleDecay(const std::string& dir) {
    const std::string base = dir + "/singledecay";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);

    // Online: needs decay once (server), pet mirrors server.
    {
        pp::World w("sd", base + "/on");
        std::filesystem::create_directories(base + "/on", ec);
        const float before = w.server().needs().hunger;
        for (int i = 0; i < 30; ++i) w.update(1.0f / 30.0f);
        const float after = w.server().needs().hunger;
        // single decay: ~0.050 over 1s (not 2x)
        CHECK_NEAR(after, before - 0.050f, 0.01f);
        // pet mirrors server (no double decay, no jump)
        CHECK_NEAR(w.pet().needs().hunger, w.server().needs().hunger, 0.001f);
        CHECK_NEAR(w.pet().needs().energy, w.server().needs().energy, 0.001f);
    }

    // Offline: needs still decay (mirrored), no crash, pet stays coherent.
    {
        pp::World w("sd2", base + "/off");
        std::filesystem::create_directories(base + "/off", ec);
        w.toggleOnline();
        CHECK(!w.online());
        const float before = w.pet().needs().hunger;
        for (int i = 0; i < 30; ++i) w.update(1.0f / 30.0f);
        // pet hunger should have decreased (mirrored decay)
        CHECK(w.pet().needs().hunger < before);
        CHECK_NEAR(w.pet().needs().hunger, w.server().needs().hunger, 0.5f);
    }

    // Action modifies needs and sync keeps coherence (online).
    {
        pp::World w("sd3", base + "/act");
        std::filesystem::create_directories(base + "/act", ec);
        const pp::Point p = w.pet().position();
        w.tap(p.x, p.y); // cuddle
        for (int i = 0; i < 120 && w.pet().state() != pp::PetState::Idle; ++i)
            w.update(1.0f / 30.0f);
        for (int i = 0; i < 10; ++i) w.update(1.0f / 30.0f);
        CHECK(w.pet().needs().affection >= 0.0f);
        CHECK_NEAR(w.pet().needs().hunger, w.server().needs().hunger, 0.5f);
    }

    // Queue full + reconnect does not duplicate.
    {
        pp::World w("sd4", base + "/q");
        std::filesystem::create_directories(base + "/q", ec);
        w.toggleOnline();
        const pp::Point p = w.pet().position();
        for (int i = 0; i < 205; ++i) w.tap(p.x, p.y);
        CHECK(w.queueSize() == 200);
        const int seqBefore = w.server().seq();
        w.toggleOnline();
        CHECK(w.online());
        for (int i = 0; i < 500 && w.queueSize() != 0; ++i) w.update(0.2f);
        CHECK(w.queueSize() == 0);
        CHECK(w.server().seq() <= seqBefore + 200);
        CHECK(w.server().seq() >= seqBefore);
    }

    std::filesystem::remove_all(base, ec);
}

// A0.8: D1 (server-side sleep recovery) and D2 (hard minimum 15) regressions.
void testSleepAndNeedBounds(const std::string& dir) {
    const std::string base = dir + "/sleepbounds";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);

    // 1 + 2 + 3: the server recovers energy only while asleep and the other
    // needs keep decaying, so client and server cannot drift apart.
    {
        pp::LocalServer s;
        pp::Needs n;
        n.hunger = 60.0f;
        n.energy = pp::kNeedMin;
        n.hygiene = 60.0f;
        n.fun = 60.0f;
        n.affection = 60.0f;
        s.setNeeds(n);

        for (int i = 0; i < 30; ++i) s.tick(1.0f / 30.0f, true);
        CHECK(s.needs().energy > pp::kNeedMin + 0.9f);  // ~+1.1 per second
        CHECK(s.needs().energy <= pp::kNeedMax);
        CHECK(s.needs().hunger < 60.0f);
        CHECK(s.needs().hygiene < 60.0f);
        CHECK(s.needs().fun < 60.0f);
        CHECK(s.needs().affection < 60.0f);

        // Awake: energy only decays again, no free regeneration.
        const float awakeStart = s.needs().energy;
        for (int i = 0; i < 30; ++i) s.tick(1.0f / 30.0f, false);
        CHECK(s.needs().energy < awakeStart);
        CHECK(s.needs().energy >= pp::kNeedMin);
    }

    // 4: interaction wakes the pet; online it mirrors the authoritative value.
    {
        pp::World w("sleeplive", base + "/on");
        for (int i = 0; i < 3; ++i) w.debugWeakenPet();
        CHECK_NEAR(w.server().needs().energy, pp::kNeedMin, 0.001f);
        CHECK_NEAR(w.pet().needs().energy, pp::kNeedMin, 0.001f);

        for (int i = 0; i < 10; ++i) w.update(1.0f / 30.0f);
        CHECK(w.pet().state() == pp::PetState::Sleeping);
        CHECK(w.server().needs().energy > pp::kNeedMin);
        CHECK_NEAR(w.pet().needs().energy, w.server().needs().energy, 0.001f);
        CHECK_NEAR(w.pet().needs().hunger, w.server().needs().hunger, 0.001f);

        w.tap(112, 252);  // living sofa (cuddle) -> walks, leaves Sleeping
        CHECK(w.pet().state() != pp::PetState::Sleeping);
    }

    // 5: live decay can never dig below the minimum, however long it runs.
    {
        pp::Needs n;
        n.hunger = n.energy = n.hygiene = n.fun = n.affection = pp::kNeedMax;
        for (int i = 0; i < 5000; ++i) pp::decayNeeds(n, 1.0f);
        for (int i = 0; i < 5; ++i) CHECK_NEAR(n[i], pp::kNeedMin, 0.001f);
    }

    // 6 + 7: actions and debug adjustments respect both bounds.
    {
        // Negative side effects clamp at the floor, never below it.
        { pp::Needs n; n.energy = 16.0f; n.hunger = n.hygiene = n.fun =
            n.affection = 50.0f;
          pp::applyNeedEffect(n, "play");
          CHECK_NEAR(n.energy, pp::kNeedMin, 0.001f); }
        { pp::Needs n; n.hygiene = 16.0f; n.hunger = n.energy = n.fun =
            n.affection = 50.0f;
          pp::applyNeedEffect(n, "feed");
          CHECK_NEAR(n.hygiene, pp::kNeedMin, 0.001f); }
        { pp::Needs n; n.fun = 16.0f; n.hunger = n.energy = n.hygiene =
            n.affection = 50.0f;
          pp::applyNeedEffect(n, "wash");
          CHECK_NEAR(n.fun, pp::kNeedMin, 0.001f); }

        // Positive effects clamp at the cap.
        { pp::Needs hi;
          hi.hunger = hi.energy = hi.hygiene = hi.fun = hi.affection = 100.0f;
          pp::applyNeedEffect(hi, "sleep");
          pp::applyNeedEffect(hi, "cuddle");
          pp::applyNeedEffect(hi, "feed");
          pp::applyNeedEffect(hi, "wash");
          for (int i = 0; i < 5; ++i) CHECK(hi[i] <= pp::kNeedMax + 0.001f);
          CHECK_NEAR(hi.energy, pp::kNeedMax, 0.001f);
          CHECK_NEAR(hi.hunger, pp::kNeedMax, 0.001f); }

        // Debug adjustments clamp at both ends.
        pp::LocalServer s;
        s.adjustNeed(0, -1000.0f);
        CHECK_NEAR(s.needs().hunger, pp::kNeedMin, 0.001f);
        s.adjustNeed(0, 1000.0f);
        CHECK_NEAR(s.needs().hunger, pp::kNeedMax, 0.001f);
    }

    // 8: away decay respects both bounds.
    {
        pp::Needs n;
        n.hunger = n.energy = n.hygiene = n.fun = n.affection = pp::kNeedMax;
        pp::applyAwayDecay(n, 365.0 * 24.0 * 3600.0);
        for (int i = 0; i < 5; ++i) CHECK_NEAR(n[i], pp::kNeedMin, 0.001f);

        pp::Needs low;
        low.hunger = low.energy = low.hygiene = low.fun = low.affection = 0.0f;
        pp::applyAwayDecay(low, 3600.0);
        for (int i = 0; i < 5; ++i) CHECK(low[i] >= pp::kNeedMin - 0.001f);

        pp::Needs untouched;
        untouched.hunger = untouched.energy = untouched.hygiene = untouched.fun =
            untouched.affection = 90.0f;
        pp::applyAwayDecay(untouched, 0.0);
        for (int i = 0; i < 5; ++i) CHECK_NEAR(untouched[i], 90.0f, 0.001f);
    }

    // 9: a snapshot with out-of-range values is normalised on load.
    {
        const std::string path = base + "/legacy.sav";
        std::ofstream out(path);
        out << "seq=7\n"
               "events=7\n"
               "room=bedroom\n"
               "hunger=0\n"
               "energy=150\n"
               "hygiene=-5\n"
               "fun=50\n"
               "affection=200\n"
               "saved_at=0\n";
        out.close();

        pp::LocalServer s;
        s.configure(path);
        CHECK(s.load());
        CHECK_NEAR(s.needs().hunger, pp::kNeedMin, 0.001f);
        CHECK_NEAR(s.needs().energy, pp::kNeedMax, 0.001f);
        CHECK_NEAR(s.needs().hygiene, pp::kNeedMin, 0.001f);
        CHECK_NEAR(s.needs().fun, 50.0f, 0.001f);
        CHECK_NEAR(s.needs().affection, pp::kNeedMax, 0.001f);
        CHECK(s.seq() == 7);
    }

    // 10: offline keeps the same rules (decay + sleep recovery, no server).
    {
        pp::World w("sleepoff", base + "/off");
        w.toggleOnline();
        CHECK(!w.online());
        for (int i = 0; i < 3; ++i) w.debugWeakenPet();
        for (int i = 0; i < 20; ++i) w.update(1.0f / 30.0f);
        CHECK(w.pet().state() == pp::PetState::Sleeping);
        CHECK(w.pet().needs().energy > pp::kNeedMin);
        CHECK(w.pet().needs().energy <= pp::kNeedMax);
    }

    // 11: sync must not apply an action effect twice.
    {
        pp::World w("sleepdbl", base + "/dbl");
        const float funBefore = w.server().needs().fun;
        const int eventsBefore = w.server().eventCount();
        w.tap(w.pet().position().x, w.pet().position().y);  // cuddle: fun +8
        for (int i = 0; i < 5; ++i) w.update(1.0f / 30.0f);
        CHECK(w.server().eventCount() == eventsBefore + 1);
        CHECK(w.server().needs().fun <= funBefore + 8.0f + 0.001f);
        CHECK(w.server().needs().fun > funBefore + 7.0f);
        CHECK_NEAR(w.pet().needs().fun, w.server().needs().fun, 0.001f);
    }

    std::filesystem::remove_all(base, ec);
}

// A0.9: D3 - unlocking must repaint the whole screen. The lock screen is drawn
// straight into the presented frame, so a plain dirty-rect render after wake
// left stale black areas behind. Both the P key (setLocked) and the touch wake
// paths (tap/long press) must request a full redraw.
void testUnlockFullRedraw(const std::string& dir) {
    const std::string base = dir + "/unlock";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);

    const int kw = 480, kh = 320;
    const uint16_t lockBg = pp::rgb565(18, 14, 16);
    pp::Framebuffer fb(kw, kh);

    auto renderFrame = [&](pp::World& w) {
        fb.clearDirty();
        w.render(fb);
        return fb.dirty();
    };

    // 1 + 2 + 4 + 5 + 6: P key lock/unlock (setLocked) asks for a full repaint
    // and restores the previous frame exactly.
    {
        pp::World w("unlockp", base + "/p");
        const pp::Rect first = renderFrame(w);
        CHECK(first.w == kw && first.h == kh);
        std::vector<uint16_t> reference(fb.pixels(), fb.pixels() + kw * kh);

        // 6: steady-state rendering still uses dirty rects.
        const pp::Rect steady = renderFrame(w);
        CHECK(steady.w < kw && steady.h < kh);

        // 1: lock with P (sim maps P to setLocked(!locked)).
        w.setLocked(true);
        CHECK(w.locked());
        const pp::Rect locked = renderFrame(w);
        CHECK(locked.w == kw && locked.h == kh);
        CHECK(fb.pixels()[0] == lockBg);

        // 2: unlock with P -> full repaint requested.
        w.setLocked(false);
        CHECK(!w.locked());
        const pp::Rect unlocked = renderFrame(w);
        CHECK(unlocked.w == kw && unlocked.h == kh);

        // 5: the frame is restored pixel for pixel, nothing stays black.
        CHECK(std::equal(reference.begin(), reference.end(), fb.pixels()));

        // 6: back to dirty-rect rendering after the full repaint.
        const pp::Rect after = renderFrame(w);
        CHECK(after.w < kw && after.h < kh);
    }

    // 3 + 4 + 5: tap/long-press wake follows the same unlock path.
    {
        pp::World w("unlocktap", base + "/tap");
        renderFrame(w);
        std::vector<uint16_t> reference(fb.pixels(), fb.pixels() + kw * kh);
        renderFrame(w);

        w.setLocked(true);
        renderFrame(w);
        CHECK(w.locked());
        w.tap(240, 160);  // tap while locked -> wake
        CHECK(!w.locked());
        const pp::Rect woken = renderFrame(w);
        CHECK(woken.w == kw && woken.h == kh);
        CHECK(std::equal(reference.begin(), reference.end(), fb.pixels()));

        w.setLocked(true);
        renderFrame(w);
        w.longPress(240, 160);  // long press while locked -> wake
        CHECK(!w.locked());
        const pp::Rect longWoken = renderFrame(w);
        CHECK(longWoken.w == kw && longWoken.h == kh);
        CHECK(std::equal(reference.begin(), reference.end(), fb.pixels()));

        // wake() on an already unlocked world must not force a full repaint.
        const pp::Rect steady = renderFrame(w);
        CHECK(steady.w < kw && steady.h < kh);
        w.wake();
        CHECK(!w.locked());
        const pp::Rect afterWake = renderFrame(w);
        CHECK(afterWake.w < kw && afterWake.h < kh);
    }

    std::filesystem::remove_all(base, ec);
}

// A1.0: D4 - the saved room must be restored. The constructor used to build
// Living unconditionally and then overwrite the loaded snapshot with
// setRoom("living"); now the slug is validated, the matching room is built and
// only that canonical value is written back to the server.
void testRoomRestore(const std::string& dir) {
    const std::string base = dir + "/roomrestore";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);

    auto writeSave = [](const std::string& path, const std::string& room,
                        int seq, bool includeRoom) {
        std::ofstream out(path);
        out << "seq=" << seq << "\n";
        out << "events=" << seq << "\n";
        if (includeRoom) out << "room=" << room << "\n";
        out << "hunger=44\nenergy=55\nhygiene=66\nfun=77\naffection=88\n";
        out << "saved_at=0\n";  // skip away decay so needs are exact
    };

    // 1: a brand-new profile starts in Living and does not invent a save.
    {
        pp::World w("newgame", base);
        CHECK(w.room().id() == pp::RoomId::Living);
        CHECK(w.server().room() == "living");
        CHECK(!std::filesystem::exists(base + "/newgame.sav"));
    }

    // 2 + 3 + 4: round trip through the real save file for every room, and
    // the restored room layer is baked on the first full redraw and then
    // reused through dirty rects.
    const pp::RoomId targets[] = {pp::RoomId::Kitchen, pp::RoomId::Bedroom,
                                  pp::RoomId::Garden};
    for (pp::RoomId target : targets) {
        const std::string profile = std::string("rt_") + pp::roomSlug(target);
        {
            pp::World w(profile, base);
            w.changeRoom(target);
            w.saveNow();
        }
        pp::World w(profile, base);
        CHECK(w.room().id() == target);
        CHECK(w.server().room() == pp::roomSlug(target));

        pp::Framebuffer fb(480, 320);
        fb.clearDirty();
        w.render(fb);
        CHECK(fb.dirty().w == 480 && fb.dirty().h == 320);
        fb.clearDirty();
        w.render(fb);
        CHECK(fb.dirty().w < 480 && fb.dirty().h < 320);
    }

    // 5: an unknown room falls back to Living, normalised server-side.
    writeSave(base + "/bad.sav", "atlantis", 42, true);
    {
        pp::World w("bad", base);
        CHECK(w.room().id() == pp::RoomId::Living);
        CHECK(w.server().room() == "living");

        // 7: needs and the server sequence survive the fallback untouched.
        CHECK(w.server().seq() == 42);
        CHECK_NEAR(w.server().needs().hunger, 44.0f, 0.001f);
        CHECK_NEAR(w.server().needs().energy, 55.0f, 0.001f);
        CHECK_NEAR(w.server().needs().hygiene, 66.0f, 0.001f);
        CHECK_NEAR(w.server().needs().fun, 77.0f, 0.001f);
        CHECK_NEAR(w.server().needs().affection, 88.0f, 0.001f);
        CHECK_NEAR(w.pet().needs().fun, 77.0f, 0.001f);
    }

    // Missing or empty room key also falls back to a safe Living.
    writeSave(base + "/noroom.sav", "", 3, false);
    {
        pp::World w("noroom", base);
        CHECK(w.room().id() == pp::RoomId::Living);
        CHECK(w.server().room() == "living");
        CHECK(w.server().seq() == 3);
    }
    writeSave(base + "/emptyroom.sav", "", 4, true);
    {
        pp::World w("emptyroom", base);
        CHECK(w.room().id() == pp::RoomId::Living);
        CHECK(w.server().room() == "living");
    }

    // Unit-level validation: only the four known slugs are accepted.
    CHECK(pp::roomIdFromSlug("garden") == pp::RoomId::Garden);
    CHECK(pp::roomIdFromSlug("bedroom") == pp::RoomId::Bedroom);
    CHECK(pp::roomIdFromSlug("GARDEN") == pp::RoomId::Living);
    CHECK(pp::roomIdFromSlug("basement") == pp::RoomId::Living);
    CHECK(pp::roomIdFromSlug("") == pp::RoomId::Living);
    CHECK(pp::roomIdFromSlug("kitchen", pp::RoomId::Bedroom) ==
          pp::RoomId::Kitchen);

    // 6: changing rooms after loading is persisted on the next save.
    writeSave(base + "/reload.sav", "kitchen", 7, true);
    {
        pp::World w("reload", base);
        CHECK(w.room().id() == pp::RoomId::Kitchen);
        w.changeRoom(pp::RoomId::Garden);
        CHECK(w.server().room() == "garden");
        w.saveNow();
    }
    {
        pp::World w("reload", base);
        CHECK(w.room().id() == pp::RoomId::Garden);
        CHECK(w.server().room() == "garden");
        CHECK(w.server().seq() == 7);
    }

    // The restored frame is the baked target room, not a Living room.
    writeSave(base + "/visual.sav", "kitchen", 5, true);
    {
        pp::World ref("refvis", base + "/ref");
        ref.changeRoom(pp::RoomId::Kitchen);
        pp::Framebuffer refFb(480, 320);
        ref.render(refFb);
        const uint16_t kitchenPixel = refFb.pixels()[250 * 480 + 450];

        pp::World live("livvis", base + "/liv");
        pp::Framebuffer liveFb(480, 320);
        live.render(liveFb);
        CHECK(liveFb.pixels()[250 * 480 + 450] != kitchenPixel);

        pp::World w("visual", base);
        pp::Framebuffer fb(480, 320);
        w.render(fb);
        CHECK(fb.pixels()[250 * 480 + 450] == kitchenPixel);
    }

    std::filesystem::remove_all(base, ec);
}

// A1.1: D5 - A* navigates on tile centres, so every destination returned by
// nearestWalkable() must have a walkable tile, not merely a walkable pixel.
// The old pixel-only version returned points on tile column 0/29, tile row 19
// and furniture corners whose centre is blocked, so findPath() could never
// reach the goal and the pet showed "NO PATH".
void testPathfindingEdges() {
    const auto validTile = [](const pp::Room& room, pp::Point p) {
        return room.walkableTile(p.x / 16, p.y / 16);
    };

    const pp::RoomId allRooms[] = {pp::RoomId::Living, pp::RoomId::Bedroom,
                                   pp::RoomId::Kitchen, pp::RoomId::Garden};
    const pp::Point probes[] = {
        {12, 240},    // 1: left edge (tile 0 centre is blocked)
        {468, 240},   // 2: right edge (tile 29 centre is blocked)
        {12, 70},     // 3: floor corners
        {468, 70},
        {12, 310},
        {468, 310},
        {68, 108},    // 5: inside the living/bedroom bed
        {240, 10},    // wall band
        {-200, -50},  // 6: outside the map
        {1000, 900},
    };

    for (pp::RoomId id : allRooms) {
        pp::Room room(id);
        const pp::Point start = room.nearestWalkable(240, 240);
        CHECK(validTile(room, start));

        for (pp::Point p : probes) {
            const pp::Point dest = room.nearestWalkable(p.x, p.y);
            CHECK(validTile(room, dest));  // 9: never an invalid tile
            CHECK(room.walkable(dest.x, dest.y));

            const std::vector<pp::Point> path = pp::findPath(room, start, dest);
            if (dest.x / 16 != start.x / 16 || dest.y / 16 != start.y / 16) {
                CHECK(!path.empty());  // 1-6: reachable after normalisation
                for (pp::Point w : path) CHECK(validTile(room, w));
            }
        }

        // 4: points around every furniture item normalise to a reachable tile.
        for (const pp::Furniture& f : room.def().furniture) {
            const pp::Point around[] = {
                {f.bounds.x - 4, f.bounds.y - 4},
                {f.bounds.right() + 3, f.bounds.y - 4},
                {f.bounds.x - 4, f.bounds.bottom() + 3},
                {f.bounds.right() + 3, f.bounds.bottom() + 3},
                {f.bounds.x + f.bounds.w / 2, f.bounds.y + f.bounds.h / 2},
            };
            for (pp::Point p : around) {
                CHECK(validTile(room, room.nearestWalkable(p.x, p.y)));
            }
        }
    }

    // The old discrepancy, pinned down: a walkable pixel whose tile is not.
    {
        pp::Room living(pp::RoomId::Living);
        CHECK(living.walkable(12, 240));
        CHECK(!living.walkableTile(12 / 16, 240 / 16));
        CHECK(living.walkable(468, 240));
        CHECK(!living.walkableTile(468 / 16, 240 / 16));

        const pp::Point left = living.nearestWalkable(12, 240);
        const pp::Point right = living.nearestWalkable(468, 240);
        CHECK(validTile(living, left));
        CHECK(validTile(living, right));
        CHECK(!pp::findPath(living, {240, 220}, {12, 240}).empty());
        CHECK(!pp::findPath(living, {240, 220}, {468, 240}).empty());
    }

    // 7: normal navigation between two walkable points.
    {
        pp::Room living(pp::RoomId::Living);
        const pp::Point a = living.nearestWalkable(200, 200);
        const pp::Point b = living.nearestWalkable(360, 240);
        CHECK(validTile(living, a));
        CHECK(validTile(living, b));
        const std::vector<pp::Point> path = pp::findPath(living, a, b);
        CHECK(!path.empty());
        for (pp::Point w : path) CHECK(validTile(living, w));
        CHECK(path.back().x / 16 == b.x / 16 && path.back().y / 16 == b.y / 16);

        // 6: the only legitimate "no path" is already standing on the goal.
        CHECK(pp::findPath(living, a, a).empty());
        pp::Pet pet;
        pet.placeAt(a);
        CHECK(pet.moveTo(living, a));
        CHECK(pet.state() != pp::PetState::Walking);
    }

    // 9: exhaustive invariant over the whole surface of every room.
    for (pp::RoomId id : allRooms) {
        pp::Room room(id);
        int bad = 0;
        for (int y = 0; y < 320; y += 11) {
            for (int x = 0; x < 480; x += 11) {
                const pp::Point p = room.nearestWalkable(x, y);
                if (!validTile(room, p)) ++bad;
            }
        }
        CHECK(bad == 0);
    }
}

// A1.2: D6 - reconnecting must absorb the offline intents before the server
// snapshot becomes authoritative again. Syncing first showed the pre-action
// needs (the visible jump) and then step-jumped once per drained action.
void testReconnectQueue(const std::string& dir) {
    const std::string base = dir + "/reconnect";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);

    // 1 + 2 + 3 + 4: one offline action keeps its effect, is applied exactly
    // once, and the pet does not jump on reconnect.
    {
        pp::World w("rc_basic", base);
        CHECK(w.online());
        w.toggleOnline();
        CHECK(!w.online());

        const pp::Needs before = w.pet().needs();
        w.tap(w.pet().position().x, w.pet().position().y);  // cuddle
        CHECK(w.queueSize() == 1);
        const pp::Needs offline = w.pet().needs();
        CHECK_NEAR(offline.fun, before.fun + 8.0f, 0.001f);
        CHECK_NEAR(offline.affection, 100.0f, 0.001f);  // 76 + 32 clamps
        CHECK(w.server().seq() == 0);  // the server has not seen it yet

        w.toggleOnline();
        CHECK(w.online());
        CHECK(w.queueSize() == 0);
        CHECK(w.server().seq() == 1);  // exactly one application
        CHECK(w.server().eventCount() == 1);
        for (int i = 0; i < 5; ++i)
            CHECK_NEAR(w.pet().needs()[i], offline[i], 0.0001f);  // no jump
        CHECK_NEAR(w.server().needs().fun, offline.fun, 0.001f);
        CHECK_NEAR(w.server().needs().affection, 100.0f, 0.001f);
    }

    // 5: reconnecting with an empty queue is a no-op.
    {
        pp::World w("rc_empty", base);
        w.toggleOnline();
        const pp::Needs before = w.pet().needs();
        const int seq = w.server().seq();
        w.toggleOnline();
        CHECK(w.online());
        CHECK(w.queueSize() == 0);
        CHECK(w.server().seq() == seq);
        for (int i = 0; i < 5; ++i)
            CHECK_NEAR(w.pet().needs()[i], before[i], 0.0001f);
    }

    // 6 + 9: several pending actions drain in order, and repeated reconnects do
    // not duplicate them or move the needs again.
    {
        pp::World w("rc_multi", base);
        w.toggleOnline();
        const pp::Needs before = w.pet().needs();
        for (int i = 0; i < 3; ++i)
            w.tap(w.pet().position().x, w.pet().position().y);
        CHECK(w.queueSize() == 3);
        const pp::Needs offline = w.pet().needs();
        CHECK_NEAR(offline.fun, before.fun + 24.0f, 0.001f);  // 70 + 8*3
        CHECK_NEAR(offline.affection, 100.0f, 0.001f);

        w.toggleOnline();
        CHECK(w.queueSize() == 0);
        CHECK(w.server().seq() == 3);
        CHECK(w.server().eventCount() == 3);
        for (int i = 0; i < 5; ++i)
            CHECK_NEAR(w.pet().needs()[i], offline[i], 0.0001f);
        CHECK_NEAR(w.server().needs().fun, offline.fun, 0.001f);

        w.toggleOnline();  // offline
        w.toggleOnline();  // online again, queue already empty
        CHECK(w.server().seq() == 3);
        for (int i = 0; i < 5; ++i)
            CHECK_NEAR(w.pet().needs()[i], offline[i], 0.0001f);
    }

    // 7: both bounds survive reconnects.
    {
        pp::World low("rc_low", base);
        for (int i = 0; i < 3; ++i) low.debugWeakenPet();
        CHECK_NEAR(low.pet().needs().hunger, pp::kNeedMin, 0.001f);
        low.toggleOnline();
        low.tap(low.pet().position().x, low.pet().position().y);  // cuddle
        low.toggleOnline();
        for (int i = 0; i < 5; ++i) {
            CHECK(low.pet().needs()[i] >= pp::kNeedMin - 0.001f);
            CHECK(low.pet().needs()[i] <= pp::kNeedMax + 0.001f);
            CHECK_NEAR(low.pet().needs()[i], low.server().needs()[i], 0.001f);
        }

        pp::World high("rc_high", base);
        high.toggleOnline();
        for (int i = 0; i < 6; ++i)
            high.tap(high.pet().position().x, high.pet().position().y);
        high.toggleOnline();
        CHECK_NEAR(high.server().needs().fun, pp::kNeedMax, 0.001f);
        CHECK_NEAR(high.server().needs().affection, pp::kNeedMax, 0.001f);
        for (int i = 0; i < 5; ++i) {
            CHECK(high.pet().needs()[i] >= pp::kNeedMin - 0.001f);
            CHECK(high.pet().needs()[i] <= pp::kNeedMax + 0.001f);
            CHECK_NEAR(high.pet().needs()[i], high.server().needs()[i], 0.001f);
        }
    }

    // 8: sleeping through the offline period keeps both sides coherent.
    {
        pp::World w("rc_sleep", base);
        w.toggleOnline();
        for (int i = 0; i < 3; ++i) w.debugWeakenPet();
        for (int i = 0; i < 120; ++i) w.update(1.0f / 30.0f);
        CHECK(w.pet().state() == pp::PetState::Sleeping);
        CHECK(w.pet().needs().energy > pp::kNeedMin);
        CHECK(w.queueSize() == 0);
        const pp::Needs offline = w.pet().needs();
        w.toggleOnline();
        for (int i = 0; i < 5; ++i)
            CHECK_NEAR(w.pet().needs()[i], offline[i], 0.001f);
        CHECK(w.pet().needs().energy > pp::kNeedMin);
    }

    // 10: normal operation continues after the reconnect; online actions go
    // straight to the server and the pet stays coherent.
    {
        pp::World w("rc_after", base);
        const int seq = w.server().seq();
        w.tap(w.pet().position().x, w.pet().position().y);
        CHECK(w.queueSize() == 0);
        CHECK(w.server().seq() == seq + 1);
        for (int i = 0; i < 5; ++i)
            CHECK_NEAR(w.pet().needs()[i], w.server().needs()[i], 0.001f);
    }

    // Remote sync failures: a bad request is rejected without mutating state,
    // and an id replay is idempotent (this is what makes queue retries safe).
    {
        pp::LocalServer s;
        const pp::Needs before = s.needs();
        const int seq = s.seq();
        const pp::ActResult bad = s.act("", "feed");
        CHECK(!bad.ok);
        CHECK(bad.code == "bad_request");
        CHECK(s.seq() == seq);
        for (int i = 0; i < 5; ++i)
            CHECK_NEAR(s.needs()[i], before[i], 0.001f);

        const pp::ActResult first = s.act("rc-idem", "feed");
        CHECK(first.ok);
        CHECK(s.seq() == seq + 1);
        const float fed = s.needs().hunger;
        const pp::ActResult replay = s.act("rc-idem", "feed");
        CHECK(replay.ok);
        CHECK(replay.seq == first.seq);
        CHECK(s.seq() == seq + 1);
        CHECK_NEAR(s.needs().hunger, fed, 0.001f);
    }

    std::filesystem::remove_all(base, ec);
}

// A1.3 (P1): advanceNeeds() is the single implementation of the per-frame rule.
// LocalServer::tick (online authority + offline shadow) and the offline World
// path both call it, so the two mirrored states cannot drift.
void writeSleepSave(const std::string& dir, const std::string& profile, float energy,
                    float other) {
    std::ofstream out(dir + "/" + profile + ".sav");
    out << "seq=4\nevents=4\nroom=living\n";
    out << "hunger=" << other << "\nenergy=" << energy << "\nhygiene=" << other
        << "\nfun=" << other << "\naffection=" << other << "\nsaved_at=0\n";
}

void testNeedsAdvanceCentralised() {
    // 1: the helper is exactly decayNeeds() + applySleepRecovery() in that order.
    {
        pp::Needs a;
        a.hunger = 40.0f;
        a.energy = 20.0f;
        a.hygiene = 30.0f;
        a.fun = 50.0f;
        a.affection = 60.0f;
        pp::Needs b = a;
        pp::advanceNeeds(a, 1.0f, true);
        pp::decayNeeds(b, 1.0f);
        pp::applySleepRecovery(b, 1.0f);
        for (int i = 0; i < 5; ++i) CHECK_NEAR(a[i], b[i], 1e-6f);
        CHECK_NEAR(a.energy, 21.065f, 0.001f);  // +1.1 recovery -0.035 decay

        pp::Needs c;
        c.energy = 22.0f;
        pp::Needs d = c;
        pp::advanceNeeds(c, 2.0f, false);
        pp::decayNeeds(d, 2.0f);
        for (int i = 0; i < 5; ++i) CHECK_NEAR(c[i], d[i], 1e-6f);
        CHECK_NEAR(c.energy, 22.0f - 0.07f, 0.001f);
    }

    // 2: dt <= 0 is a no-op, like the underlying functions.
    {
        pp::Needs n;
        n.hunger = 50.0f;
        n.energy = 50.0f;
        const pp::Needs before = n;
        pp::advanceNeeds(n, 0.0f, true);
        pp::advanceNeeds(n, -1.0f, true);
        for (int i = 0; i < 5; ++i) CHECK_NEAR(n[i], before[i], 1e-6f);
    }
}

void testSleepParity(const std::string& dir) {
    const std::string base = dir + "/sleepparity";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);
    writeSleepSave(base, "par_on", pp::kNeedMin, 60.0f);
    writeSleepSave(base, "par_off", pp::kNeedMin, 60.0f);

    pp::World on("par_on", base);
    pp::World off("par_off", base);
    off.toggleOnline();
    CHECK(on.online());
    CHECK(!off.online());
    for (int i = 0; i < 5; ++i)
        CHECK_NEAR(on.pet().needs()[i], off.pet().needs()[i], 1e-6f);

    int sleepingSamples = 0;
    for (int s = 1; s <= 80; ++s) {
        for (int f = 0; f < 30; ++f) {
            on.update(1.0f / 30.0f);
            off.update(1.0f / 30.0f);
        }
        for (int i = 0; i < 5; ++i)
            CHECK_NEAR(on.pet().needs()[i], off.pet().needs()[i], 1e-4f);
        CHECK(on.pet().state() == off.pet().state());
        if (on.pet().state() == pp::PetState::Sleeping) {
            ++sleepingSamples;
            // With no pending offline action, the shadow and the pet mirror the
            // same advance rule and must stay equal.
            if (off.queueSize() == 0)
                CHECK_NEAR(off.pet().needs().energy, off.server().needs().energy, 1e-4f);
        }
    }
    CHECK(sleepingSamples > 0);
    std::filesystem::remove_all(base, ec);
}

// A1.3 (P2): full offline sleep/wake cycle. The pet enters sleep at the floor,
// recovers energy progressively, keeps decaying the other four needs, wakes on
// kSleepWakeEnergy (not on the old 30 s timer) and does not bounce back.
void testOfflineSleepCycle(const std::string& dir) {
    const std::string base = dir + "/sleepcycle";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);
    writeSleepSave(base, "cyc_off", pp::kNeedMin, 60.0f);

    pp::World w("cyc_off", base);
    w.toggleOnline();
    CHECK(!w.online());

    w.update(1.0f / 30.0f);
    CHECK(w.pet().state() == pp::PetState::Sleeping);
    CHECK_NEAR(w.pet().needs().energy, pp::kNeedMin, 1e-3f);  // entry frame: no recovery

    for (int f = 0; f < 299; ++f) w.update(1.0f / 30.0f);  // t = 10 s
    CHECK(w.pet().state() == pp::PetState::Sleeping);
    CHECK_NEAR(w.pet().needs().energy, 25.6145f, 0.02f);  // 15 + 1.065 * 9.9667
    CHECK_NEAR(w.pet().needs().hunger, 59.50f, 0.02f);
    CHECK_NEAR(w.pet().needs().hygiene, 59.80f, 0.02f);
    CHECK_NEAR(w.pet().needs().fun, 59.55f, 0.02f);
    CHECK_NEAR(w.pet().needs().affection, 59.70f, 0.02f);

    int frames = 300;
    bool woke = false;
    float wakeEnergy = 0.0f;
    for (int f = 0; f < 2200 && !woke; ++f) {
        w.update(1.0f / 30.0f);
        ++frames;
        if (w.pet().state() == pp::PetState::Idle) {
            woke = true;
            wakeEnergy = w.pet().needs().energy;
        }
    }
    const float slept = static_cast<float>(frames) / 30.0f;
    CHECK(woke);
    CHECK(frames >= 2270 && frames <= 2300);  // ~76.1 s, not 30 s
    CHECK(wakeEnergy >= pp::kSleepWakeEnergy - 0.001f);
    CHECK(wakeEnergy <= pp::kSleepWakeEnergy + 0.2f);
    CHECK_NEAR(w.pet().needs().hunger, 60.0f - 0.050f * slept, 0.05f);
    CHECK_NEAR(w.pet().needs().hygiene, 60.0f - 0.020f * slept, 0.05f);
    CHECK_NEAR(w.pet().needs().fun, 60.0f - 0.045f * slept, 0.05f);
    CHECK_NEAR(w.pet().needs().affection, 60.0f - 0.030f * slept, 0.05f);

    // No immediate re-sleep while the energy is still high.
    for (int f = 0; f < 10; ++f) w.update(1.0f / 30.0f);
    CHECK(w.pet().state() != pp::PetState::Sleeping);

    // With no pending action the offline shadow and the pet must agree.
    CHECK(w.queueSize() == 0);
    for (int i = 0; i < 5; ++i)
        CHECK_NEAR(w.pet().needs()[i], w.server().needs()[i], 1e-4f);
    for (int i = 0; i < 5; ++i) {
        CHECK(w.pet().needs()[i] >= pp::kNeedMin - 1e-4f);
        CHECK(w.pet().needs()[i] <= pp::kNeedMax + 1e-4f);
    }
    std::filesystem::remove_all(base, ec);
}

// A1.3 (P2): the wake condition is the energy threshold, and it behaves the
// same when the server mirrors the recovery and when the client advances it
// itself (offline).
void testSleepWakeByEnergy() {
    pp::Room room(pp::RoomId::Living);
    pp::Needs base;
    base.hunger = base.hygiene = base.fun = base.affection = 60.0f;
    base.energy = 95.0f;

    const auto run = [&room, &base](bool mirrored, int& outFrames, float& outEnergy) {
        pp::Pet pet;
        pet.setNeeds(base);
        pet.sleepNow(pp::kSleepSafetyCap);
        pp::LocalServer server;
        server.setNeeds(base);
        pp::Needs local = base;
        int frames = 0;
        while (pet.state() == pp::PetState::Sleeping && frames < 120) {
            if (mirrored) {
                server.tick(1.0f / 30.0f, true);
                pet.setNeeds(server.needs());
            } else {
                pp::advanceNeeds(local, 1.0f / 30.0f, true);
                pet.setNeeds(local);
            }
            pet.update(1.0f / 30.0f, room);
            ++frames;
        }
        outFrames = frames;
        outEnergy = pet.needs().energy;
    };

    int mirroredFrames = 0, localFrames = 0;
    float mirroredEnergy = 0.0f, localEnergy = 0.0f;
    run(true, mirroredFrames, mirroredEnergy);
    run(false, localFrames, localEnergy);

    CHECK(mirroredFrames >= 27 && mirroredFrames <= 31);  // ~0.94 s from 95
    CHECK(mirroredEnergy >= pp::kSleepWakeEnergy - 0.001f);
    CHECK(mirroredEnergy <= pp::kSleepWakeEnergy + 0.2f);
    CHECK(localFrames == mirroredFrames);
    CHECK_NEAR(localEnergy, mirroredEnergy, 1e-4f);
}

// A1.3 (P2): fallback when the safety cap expires before kSleepWakeEnergy. The
// pet wakes with the energy it has, and the cooldown stops an immediate
// sleep/wake ping-pong even though it is still at the floor.
void testSleepSafetyFallback() {
    pp::Room room(pp::RoomId::Living);
    pp::Pet pet;
    pp::Needs n;
    n.hunger = n.hygiene = n.fun = n.affection = 60.0f;
    n.energy = pp::kNeedMin;
    pet.setNeeds(n);
    pet.sleepNow(pp::kSleepSafetyCap);

    const int capFrames = static_cast<int>(pp::kSleepSafetyCap * 30.0f);
    int frames = 0;
    while (pet.state() == pp::PetState::Sleeping && frames < capFrames + 60) {
        // Deliberately no needs advance: simulates a stalled recovery, so the
        // energy threshold can never be reached.
        pet.update(1.0f / 30.0f, room);
        ++frames;
    }
    CHECK(pet.state() != pp::PetState::Sleeping);
    CHECK(frames >= capFrames - 2 && frames <= capFrames + 2);  // safety cap fired
    CHECK_NEAR(pet.needs().energy, pp::kNeedMin, 1e-3f);

    // Cooldown: the very next frame would normally re-enter sleep (energy is at
    // the floor), but it must stay awake.
    pet.update(1.0f / 30.0f, room);
    CHECK(pet.state() != pp::PetState::Sleeping);

    // During the whole cooldown the sleeping state must not come back.
    for (int f = 0; f < 260; ++f) {  // ~8.7 s
        pet.update(1.0f / 30.0f, room);
        CHECK(pet.state() != pp::PetState::Sleeping);
    }
    for (int i = 0; i < 5; ++i) CHECK(pet.needs()[i] >= pp::kNeedMin - 1e-4f);
}

// A1.3 (P3): direct interaction wakes the sleeping pet and the effect is
// applied exactly once, in both tap and long-press paths.
void testTapWakesSleepingPet(const std::string& dir) {
    const std::string base = dir + "/tapwake";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);

    for (int path = 0; path < 2; ++path) {
        const std::string profile = path == 0 ? "tapwake_a" : "tapwake_b";
        writeSleepSave(base, profile, pp::kNeedMin, 60.0f);
        pp::World w(profile, base);
        w.toggleOnline();
        w.update(1.0f / 30.0f);
        CHECK(w.pet().state() == pp::PetState::Sleeping);

        const float fun0 = w.pet().needs().fun;
        const float aff0 = w.pet().needs().affection;
        const int seq0 = w.server().seq();
        const int events0 = w.server().eventCount();
        const pp::Point pos = w.pet().position();
        if (path == 0) w.tap(pos.x, pos.y);
        else w.longPress(pos.x, pos.y);

        CHECK(w.pet().state() != pp::PetState::Sleeping);
        CHECK(w.queueSize() == 1);
        CHECK(w.server().seq() == seq0);  // offline: not sent yet
        CHECK_NEAR(w.pet().needs().fun, fun0 + 8.0f, 1e-3f);
        CHECK_NEAR(w.pet().needs().affection, aff0 + 32.0f, 1e-3f);

        // Exactly once: further frames and the reconnect do not apply it again.
        for (int f = 0; f < 5; ++f) w.update(1.0f / 30.0f);
        CHECK(w.pet().state() != pp::PetState::Sleeping);  // cooldown blocks re-entry
        CHECK(w.queueSize() == 1);
        CHECK_NEAR(w.pet().needs().fun, fun0 + 8.0f, 0.01f);

        w.toggleOnline();
        CHECK(w.queueSize() == 0);
        CHECK(w.server().seq() == seq0 + 1);
        CHECK(w.server().eventCount() == events0 + 1);
        CHECK_NEAR(w.server().needs().fun, fun0 + 8.0f, 0.01f);
        CHECK_NEAR(w.server().needs().affection, aff0 + 32.0f, 0.01f);
    }

    std::filesystem::remove_all(base, ec);
}

// A1.3 (P2): reconnect while asleep must not wake the pet, must not jump the
// needs, and must preserve the sleep timeline up to the energy threshold.
void testReconnectDuringSleep(const std::string& dir) {
    const std::string base = dir + "/rcsleep";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);
    writeSleepSave(base, "rcsleep", pp::kNeedMin, 60.0f);

    pp::World w("rcsleep", base);
    w.toggleOnline();
    CHECK(!w.online());

    // Queue a cuddle while still awake at the floor (tapping a sleeper now wakes
    // it, which is the P3 behaviour, so the queue is filled before sleeping).
    const float fun0 = w.pet().needs().fun;
    const float aff0 = w.pet().needs().affection;
    w.tap(w.pet().position().x, w.pet().position().y);
    CHECK(w.queueSize() == 1);
    CHECK_NEAR(w.pet().needs().fun, fun0 + 8.0f, 1e-3f);
    CHECK_NEAR(w.pet().needs().affection, aff0 + 32.0f, 1e-3f);

    w.update(1.0f / 30.0f);
    CHECK(w.pet().state() == pp::PetState::Sleeping);
    for (int f = 0; f < 299; ++f) w.update(1.0f / 30.0f);  // 10 s asleep
    CHECK(w.pet().state() == pp::PetState::Sleeping);

    const pp::Needs offline = w.pet().needs();
    const int seq0 = w.server().seq();
    const int events0 = w.server().eventCount();
    w.toggleOnline();
    CHECK(w.online());
    CHECK(w.queueSize() == 0);
    CHECK(w.server().seq() == seq0 + 1);
    CHECK(w.server().eventCount() == events0 + 1);
    CHECK(w.pet().state() == pp::PetState::Sleeping);  // reconnect does not wake
    // No jump: the drain reproduces the queued effect. The remaining difference
    // is float32 rounding only, because the pet adds the effect before 10 s of
    // decay and the server after (different magnitudes in the same sum), so the
    // tolerance is 1e-2 instead of the exact-equality 1e-4. Nothing semantic
    // may differ beyond that.
    for (int i = 0; i < 5; ++i) CHECK_NEAR(w.pet().needs()[i], offline[i], 1e-2f);
    CHECK_NEAR(w.server().needs().fun, offline.fun, 1e-2f);
    CHECK_NEAR(w.server().needs().affection, offline.affection, 1e-2f);

    // Online the wake still happens at the energy threshold, not at 30 s.
    int frames = 300;
    while (w.pet().state() == pp::PetState::Sleeping && frames < 2400) {
        w.update(1.0f / 30.0f);
        ++frames;
    }
    CHECK(w.pet().state() != pp::PetState::Sleeping);
    CHECK(frames >= 2270 && frames <= 2300);
    CHECK(w.pet().needs().energy >= pp::kSleepWakeEnergy - 0.001f);

    std::filesystem::remove_all(base, ec);
}

// A1.3 (P2): repeated online/offline toggles mid-sleep must not duplicate
// recovery, reset the sleep timer or move the needs.
void testRepeatedReconnectWhileAsleep(const std::string& dir) {
    const std::string base = dir + "/rcsleep2";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);
    writeSleepSave(base, "rcsleep2", pp::kNeedMin, 60.0f);

    pp::World w("rcsleep2", base);
    w.toggleOnline();
    w.update(1.0f / 30.0f);
    CHECK(w.pet().state() == pp::PetState::Sleeping);
    for (int f = 0; f < 149; ++f) w.update(1.0f / 30.0f);  // 5 s

    const int seq0 = w.server().seq();
    for (int cycle = 0; cycle < 3; ++cycle) {
        const pp::Needs before = w.pet().needs();
        w.toggleOnline();  // online
        CHECK(w.pet().state() == pp::PetState::Sleeping);
        for (int i = 0; i < 5; ++i)
            CHECK_NEAR(w.pet().needs()[i], before[i], 1e-4f);  // no jump at sync
        for (int f = 0; f < 60; ++f) w.update(1.0f / 30.0f);   // 2 s online
        w.toggleOnline();  // offline
        CHECK(w.pet().state() == pp::PetState::Sleeping);
        for (int f = 0; f < 60; ++f) w.update(1.0f / 30.0f);   // 2 s offline
    }
    CHECK(w.pet().state() == pp::PetState::Sleeping);  // ~17 s of a ~76 s sleep
    CHECK(w.server().seq() == seq0);                   // no actions, no duplicates
    CHECK(w.server().eventCount() == 0 || w.server().eventCount() == seq0);
    for (int i = 0; i < 5; ++i) {
        CHECK(w.pet().needs()[i] >= pp::kNeedMin - 1e-4f);
        CHECK(w.pet().needs()[i] <= pp::kNeedMax + 1e-4f);
    }

    // The sleep continues and still wakes on energy, not on a reset timer.
    int frames = 150 + 6 * 60;
    while (w.pet().state() == pp::PetState::Sleeping && frames < 2400) {
        w.update(1.0f / 30.0f);
        ++frames;
    }
    CHECK(w.pet().state() != pp::PetState::Sleeping);
    CHECK(w.pet().needs().energy >= pp::kSleepWakeEnergy - 0.001f);

    std::filesystem::remove_all(base, ec);
}

// A1.3: offline replay conservation. The queued action is applied exactly once
// on reconnect, the pet does not jump and the server converges to the pet.
void testOfflineReplayConservation(const std::string& dir) {
    const std::string base = dir + "/replaycons";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);
    writeSleepSave(base, "replaycons", pp::kNeedMin, 60.0f);

    pp::World w("replaycons", base);
    w.toggleOnline();
    w.tap(w.pet().position().x, w.pet().position().y);  // queue one cuddle
    CHECK(w.queueSize() == 1);
    w.update(1.0f / 30.0f);
    CHECK(w.pet().state() == pp::PetState::Sleeping);
    for (int f = 0; f < 299; ++f) w.update(1.0f / 30.0f);

    const pp::Needs predicted = w.pet().needs();
    const int seq0 = w.server().seq();
    const int events0 = w.server().eventCount();

    w.toggleOnline();
    CHECK(w.queueSize() == 0);
    CHECK(w.server().seq() == seq0 + 1);
    CHECK(w.server().eventCount() == events0 + 1);
    // Same float32 rounding allowance as testReconnectDuringSleep: the effect
    // is replayed at drain time on a different magnitude path.
    for (int i = 0; i < 5; ++i) {
        CHECK_NEAR(w.pet().needs()[i], predicted[i], 1e-2f);      // no jump
        CHECK_NEAR(w.server().needs()[i], predicted[i], 1e-2f);   // converged
    }

    // A second reconnect does not replay it again.
    w.toggleOnline();  // offline
    w.toggleOnline();  // online
    CHECK(w.server().seq() == seq0 + 1);
    CHECK(w.server().eventCount() == events0 + 1);
    for (int i = 0; i < 5; ++i) CHECK_NEAR(w.pet().needs()[i], predicted[i], 1e-2f);

    std::filesystem::remove_all(base, ec);
}

// A1.3 (P2): entry boundary and the bounds invariant around the sleep states.
void testSleepEntryBoundary() {
    pp::Room room(pp::RoomId::Living);

    // 1: exactly at the floor enters sleep.
    {
        pp::Pet pet;
        pp::Needs n;
        n.hunger = n.hygiene = n.fun = n.affection = 60.0f;
        n.energy = pp::kNeedMin;
        pet.setNeeds(n);
        pet.placeAt({240, 220});
        pet.update(1.0f / 30.0f, room);
        CHECK(pet.state() == pp::PetState::Sleeping);
    }

    // 2: just above the floor does not.
    {
        pp::Pet pet;
        pp::Needs n;
        n.hunger = n.hygiene = n.fun = n.affection = 60.0f;
        n.energy = pp::kNeedMin + 0.01f;
        pet.setNeeds(n);
        pet.placeAt({240, 220});
        pet.update(1.0f / 30.0f, room);
        CHECK(pet.state() != pp::PetState::Sleeping);
    }

    // 3: at/above the wake threshold the pet never stays asleep.
    for (float e : {pp::kSleepWakeEnergy, pp::kNeedMax}) {
        pp::Pet pet;
        pp::Needs n;
        n.hunger = n.hygiene = n.fun = n.affection = 60.0f;
        n.energy = e;
        pet.setNeeds(n);
        pet.placeAt({240, 220});
        pet.sleepNow(pp::kSleepSafetyCap);
        pet.update(1.0f / 30.0f, room);
        CHECK(pet.state() != pp::PetState::Sleeping);
        CHECK(pet.needs().energy <= pp::kNeedMax + 1e-4f);
    }

    // 4: a long sleep never leaves the bounds.
    {
        pp::Pet pet;
        pp::Needs n;
        n.hunger = n.hygiene = n.fun = n.affection = pp::kNeedMax;
        n.energy = pp::kNeedMin;
        pet.setNeeds(n);
        pet.placeAt({240, 220});
        pp::Needs local = n;
        for (int f = 0; f < 2400; ++f) {
            pp::advanceNeeds(local, 1.0f / 30.0f,
                             pet.state() == pp::PetState::Sleeping);
            pet.setNeeds(local);
            pet.update(1.0f / 30.0f, room);
            // Sample the bounds invariant once per simulated second instead of
            // every frame: the arithmetic is identical, this just keeps the
            // check count proportional to the interesting boundaries.
            if (f % 30 != 29) continue;
            for (int i = 0; i < 5; ++i) {
                CHECK(pet.needs()[i] >= pp::kNeedMin - 1e-4f);
                CHECK(pet.needs()[i] <= pp::kNeedMax + 1e-4f);
            }
        }
        for (int i = 0; i < 5; ++i) {
            CHECK(pet.needs()[i] >= pp::kNeedMin - 1e-4f);
            CHECK(pet.needs()[i] <= pp::kNeedMax + 1e-4f);
        }
    }
}

// A1.4 (Codex review, test 1): the sleep cooldown boundary is exact. A pet
// woken at the energy floor cannot sleep again until the 10 s cooldown has
// fully elapsed, and it does sleep again on the very first frame where the
// cooldown is over and the energy is still at the floor.
void testSleepCooldownBoundary() {
    // Garden has no "sleep" furniture, so even if the FSM wandered it could not
    // end the scenario with the +42 sleep action. The pet is kept idle anyway
    // (see cancel() below) to make the boundary frame deterministic.
    pp::Room room(pp::RoomId::Garden);
    pp::Pet pet;
    pp::Needs n;
    n.hunger = n.hygiene = n.fun = n.affection = 60.0f;
    n.energy = pp::kNeedMin;
    pet.setNeeds(n);
    pet.placeAt({240, 220});
    pet.sleepNow(pp::kSleepSafetyCap);
    CHECK(pet.state() == pp::PetState::Sleeping);

    // Awaken through the same API the touch interaction uses. Waking must not
    // touch the needs: the energy stays at the floor.
    pet.wake();
    CHECK(pet.state() == pp::PetState::Idle);
    CHECK_NEAR(pet.needs().energy, pp::kNeedMin, 1e-6f);

    const float dt = 1.0f / 30.0f;
    pp::Needs local = pet.needs();

    // 299 frames = 9.9667 s of the 10 s cooldown: never allowed back to sleep.
    // cancel() keeps the FSM idle so the only variable under test is the
    // cooldown, not wherever an autonomous wander happens to be by then.
    for (int f = 1; f < 300; ++f) {
        pet.cancel();
        pp::advanceNeeds(local, dt, false);  // awake: decay only
        pet.setNeeds(local);
        pet.update(dt, room);
        CHECK(pet.state() != pp::PetState::Sleeping);
        if (f == 1 || f == 150 || f == 299)
            CHECK_NEAR(pet.needs().energy, pp::kNeedMin, 1e-4f);
    }
    // Frame 299: the last frame before the boundary.
    CHECK(pet.state() == pp::PetState::Idle);
    CHECK_NEAR(pet.needs().energy, pp::kNeedMin, 1e-4f);

    // Frame 300 = exactly 10.0 s: the cooldown has expired and the energy is
    // still at the floor, so the pet must enter sleep again on this frame.
    pet.cancel();
    pp::advanceNeeds(local, dt, false);
    pet.setNeeds(local);
    pet.update(dt, room);
    CHECK(pet.state() == pp::PetState::Sleeping);
    CHECK_NEAR(pet.needs().energy, pp::kNeedMin, 1e-4f);

    // And it really is asleep: from the next frame the energy recovers.
    for (int f = 0; f < 5; ++f) {
        pp::advanceNeeds(local, dt, true);
        pet.setNeeds(local);
        pet.update(dt, room);
    }
    CHECK(pet.state() == pp::PetState::Sleeping);
    CHECK(pet.needs().energy > pp::kNeedMin + 0.1f);
    for (int i = 0; i < 5; ++i) {
        CHECK(pet.needs()[i] >= pp::kNeedMin - 1e-4f);
        CHECK(pet.needs()[i] <= pp::kNeedMax + 1e-4f);
    }
}

// A1.4 (Codex review, test 2): a direct tap wakes the pet without touching its
// energy; the frame after the wake applies normal decay only (no sleep
// recovery); the cuddle lands exactly once, and reconnect/replay never applies
// it a second time.
void testDirectInteractionPreservesEnergy(const std::string& dir) {
    const std::string base = dir + "/tapenergy";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);
    writeSleepSave(base, "tapenergy", pp::kNeedMin, 60.0f);

    pp::World w("tapenergy", base);
    w.toggleOnline();
    CHECK(!w.online());

    const float dt = 1.0f / 30.0f;
    w.update(dt);
    CHECK(w.pet().state() == pp::PetState::Sleeping);
    CHECK_NEAR(w.pet().needs().energy, pp::kNeedMin, 1e-3f);

    // 5 s of sleep: energy has recovered progressively, so a reset to the floor
    // by the tap would be visible.
    for (int f = 0; f < 149; ++f) w.update(dt);
    CHECK(w.pet().state() == pp::PetState::Sleeping);
    const pp::Needs before = w.pet().needs();
    CHECK(before.energy > pp::kNeedMin + 4.0f);  // ~20.3, not the floor

    const int seq0 = w.server().seq();
    const int events0 = w.server().eventCount();
    const pp::Point pos = w.pet().position();
    w.tap(pos.x, pos.y);

    // The interaction itself: awake, energy untouched, cuddle applied once.
    CHECK(w.pet().state() != pp::PetState::Sleeping);
    CHECK_NEAR(w.pet().needs().energy, before.energy, 1e-6f);
    CHECK_NEAR(w.pet().needs().fun, before.fun + 8.0f, 1e-4f);
    CHECK_NEAR(w.pet().needs().affection, before.affection + 32.0f, 1e-4f);
    CHECK(w.queueSize() == 1);
    CHECK(w.server().seq() == seq0);  // offline: nothing sent yet

    // One awake frame: only normal decay. No sleep recovery (the pet is awake),
    // and no second cuddle (that would be +8/+32, not a decay-sized step).
    w.update(dt);
    CHECK_NEAR(w.pet().needs().energy, before.energy - 0.035f * dt, 1e-4f);
    CHECK(w.pet().needs().energy < before.energy);  // no recovery while awake
    CHECK_NEAR(w.pet().needs().fun, before.fun + 8.0f - 0.045f * dt, 1e-4f);
    CHECK_NEAR(w.pet().needs().affection, before.affection + 32.0f - 0.030f * dt, 1e-4f);
    CHECK(w.queueSize() == 1);

    // Reconnect: the queued cuddle is applied to the server exactly once. The
    // pet mirrors the server, so it matches its own prediction up to the
    // documented float32 replay rounding, with no extra +8/+32.
    const pp::Needs predicted = w.pet().needs();
    w.toggleOnline();
    CHECK(w.online());
    CHECK(w.queueSize() == 0);
    CHECK(w.server().seq() == seq0 + 1);
    CHECK(w.server().eventCount() == events0 + 1);
    CHECK(w.pet().state() != pp::PetState::Sleeping);
    for (int i = 0; i < 5; ++i) CHECK_NEAR(w.pet().needs()[i], predicted[i], 1e-2f);
    CHECK_NEAR(w.pet().needs().fun, predicted.fun, 1e-2f);
    CHECK_NEAR(w.pet().needs().affection, predicted.affection, 1e-2f);
    CHECK_NEAR(w.pet().needs().energy, predicted.energy, 1e-2f);

    // A second reconnect must not replay the idempotent action.
    w.toggleOnline();  // offline
    w.toggleOnline();  // online
    CHECK(w.server().seq() == seq0 + 1);
    CHECK(w.server().eventCount() == events0 + 1);
    for (int i = 0; i < 5; ++i) CHECK_NEAR(w.pet().needs()[i], predicted[i], 1e-2f);

    std::filesystem::remove_all(base, ec);
}

// D7: the SPACE shortcut feeds through World::feed(). The effect is the
// existing "feed" rule (hunger +30, hygiene -2, hard bounds enforced), applied
// exactly once, waking a sleeping pet like any direct interaction, and routed
// through queueOrSend so the offline queue and the reconnect replay stay
// exactly-once.
void testFeedShortcut(const std::string& dir) {
    const std::string base = dir + "/feed";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);

    // Explicit-needs save. saved_at=0 disables away-decay, so the values the
    // test reads back are exactly the ones written here.
    auto writeNeeds = [&](const std::string& profile, const pp::Needs& n) {
        std::ofstream out(base + "/" + profile + ".sav");
        out << "seq=0\nevents=0\nroom=living\n";
        out << "hunger=" << n.hunger << "\nenergy=" << n.energy
            << "\nhygiene=" << n.hygiene << "\nfun=" << n.fun
            << "\naffection=" << n.affection << "\nsaved_at=0\n";
    };

    // 1 + 2 + 4: hunger 40 -> 70 exactly, hygiene loses exactly 2, and one call
    // produces exactly one action on the server (online path).
    {
        pp::Needs start;
        start.hunger = 40.0f;
        start.energy = 60.0f;
        start.hygiene = 50.0f;
        start.fun = 60.0f;
        start.affection = 60.0f;
        writeNeeds("plain", start);

        pp::World w("plain", base);
        CHECK_NEAR(w.pet().needs().hunger, 40.0f, 1e-6f);
        CHECK_NEAR(w.pet().needs().hygiene, 50.0f, 1e-6f);

        w.feed();

        CHECK_NEAR(w.pet().needs().hunger, 70.0f, 1e-6f);
        CHECK_NEAR(w.pet().needs().hygiene, 48.0f, 1e-6f);
        CHECK(w.queueSize() == 0);  // online: delivered immediately
        CHECK(w.server().seq() == 1);
        CHECK(w.server().eventCount() == 1);
        CHECK_NEAR(w.server().needs().hunger, 70.0f, 1e-6f);
        CHECK_NEAR(w.server().needs().hygiene, 48.0f, 1e-6f);
        for (int i = 0; i < 5; ++i) {
            CHECK(w.pet().needs()[i] >= pp::kNeedMin - 1e-4f);
            CHECK(w.pet().needs()[i] <= pp::kNeedMax + 1e-4f);
        }
    }

    // 3 + 9: the upper bound clamps and the -2 hygiene side effect can never
    // push a need below kNeedMin.
    {
        pp::Needs start;
        start.hunger = 95.0f;
        start.energy = 60.0f;
        start.hygiene = pp::kNeedMin;
        start.fun = 60.0f;
        start.affection = 60.0f;
        writeNeeds("high", start);

        pp::World w("high", base);
        w.feed();

        CHECK_NEAR(w.pet().needs().hunger, pp::kNeedMax, 1e-6f);
        CHECK_NEAR(w.pet().needs().hygiene, pp::kNeedMin, 1e-6f);
        CHECK_NEAR(w.server().needs().hunger, pp::kNeedMax, 1e-6f);
        CHECK_NEAR(w.server().needs().hygiene, pp::kNeedMin, 1e-6f);
    }

    // 4: feeding a sleeping pet wakes it and applies the effect once, matching
    // the direct-interaction rule already used by tap/longPress (A1.3).
    {
        pp::World w("sleepy", base);
        for (int i = 0; i < 3; ++i) w.debugWeakenPet();
        const float dt = 1.0f / 30.0f;
        for (int f = 0; f < 120; ++f) w.update(dt);
        CHECK(w.pet().state() == pp::PetState::Sleeping);

        const float hunger = w.pet().needs().hunger;    // kNeedMin
        const float hygiene = w.pet().needs().hygiene;  // kNeedMin
        const int seq0 = w.server().seq();

        w.feed();

        CHECK(w.pet().state() != pp::PetState::Sleeping);
        CHECK_NEAR(w.pet().needs().hunger, hunger + 30.0f, 1e-4f);
        CHECK_NEAR(w.pet().needs().hygiene, hygiene, 1e-4f);  // floor holds
        CHECK(w.server().seq() == seq0 + 1);
    }

    // 5 + 6 + 7 + 8: offline feed queues exactly one intent, reconnect applies
    // it exactly once, and a second reconnect does not duplicate the effect.
    {
        pp::Needs start;
        start.hunger = 60.0f;
        start.energy = 60.0f;
        start.hygiene = 60.0f;
        start.fun = 60.0f;
        start.affection = 60.0f;
        writeNeeds("offline", start);

        pp::World w("offline", base);
        w.toggleOnline();
        CHECK(!w.online());
        const int seq0 = w.server().seq();
        const int events0 = w.server().eventCount();

        w.feed();

        CHECK(w.queueSize() == 1);        // exactly one queued action
        CHECK(w.server().seq() == seq0);  // the server has not seen it yet
        CHECK_NEAR(w.pet().needs().hunger, 90.0f, 1e-6f);
        CHECK_NEAR(w.pet().needs().hygiene, 58.0f, 1e-6f);
        const pp::Needs predicted = w.pet().needs();

        w.toggleOnline();
        CHECK(w.online());
        CHECK(w.queueSize() == 0);
        CHECK(w.server().seq() == seq0 + 1);  // replayed exactly once
        CHECK(w.server().eventCount() == events0 + 1);
        CHECK_NEAR(w.server().needs().hunger, 90.0f, 1e-2f);
        CHECK_NEAR(w.server().needs().hygiene, 58.0f, 1e-2f);
        for (int i = 0; i < 5; ++i)
            CHECK_NEAR(w.pet().needs()[i], predicted[i], 1e-2f);

        w.toggleOnline();  // offline
        w.toggleOnline();  // online again with an already empty queue
        CHECK(w.server().seq() == seq0 + 1);
        CHECK(w.server().eventCount() == events0 + 1);
        CHECK_NEAR(w.server().needs().hunger, 90.0f, 1e-2f);
        for (int i = 0; i < 5; ++i)
            CHECK_NEAR(w.pet().needs()[i], predicted[i], 1e-2f);

        // 9: every need stays inside the hard bounds on both sides.
        for (int i = 0; i < 5; ++i) {
            CHECK(w.pet().needs()[i] >= pp::kNeedMin - 1e-4f);
            CHECK(w.pet().needs()[i] <= pp::kNeedMax + 1e-4f);
            CHECK(w.server().needs()[i] >= pp::kNeedMin - 1e-4f);
            CHECK(w.server().needs()[i] <= pp::kNeedMax + 1e-4f);
        }
    }

    std::filesystem::remove_all(base, ec);
}

// D9: CLI parsing is pure (no SDL) and strict. These tests drive the same
// parser as the simulator and never write outside the test temp directory.
cli::ParseResult parseCli(std::initializer_list<const char*> args) {
    std::vector<std::string> storage;
    storage.reserve(args.size() + 1);
    storage.emplace_back("pocket-pal");
    for (const char* a : args) storage.emplace_back(a);

    std::vector<char*> argv;
    argv.reserve(storage.size());
    for (std::string& s : storage) argv.push_back(const_cast<char*>(s.c_str()));
    return cli::parseArgs(static_cast<int>(argv.size()), argv.data());
}

void testCliParsing(const std::string& dir) {
    // Defaults match the historical simulator behaviour.
    {
        const cli::ParseResult r = parseCli({});
        CHECK(r.ok());
        CHECK(r.error.empty());
        CHECK(!r.help);
        CHECK(r.options.profile == "a");
        CHECK(r.options.saveDir == "save");
        CHECK(r.options.shotDir == "shots");
        CHECK(r.options.shotPath.empty());
        CHECK(r.options.frames == 0);
        CHECK(r.options.scale == 2);
        CHECK(r.options.room == -1);
        CHECK(r.options.tapX == -1);
        CHECK(r.options.tapY == -1);
        CHECK(!r.options.headless);
        CHECK(!r.options.debug);
        CHECK(!r.options.offline);
    }

    // Each option individually.
    {
        auto r = parseCli({"--profile", "b"});
        CHECK(r.ok());
        CHECK(r.options.profile == "b");
        r = parseCli({"--save", "saves2"});
        CHECK(r.ok());
        CHECK(r.options.saveDir == "saves2");
        r = parseCli({"--shots", "shots2"});
        CHECK(r.ok());
        CHECK(r.options.shotDir == "shots2");
        r = parseCli({"--shot", "out.png"});
        CHECK(r.ok());
        CHECK(r.options.shotPath == "out.png");
        CHECK(r.options.headless);  // --shot still implies headless
        r = parseCli({"--frames", "30"});
        CHECK(r.ok());
        CHECK(r.options.frames == 30);
        r = parseCli({"--room", "2"});
        CHECK(r.ok());
        CHECK(r.options.room == 2);
        r = parseCli({"--scale", "3"});
        CHECK(r.ok());
        CHECK(r.options.scale == 3);
        r = parseCli({"--tap", "100,200"});
        CHECK(r.ok());
        CHECK(r.options.tapX == 100);
        CHECK(r.options.tapY == 200);
        r = parseCli({"--headless"});
        CHECK(r.ok());
        CHECK(r.options.headless);
        r = parseCli({"--debug"});
        CHECK(r.ok());
        CHECK(r.options.debug);
        r = parseCli({"--offline"});
        CHECK(r.ok());
        CHECK(r.options.offline);
    }

    // A full valid combination.
    {
        const cli::ParseResult r =
            parseCli({"--profile", "b", "--save", "sv", "--shots", "sh", "--shot", "out.png",
                      "--frames", "30", "--room", "3", "--scale", "4", "--tap", "10,20",
                      "--debug", "--offline"});
        CHECK(r.ok());
        CHECK(r.options.profile == "b");
        CHECK(r.options.saveDir == "sv");
        CHECK(r.options.shotDir == "sh");
        CHECK(r.options.shotPath == "out.png");
        CHECK(r.options.frames == 30);
        CHECK(r.options.room == 3);
        CHECK(r.options.scale == 4);
        CHECK(r.options.tapX == 10);
        CHECK(r.options.tapY == 20);
        CHECK(r.options.headless);
        CHECK(r.options.debug);
        CHECK(r.options.offline);
    }

    // Duplicates are rejected, including repeated flags.
    {
        CHECK(!parseCli({"--profile", "a", "--profile", "b"}).ok());
        CHECK(!parseCli({"--save", "a", "--save", "b"}).ok());
        CHECK(!parseCli({"--shots", "a", "--shots", "b"}).ok());
        CHECK(!parseCli({"--shot", "a.png", "--shot", "b.png"}).ok());
        CHECK(!parseCli({"--frames", "1", "--frames", "2"}).ok());
        CHECK(!parseCli({"--scale", "1", "--scale", "2"}).ok());
        CHECK(!parseCli({"--room", "0", "--room", "1"}).ok());
        CHECK(!parseCli({"--tap", "1,2", "--tap", "3,4"}).ok());
        CHECK(!parseCli({"--headless", "--headless"}).ok());
        CHECK(!parseCli({"--debug", "--debug"}).ok());
        CHECK(!parseCli({"--offline", "--offline"}).ok());

        const cli::ParseResult dup = parseCli({"--room", "0", "--room", "1"});
        CHECK(dup.error.find("duplicate") != std::string::npos);
        CHECK(dup.error.find("--room") != std::string::npos);
        CHECK(parseCli({"--debug", "--debug"}).error.find("duplicate") != std::string::npos);
        CHECK(parseCli({"--offline", "--offline"}).error.find("duplicate") != std::string::npos);
    }

    // Missing values, empty values and options consumed as values.
    {
        const char* const valued[] = {"--profile", "--save", "--shots", "--shot",
                                      "--frames",  "--scale", "--room",  "--tap"};
        for (const char* opt : valued) {
            const cli::ParseResult r = parseCli({opt});
            CHECK(!r.ok());
            CHECK(!r.error.empty());
        }

        CHECK(!parseCli({"--profile", "--room", "1"}).ok());
        CHECK(!parseCli({"--room", "--scale", "2"}).ok());
        CHECK(!parseCli({"--tap", "--debug"}).ok());
        CHECK(!parseCli({"--profile", ""}).ok());
        CHECK(!parseCli({"--save", ""}).ok());
        CHECK(!parseCli({"--shots", ""}).ok());
        CHECK(!parseCli({"--shot", ""}).ok());
    }

    // Unknown options and stray positional arguments.
    {
        const cli::ParseResult r = parseCli({"--bogus"});
        CHECK(!r.ok());
        CHECK(r.error.find("unknown option") != std::string::npos);
        CHECK(r.error.find("--bogus") != std::string::npos);
        CHECK(!parseCli({"-x"}).ok());
        CHECK(!parseCli({"positional"}).ok());
        CHECK(!parseCli({"--"}).ok());
    }

    // Numeric validation: non-numeric values and out-of-range values.
    {
        CHECK(!parseCli({"--frames", "abc"}).ok());
        CHECK(!parseCli({"--frames", "1.5"}).ok());
        CHECK(!parseCli({"--scale", "2x"}).ok());
        CHECK(!parseCli({"--room", "one"}).ok());
        CHECK(!parseCli({"--room", "-1"}).ok());
        CHECK(!parseCli({"--room", "4"}).ok());
        CHECK(!parseCli({"--frames", "0"}).ok());
        CHECK(!parseCli({"--frames", "-10"}).ok());

        CHECK(parseCli({"--room", "0"}).ok());
        CHECK(parseCli({"--room", "3"}).ok());
        CHECK(parseCli({"--frames", "1"}).ok());
    }

    // --scale is bounded so 480*scale and 320*scale can never overflow. The
    // logical resolution is 480x320 and the maximum is 4, i.e. at most
    // 1920x1280. Scale 3 (1440x960) fits a Full HD (1920x1080) desktop; scale 4
    // does not fit it completely but is still valid on larger displays. The SDL
    // simulator is a development tool for TOLOS, whose main hardware is the
    // ESP32-S3.
    {
        CHECK(cli::kMinScale == 1);
        CHECK(cli::kMaxScale == 4);
        CHECK(cli::Options{}.scale == 2);  // default zoom preserved

        for (int s = cli::kMinScale; s <= cli::kMaxScale; ++s) {
            const std::string v = std::to_string(s);
            const cli::ParseResult r = parseCli({"--scale", v.c_str()});
            CHECK(r.ok());
            CHECK(r.options.scale == s);
        }
        CHECK(parseCli({"--scale", "1"}).options.scale == 1);
        CHECK(parseCli({"--scale", "2"}).options.scale == 2);
        CHECK(parseCli({"--scale", "3"}).options.scale == 3);
        CHECK(parseCli({"--scale", "4"}).options.scale == 4);
        CHECK(cli::kScreenWidth * cli::kMaxScale == 1920);
        CHECK(cli::kScreenHeight * cli::kMaxScale == 1280);

        const cli::ParseResult tooBig =
            parseCli({"--scale", "5"});  // kMaxScale + 1
        CHECK(!tooBig.ok());
        CHECK(tooBig.error.find("--scale") != std::string::npos);
        CHECK(tooBig.error.find("between") != std::string::npos);
        CHECK(tooBig.error.find("1 and 4") != std::string::npos);

        CHECK(!parseCli({"--scale", "0"}).ok());
        CHECK(!parseCli({"--scale", "-1"}).ok());
        CHECK(!parseCli({"--scale", "-4"}).ok());
        CHECK(!parseCli({"--scale", "2147483647"}).ok());            // INT_MAX
        CHECK(!parseCli({"--scale", "2147483648"}).ok());            // INT_MAX+1
        CHECK(!parseCli({"--scale", "99999999999999999999"}).ok());  // overflows int
    }

    // --tap must be exactly two integers inside the 480x320 logical screen.
    {
        const cli::ParseResult corner = parseCli({"--tap", "479,319"});
        CHECK(corner.ok());
        CHECK(corner.options.tapX == 479);
        CHECK(corner.options.tapY == 319);
        CHECK(parseCli({"--tap", "0,0"}).ok());

        CHECK(!parseCli({"--tap", "480,319"}).ok());
        CHECK(!parseCli({"--tap", "479,320"}).ok());
        CHECK(!parseCli({"--tap", "-1,0"}).ok());
        CHECK(!parseCli({"--tap", "0,-1"}).ok());
        CHECK(!parseCli({"--tap", "2147483647,0"}).ok());
        CHECK(!parseCli({"--tap", "0,2147483647"}).ok());

        // Range errors name the offending axis and its limit.
        const cli::ParseResult badX = parseCli({"--tap", "480,10"});
        CHECK(badX.error.find("X") != std::string::npos);
        CHECK(badX.error.find("479") != std::string::npos);
        const cli::ParseResult badY = parseCli({"--tap", "10,320"});
        CHECK(badY.error.find("Y") != std::string::npos);
        CHECK(badY.error.find("319") != std::string::npos);

        // Format errors remain distinct from range errors.
        CHECK(!parseCli({"--tap", "100"}).ok());
        CHECK(!parseCli({"--tap", "100,"}).ok());
        CHECK(!parseCli({"--tap", ",200"}).ok());
        CHECK(!parseCli({"--tap", "1,2,3"}).ok());
        CHECK(!parseCli({"--tap", "1, 2"}).ok());
        CHECK(!parseCli({"--tap", "x,y"}).ok());
        CHECK(!parseCli({"--tap", ""}).ok());
    }

    // Help is a request, not an error and not a process exit.
    {
        const cli::ParseResult r = parseCli({"--help"});
        CHECK(r.help);
        CHECK(r.error.empty());
        CHECK(!r.ok());  // not a runnable command line, but not an error either
        const cli::ParseResult h = parseCli({"-h"});
        CHECK(h.help);
        CHECK(h.error.empty());
        CHECK(parseCli({"--profile", "b", "--help"}).help);

        // Documented help policy: a help flag wins over everything after it.
        const cli::ParseResult helpBogus = parseCli({"--help", "--bogus"});
        CHECK(helpBogus.help);
        CHECK(helpBogus.error.empty());
        const cli::ParseResult helpRoom = parseCli({"--help", "--room", "9"});
        CHECK(helpRoom.help);
        CHECK(helpRoom.error.empty());
        // ...but an invalid argument placed before it is still reported.
        CHECK(!parseCli({"--bogus", "--help"}).help);
        CHECK(!parseCli({"--room", "9", "--help"}).ok());

        // Every implemented option is documented in the help text.
        const std::string text = cli::usage();
        const char* const opts[] = {"--profile", "--save",   "--shots", "--shot",
                                    "--headless", "--frames", "--room",  "--scale",
                                    "--tap",      "--debug",  "--offline", "--help"};
        for (const char* opt : opts) CHECK(text.find(opt) != std::string::npos);
    }

    // --headless alone must not synthesise a screenshot path; --shot keeps its
    // explicit path (runHeadless only writes when shotPath is non-empty).
    {
        const cli::ParseResult r = parseCli({"--headless"});
        CHECK(r.ok());
        CHECK(r.options.headless);
        CHECK(r.options.shotPath.empty());

        const cli::ParseResult s = parseCli({"--shot", "shots/x.png"});
        CHECK(s.ok());
        CHECK(s.options.headless);
        CHECK(s.options.shotPath == "shots/x.png");
    }

    // --offline must leave a real World disconnected, and the disconnected path
    // must queue + replay the action exactly once.
    {
        const std::string base = dir + "/cli_offline";
        std::error_code ec;
        std::filesystem::remove_all(base, ec);
        std::filesystem::create_directories(base, ec);

        const cli::ParseResult r =
            parseCli({"--offline", "--profile", "off", "--save", base.c_str()});
        CHECK(r.ok());
        CHECK(r.options.offline);

        pp::World w(r.options.profile, r.options.saveDir);
        const pp::Needs startup = w.pet().needs();
        const int startupSeq = w.server().seq();
        CHECK(startupSeq == 0);

        cli::applyStartupOptions(w, r.options);
        CHECK(!w.online());
        CHECK(!w.debug());
        CHECK(w.queueSize() == 0);
        CHECK(w.server().seq() == startupSeq);
        for (int i = 0; i < 5; ++i)
            CHECK_NEAR(w.pet().needs()[i], startup[i], 1e-6f);

        // Applying the same options again is idempotent: it must not toggle
        // the connection back online.
        cli::applyStartupOptions(w, r.options);
        CHECK(!w.online());

        const pp::Needs before = w.pet().needs();
        w.tap(w.pet().position().x, w.pet().position().y);
        CHECK(w.queueSize() == 1);
        CHECK(w.server().seq() == startupSeq);
        CHECK_NEAR(w.pet().needs().fun, before.fun + 8.0f, 1e-4f);

        w.toggleOnline();
        CHECK(w.online());
        CHECK(w.queueSize() == 0);
        CHECK(w.server().seq() == 1);  // replayed exactly once

        // --debug alone: debug on, connection still online, nothing mutated.
        {
            cli::Options debugOptions;
            debugOptions.debug = true;
            pp::World dbg("dbg", base);
            const pp::Needs dbgBefore = dbg.pet().needs();
            const int dbgSeq = dbg.server().seq();
            cli::applyStartupOptions(dbg, debugOptions);
            CHECK(dbg.debug());
            CHECK(dbg.online());
            CHECK(dbg.queueSize() == 0);
            CHECK(dbg.server().seq() == dbgSeq);
            for (int i = 0; i < 5; ++i)
                CHECK_NEAR(dbg.pet().needs()[i], dbgBefore[i], 1e-6f);
            // Idempotent: debug stays on and never toggles off.
            cli::applyStartupOptions(dbg, debugOptions);
            CHECK(dbg.debug());
            CHECK(dbg.online());
        }

        // No startup flags: the online/debug defaults are untouched.
        {
            pp::World plain("plain", base);
            cli::applyStartupOptions(plain, cli::Options{});
            CHECK(plain.online());
            CHECK(!plain.debug());
            CHECK(plain.queueSize() == 0);
        }

        // The test leaves no temporary save directory behind.
        std::filesystem::remove_all(base, ec);
        CHECK(!std::filesystem::exists(base));
    }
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
    testWorld(dir.string());
    testGraphics();
    testDirtyRects(dir.string());
    testPet();
    testPetWandering();
    testPetAutonomous();
    testFrameStats(dir.string());
    testRenderPerformance(dir.string());
    testPlatformServices(dir.string());
    testDeterministicBehaviour();
    testNeedsAllActions();
    testPetFSM();
    testPetAllActions();
    testServerExtended(dir.string());
    testWorldInput(dir.string());
    testRoomExtended();
    testSingleDecay(dir.string());
    testSleepAndNeedBounds(dir.string());
    testUnlockFullRedraw(dir.string());
    testRoomRestore(dir.string());
    testPathfindingEdges();
    testReconnectQueue(dir.string());
    testNeedsAdvanceCentralised();
    testSleepParity(dir.string());
    testOfflineSleepCycle(dir.string());
    testSleepWakeByEnergy();
    testSleepSafetyFallback();
    testTapWakesSleepingPet(dir.string());
    testReconnectDuringSleep(dir.string());
    testRepeatedReconnectWhileAsleep(dir.string());
    testOfflineReplayConservation(dir.string());
    testSleepEntryBoundary();
    testSleepCooldownBoundary();
    testDirectInteractionPreservesEnergy(dir.string());
    testFeedShortcut(dir.string());
    testCliParsing(dir.string());

    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
