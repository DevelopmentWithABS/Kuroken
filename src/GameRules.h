#pragma once
#include <algorithm>
#include <charconv>
#include <cstddef>
#include <system_error>
#include <fstream>
#include <string>
#include <vector>

// These rules have no graphics or audio dependencies and can be tested without a window.
struct GameSettings {
    int music = 35;
    int effects = 45;
    bool screenShake = true;
    bool fullscreen = false;

    void adjust(int row, int direction) {
        if (row == 0) music = std::clamp(music + direction * 10, 0, 100);
        if (row == 1) effects = std::clamp(effects + direction * 10, 0, 100);
        if (row == 2) screenShake = !screenShake;
        if (row == 3) fullscreen = !fullscreen;
    }

    bool load(const std::string& path) {
        std::ifstream in(path);
        if (!in) return false;
        std::string line;
        while (std::getline(in, line)) {
            const auto split = line.find('=');
            if (split == std::string::npos) continue;
            const std::string key = line.substr(0, split);
            std::string value = line.substr(split + 1);
            while (!value.empty() && (value.back() == '\r' || value.back() == ' ' || value.back() == '\t')) value.pop_back();
            int number = 0;
            const auto parsed = std::from_chars(value.data(), value.data() + value.size(), number);
            if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size()) continue;
            if (key == "music") music = std::clamp(number, 0, 100);
            if (key == "effects") effects = std::clamp(number, 0, 100);
            if (key == "screen_shake") screenShake = number != 0;
            if (key == "fullscreen") fullscreen = number != 0;
        }
        return true;
    }
    bool save(const std::string& path) const {
        std::ofstream out(path);
        out << "music=" << music << "\neffects=" << effects << "\nscreen_shake=" << (screenShake ? 1 : 0) << "\nfullscreen=" << (fullscreen ? 1 : 0) << "\n";
        return static_cast<bool>(out);
    }
};

inline std::vector<std::string> arcadeOpponents(const std::vector<std::string>& roster,
                                                 const std::string& player, std::size_t matches = 3) {
    std::vector<std::string> eligible, result;
    for (const auto& fighter : roster) if (fighter != player) eligible.push_back(fighter);
    if (eligible.empty()) {
        if (!player.empty()) result.assign(matches, player);
        return result;
    }
    for (std::size_t i = 0; i < matches; ++i) result.push_back(eligible[i % eligible.size()]);
    return result;
}

enum class NavAction { None, Up, Down, Left, Right, Confirm, Back, Pause };

// Edge-triggered buttons and a timed repeat for held directions.
class PadNavigation {
public:
    NavAction update(bool connected, float x, float y, float povX, float povY,
                     bool confirm, bool back, bool pause, float dt) {
        if (!connected) { *this = PadNavigation{}; return NavAction::None; }
        const bool c = confirm && !m_confirm, b = back && !m_back, p = pause && !m_pause;
        m_confirm = confirm; m_back = back; m_pause = pause;
        NavAction direction = NavAction::None;
        if (x < -50.f || povX < -50.f) direction = NavAction::Left;
        else if (x > 50.f || povX > 50.f) direction = NavAction::Right;
        else if (y < -50.f || povY > 50.f) direction = NavAction::Up;
        else if (y > 50.f || povY < -50.f) direction = NavAction::Down;
        NavAction repeat = NavAction::None;
        if (direction != m_direction) {
            m_direction = direction;
            m_delay = 0.32f;
            repeat = direction;
        } else if (direction != NavAction::None) {
            m_delay -= std::max(0.f, dt);
            if (m_delay <= 0.f) { repeat = direction; m_delay = 0.12f; }
        }
        if (p) return NavAction::Pause;
        if (b) return NavAction::Back;
        if (c) return NavAction::Confirm;
        return repeat;
    }
private:
    bool m_confirm = false, m_back = false, m_pause = false;
    NavAction m_direction = NavAction::None;
    float m_delay = 0.f;
};
