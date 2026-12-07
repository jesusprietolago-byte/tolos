#include "platform/platform.h"

#include <new>

namespace pp {

namespace {
PlatformServices g_platform{};
}

PlatformServices& platform() { return g_platform; }

void setPlatform(const PlatformServices& services) { g_platform = services; }

double nowSeconds() {
    return g_platform.nowSeconds ? g_platform.nowSeconds() : 0.0;
}

bool readFile(const std::string& path, std::string& out) {
    return g_platform.readFile ? g_platform.readFile(path, out) : false;
}

bool writeFile(const std::string& path, const std::string& data) {
    return g_platform.writeFile ? g_platform.writeFile(path, data) : false;
}

void* allocLarge(std::size_t size) {
    if (size == 0) return nullptr;
    if (g_platform.allocLarge) return g_platform.allocLarge(size);
    // nothrow so both platforms return nullptr on failure instead of throwing.
    return ::operator new[](size, std::nothrow);
}

void freeLarge(void* ptr) {
    if (!ptr) return;
    if (g_platform.freeLarge) {
        g_platform.freeLarge(ptr);
        return;
    }
    ::operator delete[](ptr, std::nothrow);
}

}  // namespace pp
