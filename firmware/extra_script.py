Import("env")
import os

# Compile the shared game/gfx/net code into the firmware so the device runs the
# exact same logic as the visualizer. The host-only default.cpp is excluded; the
# firmware installs its own PSRAM/esp_timer/LittleFS services instead.
project_dir = env.subst("$PROJECT_DIR")
shared_dir = os.path.abspath(os.path.join(project_dir, "..", "shared"))

env.Append(CPPPATH=[shared_dir])

env.BuildSources(
    os.path.join("$BUILD_DIR", "shared"),
    shared_dir,
    src_filter="+<*> -<platform/default.cpp>",
)
