#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace pp {

// Minimal platform services. Function pointers so the device can swap in
// PSRAM-backed allocation, RTC-backed time and LittleFS-backed storage
// without touching game logic. On the host the defaults (new[]/delete[],
// system_clock, std::filesystem) are installed by shared/platform/default.cpp.
struct PlatformServices {
    double (*nowSeconds)() = nullptr;
    bool (*readFile)(const std::string& path, std::string& out) = nullptr;
    bool (*writeFile)(const std::string& path, const std::string& data) = nullptr;
    // Large-buffer allocation hook (framebuffer, baked room layer, pet frames).
    // nullptr => fall back to new[]/delete[].
    void* (*allocLarge)(std::size_t size) = nullptr;
    void (*freeLarge)(void* ptr) = nullptr;
};

PlatformServices& platform();
void setPlatform(const PlatformServices& services);

// Convenience wrappers that fall back to "unavailable" (0 / false) when no
// implementation is installed.
double nowSeconds();
bool readFile(const std::string& path, std::string& out);
bool writeFile(const std::string& path, const std::string& data);

// Allocation hook for large buffers (framebuffer, baked room layer, pet
// frames). Defaults to new[]/delete[] on the host; override to PSRAM on
// ESP32-S3.
void* allocLarge(std::size_t size);
void freeLarge(void* ptr);

}  // namespace pp
