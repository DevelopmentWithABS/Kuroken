#include "FighterStyles.h"
#include <array>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_GIF
#include "stb_image.h"

int main(int argc, char** argv) {
    auto fail = [](const char* message) { std::cerr << message << '\n'; return 1; };
    for (const char* name : {"AKARI", "SHION", "RAIZO"}) {
        const FighterStyle* style = customFighterStyle(name);
        if (!style || style->movement <= 0 || style->projectileSize <= 0)
            return fail("Missing or invalid fighter profile");
        for (const auto& order : {style->punchOrder, style->kickOrder}) {
            std::array<bool, 4> seen{};
            for (std::size_t step : order) {
                if (step >= seen.size() || seen[step]) return fail("Invalid combo order");
                seen[step] = true;
            }
        }
    }
    if (customFighterStyle("RYO") || !customFighterStyle("akari"))
        return fail("Fighter lookup failed");
    if (argc != 2) return fail("Pass the London GIF path");
    std::ifstream file(argv[1], std::ios::binary);
    if (!file) return fail("Cannot open London GIF");
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)), {});
    int *delays = nullptr, w = 0, h = 0, frames = 0, channels = 0;
    unsigned char* pixels = stbi_load_gif_from_memory(bytes.data(), static_cast<int>(bytes.size()),
                                                     &delays, &w, &h, &frames, &channels, 4);
    if (!pixels || !delays || w != 960 || h != 540 || frames < 2) {
        stbi_image_free(pixels); stbi_image_free(delays);
        return fail("London GIF did not decode as an animated 960x540 image");
    }
    const std::size_t stride = static_cast<std::size_t>(w) * h * 4;
    const std::size_t floor = static_cast<std::size_t>(w) * 475 * 4;
    bool motion = false, fixedFloor = true, opaque = true, timing = true;
    for (int i = 0; i < frames; ++i) {
        const unsigned char* frame = pixels + stride * i;
        motion |= std::memcmp(pixels, frame, floor) != 0;
        fixedFloor &= std::memcmp(pixels + floor, frame + floor, stride - floor) == 0;
        timing &= delays[i] > 0;
        for (std::size_t p = 3; p < stride; p += 4) opaque &= frame[p] == 255;
    }
    stbi_image_free(pixels); stbi_image_free(delays);
    if (!motion || !fixedFloor || !opaque || !timing)
        return fail("London GIF needs motion, an opaque fixed floor and valid timing");
    std::cout << "Fighter profiles and London animation passed (" << frames << " frames).\n";
}
