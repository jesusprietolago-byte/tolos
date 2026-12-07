#include "platform_esp32.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>

#include <string>

#include "platform/platform.h"

namespace {

// Monotonic clock from the ESP timer (microseconds). Used for away-decay and
// save timestamps.
double espNowSeconds() {
    return static_cast<double>(esp_timer_get_time()) / 1000000.0;
}

bool espReadFile(const std::string& path, std::string& out) {
    File f = LittleFS.open(path.c_str(), "r");
    if (!f) return false;
    out.clear();
    out.reserve(static_cast<size_t>(f.size()));
    while (f.available()) {
        out.push_back(static_cast<char>(f.read()));
    }
    f.close();
    return true;
}

bool espWriteFile(const std::string& path, const std::string& data) {
    File f = LittleFS.open(path.c_str(), "w");
    if (!f) return false;
    const size_t written =
        f.write(reinterpret_cast<const uint8_t*>(data.data()), data.size());
    f.close();
    return written == data.size();
}

// Large buffers (framebuffer, baked room layer, pet frames) must live in PSRAM:
// 480x320x2 = 300 KB does not fit the ESP32-S3 internal SRAM alongside the
// Arduino runtime. Fall back to internal heap only if PSRAM is unavailable.
void* espAllocLarge(std::size_t size) {
    if (size == 0) return nullptr;
    void* p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!p) p = heap_caps_malloc(size, MALLOC_CAP_8BIT);
    return p;
}

void espFreeLarge(void* ptr) {
    if (ptr) heap_caps_free(ptr);
}

}  // namespace

namespace pp {

void installEsp32Platform() {
    PlatformServices s;
    s.nowSeconds = espNowSeconds;
    s.readFile = espReadFile;
    s.writeFile = espWriteFile;
    s.allocLarge = espAllocLarge;
    s.freeLarge = espFreeLarge;
    setPlatform(s);
}

}  // namespace pp
