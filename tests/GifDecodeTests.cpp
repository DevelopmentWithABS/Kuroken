#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_GIF
#include "stb_image.h"

bool checkArena(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) { std::cerr << "Cannot open " << path << '\n'; return false; }
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)), {});
    int* delays = nullptr;
    int width = 0, height = 0, count = 0, channels = 0;
    auto* pixels = stbi_load_gif_from_memory(bytes.data(), static_cast<int>(bytes.size()),
                                             &delays, &width, &height, &count, &channels, 4);
    bool valid = pixels && delays && width == 1280 && height == 720 && count == 32;
    if (valid) {
        const std::size_t stride = static_cast<std::size_t>(width) * height * 4;
        const std::size_t floor = static_cast<std::size_t>(width) * 550 * 4;
        std::size_t mostChanged = 0;
        for (int frame = 0; frame < count; ++frame) {
            const auto* data = pixels + stride * frame;
            if (delays[frame] != 80) valid = false;
            if (std::memcmp(pixels + floor, data + floor, stride - floor) != 0) {
                std::cerr << "Fighting floor changed in " << path << " frame " << frame << '\n';
                valid = false;
            }
            std::size_t changed = 0;
            for (std::size_t i = 0; i < stride; i += 4) {
                if (data[i + 3] != 255) valid = false;
                if (std::memcmp(pixels + i, data + i, 3) != 0) ++changed;
            }
            if (changed > mostChanged) mostChanged = changed;
        }
        if (mostChanged < 5000) {
            std::cerr << "Too little motion in " << path << '\n';
            valid = false;
        }
    }
    stbi_image_free(pixels);
    stbi_image_free(delays);
    if (!valid) std::cerr << "Invalid arena " << path << '\n';
    return valid;
}

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const std::filesystem::path dir(argv[1]);
    bool ok = true;
    for (const char* name : {"harbor_dusk.gif", "neon_rooftop.gif", "winter_shrine.gif"})
        ok = checkArena(dir / name) && ok;
    if (ok) std::cout << "Arena GIFs decode, animate and keep the fighting floor fixed.\n";
    return ok ? 0 : 1;
}
