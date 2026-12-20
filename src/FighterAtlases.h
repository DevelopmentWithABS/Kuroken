#pragma once
#include <array>
#include <string>
#include <string_view>

// Each atlas has four rows of 320 x 320 frames (10 or 19 columns).
struct FighterAtlasRow {
    std::string_view move;
    std::string_view atlas;
    unsigned row;
};

inline constexpr std::array<std::string_view, 11> fighterAtlasGroups{{
    "locomotion", "punch", "kick", "special", "air",
    "low", "reaction", "finish", "aircombo", "variants", "throws"
}};

inline constexpr FighterAtlasRow fighterAtlasRows[] = {
    {"idle", "locomotion", 0}, {"walk", "locomotion", 1},
    {"run", "locomotion", 2}, {"crouch", "locomotion", 3},
    {"punch", "punch", 0}, {"punch2", "punch", 1},
    {"punch3", "punch", 2}, {"punch4", "punch", 3},
    {"kick", "kick", 0}, {"kick2", "kick", 1},
    {"kick3", "kick", 2}, {"kick4", "kick", 3},
    {"special", "special", 0}, {"uppercut", "special", 1},
    {"special_punch", "special", 2}, {"special_kick", "special", 3},
    {"jump", "air", 0}, {"jump_forward", "air", 0}, {"jump_back", "air", 1},
    {"air_punch", "air", 2}, {"air_kick", "air", 3},
    {"air_punch2", "aircombo", 0}, {"air_punch3", "aircombo", 1},
    {"air_kick2", "aircombo", 2}, {"air_kick3", "aircombo", 3},
    {"air_punch4", "variants", 0}, {"air_kick4", "variants", 1},
    {"crouch_block", "variants", 2}, {"crouch_hit", "variants", 3},
    {"crouch_punch", "low", 0}, {"crouch_kick", "low", 1},
    {"crouch_forward_punch", "low", 2}, {"crouch_forward_kick", "low", 3},
    {"hit_face", "reaction", 0}, {"ko", "reaction", 1},
    {"getup", "reaction", 2}, {"block", "reaction", 3},
    {"strong_punch", "finish", 0}, {"strong_kick", "finish", 1},
    {"crouch_forward", "finish", 2}, {"win", "finish", 3},
    {"timeup_win", "finish", 3}, {"timeup_lose", "reaction", 1},
    {"throw", "throws", 0}, {"thrown", "throws", 1}
};

inline const FighterAtlasRow* fighterAtlasFor(std::string_view move) {
    for (const auto& entry : fighterAtlasRows)
        if (entry.move == move) return &entry;
    return nullptr;
}

inline std::string fighterAtlasPath(const std::string& folder, std::string_view group) {
    return folder + "/atlases/" + std::string(group) + ".png";
}
