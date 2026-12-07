#include <Arduino.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "platform_esp32.h"

#include "game/world.h"
#include "gfx/framebuffer.h"

// Phase A0.1: the firmware now runs the same shared game code as the
// visualizer. No display/SPI driver is wired yet, so rendering happens into the
// PSRAM framebuffer and the dirty rect is reported; the ST7796 push is the next
// step (see docs/pins.md). Needs are persisted to LittleFS through the shared
// LocalServer + platform hooks.

namespace {

pp::World* g_world = nullptr;
pp::Framebuffer* g_fb = nullptr;

constexpr float kStep = 1.0f / 30.0f;

}  // namespace

void setup() {
    Serial.begin(115200);
    Serial.println("TOLOS firmware boot");

    if (!LittleFS.begin(true)) {
        Serial.println("LittleFS mount failed (saves disabled)");
    }

    // Install PSRAM allocation + esp_timer + LittleFS before allocating the
    // framebuffer, so the 300 KB buffer lands in PSRAM rather than SRAM.
    pp::installEsp32Platform();

    g_fb = new pp::Framebuffer(480, 320);
    g_world = new pp::World("a", "/littlefs");

    Serial.printf("world up: fb=%p psram_free=%u\n", static_cast<void*>(g_fb->pixels()),
                  static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
}

void loop() {
    const int64_t t0 = esp_timer_get_time();

    g_world->update(kStep);
    g_fb->clearDirty();
    g_world->render(*g_fb);

    // On hardware the dirty region is pushed to the ST7796 here. Until the
    // driver lands we only report its size to prove dirty-rect rendering works.
    const int64_t t1 = esp_timer_get_time();
    const float frameMs = static_cast<float>((t1 - t0) / 1000.0);

    static uint32_t frames = 0;
    static int64_t windowStart = t1;
    ++frames;
    const int64_t elapsed = t1 - windowStart;
    float fps = 0.0f;
    if (elapsed >= 1000000) {
        fps = static_cast<float>(frames) * 1000000.0f / static_cast<float>(elapsed);
        frames = 0;
        windowStart = t1;
        const pp::Rect d = g_fb->dirty();
        Serial.printf("fps=%.1f frame=%.2fms dirty=%dx%d (%d B)\n", fps, frameMs, d.w, d.h,
                      d.w * d.h * 2);
    }
    g_world->setFrameStats(fps, frameMs);

    // Yield to the scheduler without a blocking delay() (hard rule 1).
    vTaskDelay(pdMS_TO_TICKS(33));
}
