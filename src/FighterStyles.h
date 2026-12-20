#pragma once

#include <array>
#include <cctype>
#include <cstddef>
#include <string_view>

// Profiles for the original fighters. Other folders retain the default combat settings.
struct FighterStyle {
    const char* name;
    const char* title;
    const char* combo;
    const char* power;
    unsigned char red, green, blue;
    std::array<std::size_t, 4> punchOrder, kickOrder;
    float punchTime, kickTime, damage, reach, movement;
    float projectileSpeed, projectileSize, projectileCooldown, projectileHeight, waveAmplitude;
};

inline const FighterStyle* customFighterStyle(std::string_view name) {
    static constexpr std::array<FighterStyle, 3> styles{{
        {"AKARI", "Sun striker", "P P K P / K K P K", "Sunwheel", 255, 180, 64,
         {0, 1, 3, 2}, {0, 1, 2, 3}, 0.88f, 0.96f, 0.94f, 1.00f, 1.08f,
         1.08f, 0.90f, 0.92f, 0.70f, 0.f},
        {"SHION", "Moon dancer", "P K P K / K P P K", "Moonveil", 174, 137, 255,
         {0, 2, 1, 3}, {1, 2, 0, 3}, 0.94f, 0.86f, 0.96f, 1.05f, 1.12f,
         1.22f, 0.82f, 1.12f, 0.55f, 32.f},
        {"RAIZO", "Thunder guard", "P K K P / K P K P", "Thunder Seal", 77, 224, 209,
         {0, 3, 2, 1}, {0, 3, 2, 1}, 1.12f, 1.10f, 1.10f, 1.05f, 0.91f,
         0.82f, 1.35f, 1.20f, -1.f, 0.f}
    }};
    auto equalName = [](std::string_view a, std::string_view b) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i)
            if (std::toupper(static_cast<unsigned char>(a[i])) !=
                std::toupper(static_cast<unsigned char>(b[i]))) return false;
        return true;
    };
    for (const auto& style : styles)
        if (equalName(name, style.name)) return &style;
    return nullptr;
}
