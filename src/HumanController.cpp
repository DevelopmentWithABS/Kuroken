#include "HumanController.h"
#include "Config.h"
#include "Fighter.h"
#include "InputState.h"
#include <cstring>

HumanController::HumanController(int player) : m_player(player & 1) {}

// Held: seen by polling (any key of the action, or the gamepad), OR tapped since the last poll (pressed and
// released again between two frames). Every key's tap latch is consumed, even when another key already says "held".
bool HumanController::held(Act act) {
    bool r = Controls::get().padDown(m_player, act);
    for (sf::Keyboard::Key k : Controls::get().player(m_player).key[static_cast<int>(act)]) {
        if (k == sf::Keyboard::Key::Unknown) continue;
        const bool tapped = InputState::get().takeTap(k);
        r = r || tapped || sf::Keyboard::isKeyPressed(k);
    }
    return r;
}

// A new press: the polled edge of the action (any key / the pad), OR a press event that arrived since the last
// poll. A quick tap that is over before the poll was never seen by polling alone - that was a lost button.
bool HumanController::pressedOnce(Act act) {
    const int i = static_cast<int>(act);
    const bool down = Controls::get().isDown(m_player, act);
    const bool polledEdge = down && !m_prev[i];
    m_prev[i] = down;
    bool eventEdge = false;
    for (sf::Keyboard::Key k : Controls::get().player(m_player).key[i]) {
        if (k == sf::Keyboard::Key::Unknown) continue;
        if (InputState::get().takePress(k)) eventEdge = true;
    }
    return polledEdge || eventEdge;
}

void HumanController::updateDoubleTap(bool down, TapState& tap) {
    const float now = m_clock.getElapsedTime().asSeconds();
    if (down && !tap.wasDown) {                       // key was just pressed
        tap.running = (now - tap.lastPress) <= Config::DOUBLE_TAP_TIME;
        tap.lastPress = now;
    }
    if (!down) tap.running = false;
    tap.wasDown = down;
}

void HumanController::pushToken(char t, float now) {
    m_tokens.emplace_back(t, now);
    while (m_tokens.size() > 8) m_tokens.erase(m_tokens.begin());
}

// True if the last tokens are exactly `motion` and all of them were entered inside SPECIAL_WINDOW.
bool HumanController::matchMotion(const char* motion, float now) const {
    const std::size_t n = std::strlen(motion);
    if (m_tokens.size() < n) return false;
    for (std::size_t i = 0; i < n; ++i) {
        const auto& tok = m_tokens[m_tokens.size() - n + i];
        if (tok.first != motion[i]) return false;
        if (now - tok.second > Config::SPECIAL_WINDOW) return false;
    }
    return true;
}

Input HumanController::poll(const Fighter& self, const Fighter&) {
    const float now = m_clock.getElapsedTime().asSeconds();
    Input in;
    in.left = held(Act::Left);
    in.right = held(Act::Right);
    in.down = held(Act::Down);
    in.block = held(Act::Block);
    updateDoubleTap(in.left, m_left);
    updateDoubleTap(in.right, m_right);
    in.run = (in.left && m_left.running) || (in.right && m_right.running);

    // motion buffer: remember the moments "down" and "forward" were pressed
    const bool fwd = (self.facing() > 0) ? in.right : in.left;
    if (in.down && !m_downWas) pushToken('D', now);
    if (fwd && !m_fwdWas) { pushToken('F', now); m_lastFwdPress = now; }
    m_downWas = in.down;
    m_fwdWas = fwd;

    // "Double forward": forward pressed twice quickly (also while running, which starts with a double tap)
    const bool runningForward = (self.facing() > 0) ? (in.right && m_right.running) : (in.left && m_left.running);

    in.jump = pressedOnce(Act::Jump);
    in.kick = pressedOnce(Act::Kick);
    if (in.kick && (matchMotion("FF", now) || runningForward)) {      // double forward + kick = special kick
        in.specialKick = true;
        m_tokens.clear();
    }
    if (pressedOnce(Act::Punch)) {
        if (matchMotion("FDF", now))      { in.special2 = true; m_tokens.clear(); }   // uppercut
        // fireball = down, forward + punch. If DOWN IS STILL HELD and forward was pressed a moment ago, it is the
        // crouching forward punch instead: only a forward that is pressed together with the punch is a fireball.
        else if (matchMotion("DF", now) && (!in.down || now - m_lastFwdPress <= Config::FIREBALL_FORWARD_WINDOW)) {
            in.special1 = true; m_tokens.clear();                                    // fireball
        }
        else {
            in.punch = true;
            if (matchMotion("FF", now) || runningForward) {               // double forward + punch = special punch
                in.specialPunch = true;
                m_tokens.clear();
            }
        }
    }
    return in;
}
