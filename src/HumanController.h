#pragma once
#include <SFML/Window.hpp>
#include <vector>
#include <utility>
#include "Controller.h"
#include "Controls.h"

// Reads the keyboard AND the gamepad of one player (through Controls, so keys can be rebound in the game).
// Besides the plain buttons it understands the motion inputs of the special moves:
//   fireball:  down, forward, punch              uppercut:  forward, down, forward, punch
//   special punch: double forward + punch        special kick: double forward + kick
class HumanController : public Controller {
public:
    explicit HumanController(int player);   // 0 = player 1, 1 = player 2
    Input poll(const Fighter& self, const Fighter& opponent) override;
    bool canSampleWhileFrozen() const override { return true; }

private:
    struct TapState {
        bool wasDown = false;
        float lastPress = -10.f;
        bool running = false;
    };
    bool pressedOnce(Act act);
    bool held(Act act);
    void updateDoubleTap(bool down, TapState& tap);
    void pushToken(char t, float now);
    bool matchMotion(const char* motion, float now) const;

    int m_player;
    bool m_prev[kActCount] = {};
    TapState m_left, m_right;
    bool m_downWas = false, m_fwdWas = false;
    float m_lastFwdPress = -10.f;
    std::vector<std::pair<char, float>> m_tokens;   // 'D' = down pressed, 'F' = forward pressed (with time)
    sf::Clock m_clock;
};
