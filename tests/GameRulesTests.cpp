#include "GameRules.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {
int failures = 0;
void check(bool condition, const char* description) {
    if (!condition) { std::cerr << "FAIL: " << description << '\n'; ++failures; }
}
}

int main() {
    GameSettings settings;
    settings.adjust(0, -10);
    check(settings.music == 0, "music clamps at zero");
    settings.adjust(1, 10);
    check(settings.effects == 100, "effects clamps at 100");
    settings.adjust(2, 1);
    check(!settings.screenShake, "screen shake toggles");
    settings.adjust(3, 1);
    check(settings.fullscreen, "fullscreen toggles");

    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path() / ("kuroken-settings-" + std::to_string(unique) + ".cfg");
    check(settings.save(path.string()), "save settings");
    GameSettings restored;
    check(restored.load(path.string()), "load settings");
    check(restored.music == 0 && restored.effects == 100 && !restored.screenShake && restored.fullscreen, "settings round trip");
    {
        std::ofstream out(path);
        out << "music=999\r\neffects=-30\r\nscreen_shake=0\r\nunknown=45\ninvalid\nmusic=bad\n";
    }
    check(restored.load(path.string()), "load malformed settings file");
    check(restored.music == 100 && restored.effects == 0 && !restored.screenShake, "invalid values handled");
    std::filesystem::remove(path);

    const auto ladder = arcadeOpponents({"IORI", "KYO", "RYO"}, "KYO");
    check(ladder == std::vector<std::string>({"IORI", "RYO", "IORI"}), "arcade excludes player and cycles roster");
    check(arcadeOpponents({"RYO"}, "RYO", 2) == std::vector<std::string>({"RYO", "RYO"}), "single fighter fallback");
    check(arcadeOpponents({}, "").empty(), "empty roster handled");

    PadNavigation pad;
    auto step = [&](float x, float y, bool confirm, bool back, bool pause, float dt) {
        return pad.update(true, x, y, 0.f, 0.f, confirm, back, pause, dt);
    };
    check(step(-80, 0, false, false, false, 0) == NavAction::Left, "direction edge");
    check(step(-80, 0, false, false, false, .1f) == NavAction::None, "repeat delay");
    check(step(-80, 0, false, false, false, .3f) == NavAction::Left, "held direction repeats");
    check(step(0, 0, true, false, false, 0) == NavAction::Confirm, "confirm edge");
    check(step(0, 0, true, false, false, 0) == NavAction::None, "confirm does not repeat");
    check(step(0, 0, false, true, false, 0) == NavAction::Back, "back edge");
    check(step(0, 0, false, false, true, 0) == NavAction::Pause, "pause edge");
    check(pad.update(false, 0, 0, 0, 0, false, false, false, 0) == NavAction::None, "disconnect resets");
    check(step(0, 0, false, false, true, 0) == NavAction::Pause, "reconnect accepts button");
    if (failures) return 1;
    std::cout << "All KUROKEN rule tests passed.\n";
}
