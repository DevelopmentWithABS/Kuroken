#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <string>

namespace kuroken {

// Edit the second value to change the name shown in the stage menu.
// The first value is the background filename without its extension.
inline std::string stageDisplayName(const std::string& assetName) {
    struct StageName { const char* asset; const char* display; };
    static constexpr std::array<StageName, 4> names{{
        {"london", "LONDON"},
        {"harbor_dusk", "HONG KONG"},
        {"neon_rooftop", "TOKYO"},
        {"winter_shrine", "KYOTO"}
    }};

    std::string key = assetName;
    std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    for (const auto& name : names) {
        if (key == name.asset) return name.display;
    }

    // Keep newly added backgrounds readable until they have a city name.
    std::string fallback = assetName;
    std::transform(fallback.begin(), fallback.end(), fallback.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    std::replace(fallback.begin(), fallback.end(), '_', ' ');
    return fallback;
}

} // namespace kuroken
