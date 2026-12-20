#pragma once

#include <array>
#include <cstddef>
#include <string_view>

// Grounded, hit-confirmed routes for the three custom fighters.
// Button order determines the route. Each step uses the matching numbered art.
enum class ChainButton { Punch, Kick };

struct ChainRoute {
    std::string_view fighter;
    std::array<ChainButton, 4> buttons;
};

inline constexpr std::array<ChainRoute, 6> kChainRoutes{{
    {"AKARI", {ChainButton::Punch, ChainButton::Punch, ChainButton::Kick, ChainButton::Punch}},
    {"AKARI", {ChainButton::Kick, ChainButton::Kick, ChainButton::Punch, ChainButton::Kick}},
    {"SHION", {ChainButton::Punch, ChainButton::Kick, ChainButton::Punch, ChainButton::Kick}},
    {"SHION", {ChainButton::Kick, ChainButton::Punch, ChainButton::Punch, ChainButton::Kick}},
    {"RAIZO", {ChainButton::Punch, ChainButton::Kick, ChainButton::Kick, ChainButton::Punch}},
    {"RAIZO", {ChainButton::Kick, ChainButton::Punch, ChainButton::Kick, ChainButton::Punch}}
}};

class CombatChain {
public:
    void clear() { m_size = 0; }
    void begin(ChainButton button) { m_buttons[0] = button; m_size = 1; }
    std::size_t size() const { return m_size; }

    bool accepts(std::string_view fighter, ChainButton button) const {
        if (!m_size || m_size >= m_buttons.size()) return false;
        for (const auto& route : kChainRoutes) {
            if (route.fighter != fighter || route.buttons[m_size] != button) continue;
            bool match = true;
            for (std::size_t i = 0; i < m_size; ++i)
                if (route.buttons[i] != m_buttons[i]) match = false;
            if (match) return true;
        }
        return false;
    }
    bool append(std::string_view fighter, ChainButton button) {
        if (!accepts(fighter, button)) return false;
        m_buttons[m_size++] = button;
        return true;
    }
    static bool cancelWindow(float progress, bool confirmed) {
        return confirmed && progress >= 0.55f && progress <= 0.94f;
    }
private:
    std::array<ChainButton, 4> m_buttons{};
    std::size_t m_size = 0;
};
