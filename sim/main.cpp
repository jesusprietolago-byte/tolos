#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "game/world.h"
#include "gfx/framebuffer.h"

namespace {

struct Options {
    std::string profile = "a";
    std::string saveDir = "save";
    std::string shotDir = "shots";
    std::string shotPath;
    std::string tap;
    int frames = 0;
    int scale = 2;
    int room = -1;
    bool headless = false;
    bool debug = false;
};

Options parseArgs(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> std::string { return (i + 1 < argc) ? argv[++i] : std::string(); };
        if (a == "--profile") o.profile = next();
        else if (a == "--save") o.saveDir = next();
        else if (a == "--shot") { o.shotPath = next(); o.headless = true; }
        else if (a == "--shots") o.shotDir = next();
        else if (a == "--frames") o.frames = std::atoi(next().c_str());
        else if (a == "--scale") o.scale = std::max(1, std::atoi(next().c_str()));
        else if (a == "--room") o.room = std::atoi(next().c_str());
        else if (a == "--tap") o.tap = next();
        else if (a == "--headless") o.headless = true;
        else if (a == "--debug") o.debug = true;
        else if (a == "--help" || a == "-h") {
            std::printf(
                "pocket-pal visualizer\n"
                "  --profile a|b     save slot / window identity\n"
                "  --room 0..3       start in living/bedroom/kitchen/garden\n"
                "  --shot out.png    render headless and write a PNG\n"
                "  --frames N        number of frames to run\n"
                "  --scale N         window scale (default 2)\n"
                "  --tap X,Y         tap a point at frame 10\n"
                "  --headless        no window, no input\n");
            std::exit(0);
        }
    }
    return o;
}

bool savePng(const pp::Framebuffer& fb, const std::string& path) {
    const int w = fb.width();
    const int h = fb.height();
    std::vector<uint8_t> rgb(static_cast<size_t>(w) * h * 3);
    const uint16_t* src = fb.pixels();
    for (int i = 0; i < w * h; ++i) {
        const uint16_t c = src[i];
        const uint8_t r = static_cast<uint8_t>((c >> 11) & 0x1F);
        const uint8_t g = static_cast<uint8_t>((c >> 5) & 0x3F);
        const uint8_t b = static_cast<uint8_t>(c & 0x1F);
        rgb[i * 3 + 0] = static_cast<uint8_t>((r << 3) | (r >> 2));
        rgb[i * 3 + 1] = static_cast<uint8_t>((g << 2) | (g >> 4));
        rgb[i * 3 + 2] = static_cast<uint8_t>((b << 3) | (b >> 2));
    }
    std::error_code ec;
    const std::filesystem::path p(path);
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
    return stbi_write_png(path.c_str(), w, h, 3, rgb.data(), w * 3) != 0;
}

int runHeadless(const Options& o) {
    pp::World world(o.profile, o.saveDir);
    if (o.room >= 0 && o.room <= 3) world.changeRoom(static_cast<pp::RoomId>(o.room));
    if (o.debug) world.toggleDebug();
    pp::Framebuffer fb(480, 320);

    const int frames = o.frames > 0 ? o.frames : 90;
    world.setFrameStats(30.0f, 0.0f);
    int tapX = -1, tapY = -1;
    if (!o.tap.empty()) std::sscanf(o.tap.c_str(), "%d,%d", &tapX, &tapY);

    for (int i = 0; i < frames; ++i) {
        if (i == 10 && tapX >= 0) world.tap(tapX, tapY);
        world.update(1.0f / 30.0f);
        fb.clearDirty();
        world.render(fb);
    }

    std::string path = o.shotPath;
    if (path.empty()) path = o.shotDir + "/" + o.profile + ".png";
    if (!savePng(fb, path)) {
        std::fprintf(stderr, "failed to write %s\n", path.c_str());
        return 1;
    }
    std::printf("wrote %s after %d frames\n", path.c_str(), frames);
    std::printf("room=%s pet=%s seq=%d\n", world.room().name(), world.pet().activity(),
                world.server().seq());
    const pp::Rect d = world.lastDirty();
    std::printf("last dirty rect: %d,%d %dx%d (%d bytes)\n", d.x, d.y, d.w, d.h,
                d.w * d.h * 2);
    world.saveNow();
    return 0;
}

int runWindowed(const Options& o) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    const int scale = o.scale;
    const std::string title = "Pocket Pal - " + o.profile;
    SDL_Window* window = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED,
                                          SDL_WINDOWPOS_CENTERED, 480 * scale, 320 * scale,
                                          SDL_WINDOW_SHOWN);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(
        window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer) {
        std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565,
                                             SDL_TEXTUREACCESS_STREAMING, 480, 320);
    if (!texture) {
        std::fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);

    pp::World world(o.profile, o.saveDir);
    if (o.room >= 0 && o.room <= 3) world.changeRoom(static_cast<pp::RoomId>(o.room));
    pp::Framebuffer fb(480, 320);

    bool running = true;
    bool mouseDown = false;
    bool longFired = false;
    int downX = 0, downY = 0;
    Uint32 downAt = 0;
    int shotCounter = 0;
    int frames = 0;
    float fps = 30.0f;
    float frameMs = 0.0f;

    Uint64 freq = SDL_GetPerformanceFrequency();
    Uint64 last = SDL_GetPerformanceCounter();
    double accumulator = 0.0;
    const double step = 1.0 / 30.0;

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            else if (e.type == SDL_KEYDOWN) {
                switch (e.key.keysym.scancode) {
                    case SDL_SCANCODE_ESCAPE: running = false; break;
                    case SDL_SCANCODE_F1: world.toggleDebug(); break;
                    case SDL_SCANCODE_F2: world.toggleOnline(); break;
                    case SDL_SCANCODE_F5: world.debugWeakenPet(); break;
                    case SDL_SCANCODE_F12: {
                        char buf[128];
                        std::snprintf(buf, sizeof(buf), "%s/%s-%03d.png", o.shotDir.c_str(),
                                      o.profile.c_str(), ++shotCounter);
                        if (savePng(fb, buf)) std::printf("screenshot %s\n", buf);
                        break;
                    }
                    case SDL_SCANCODE_P: world.setLocked(!world.locked()); break;
                    case SDL_SCANCODE_SPACE:
                        world.tap(world.pet().position().x, world.pet().position().y);
                        break;
                    case SDL_SCANCODE_1: world.changeRoom(pp::RoomId::Living); break;
                    case SDL_SCANCODE_2: world.changeRoom(pp::RoomId::Bedroom); break;
                    case SDL_SCANCODE_3: world.changeRoom(pp::RoomId::Kitchen); break;
                    case SDL_SCANCODE_4: world.changeRoom(pp::RoomId::Garden); break;
                    case SDL_SCANCODE_LEFTBRACKET: world.swipeRoom(-1); break;
                    case SDL_SCANCODE_RIGHTBRACKET: world.swipeRoom(1); break;
                    default: break;
                }
            } else if (e.type == SDL_MOUSEBUTTONDOWN) {
                const int lx = e.button.x / scale;
                const int ly = e.button.y / scale;
                if (e.button.button == SDL_BUTTON_LEFT) {
                    mouseDown = true;
                    longFired = false;
                    downX = lx;
                    downY = ly;
                    downAt = SDL_GetTicks();
                } else if (e.button.button == SDL_BUTTON_RIGHT) {
                    world.longPress(lx, ly);
                }
            } else if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
                if (mouseDown && !longFired) world.tap(e.button.x / scale, e.button.y / scale);
                mouseDown = false;
            }
        }

        if (mouseDown && !longFired && SDL_GetTicks() - downAt > 450) {
            longFired = true;
            world.longPress(downX, downY);
        }

        const Uint64 now = SDL_GetPerformanceCounter();
        double dt = static_cast<double>(now - last) / freq;
        last = now;
        dt = std::min(dt, 0.25);
        fps = fps * 0.9f + static_cast<float>(1.0 / std::max(dt, 1e-6)) * 0.1f;

        accumulator += dt;
        if (accumulator > 0.2) accumulator = 0.2;
        while (accumulator >= step) {
            world.update(static_cast<float>(step));
            accumulator -= step;
        }

        const Uint64 t0 = SDL_GetPerformanceCounter();
        fb.clearDirty();
        world.render(fb);

        const pp::Rect d = fb.dirty();
        if (!d.empty()) {
            SDL_Rect r{d.x, d.y, d.w, d.h};
            const uint16_t* px = fb.pixels() + static_cast<size_t>(d.y) * 480 + d.x;
            SDL_UpdateTexture(texture, &r, px, 480 * sizeof(uint16_t));
        }

        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, nullptr, nullptr);
        SDL_RenderPresent(renderer);

        frameMs = static_cast<float>(static_cast<double>(SDL_GetPerformanceCounter() - t0) /
                                     freq * 1000.0);
        world.setFrameStats(fps, frameMs);

        ++frames;
        if (o.frames > 0 && frames >= o.frames) running = false;

        const double frameTime = static_cast<double>(SDL_GetPerformanceCounter() - now) / freq;
        if (frameTime < step) SDL_Delay(static_cast<Uint32>((step - frameTime) * 1000.0));
    }

    world.saveNow();
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    const Options o = parseArgs(argc, argv);
    if (o.headless) return runHeadless(o);
    return runWindowed(o);
}
