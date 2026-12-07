#pragma once

namespace pp {

// Installs the ESP32-S3 platform services (PSRAM allocation, esp_timer clock,
// LittleFS storage). Must be called before constructing a Framebuffer or World.
void installEsp32Platform();

}  // namespace pp
