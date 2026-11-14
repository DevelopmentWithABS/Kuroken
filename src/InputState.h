#pragma once
#include <SFML/Window.hpp>

// Keyboard state taken from the window EVENTS (key pressed / released), next to the usual polling.
// Polling (sf::Keyboard::isKeyPressed) only sees the keyboard at the moment of the poll, once per frame:
// a quick tap that is pressed AND released between two frames is never seen. The events never miss it.
//   takePress(k): a press happened since the last call (true once, even if the key is already up again)
//   takeTap(k):   the key went down since the last call (counts as "held" for one frame, even if already up)
class InputState {
public:
    static InputState& get() { static InputState s; return s; }

    void onPressed(sf::Keyboard::Key k) {
        const int i = index(k);
        if (i < 0) return;
        if (!m_down[i]) m_press[i] = m_tap[i] = true;      // key auto-repeat (already down) is ignored
        m_down[i] = true;
    }
    void onReleased(sf::Keyboard::Key k) {
        const int i = index(k);
        if (i >= 0) m_down[i] = false;
    }
    bool takePress(sf::Keyboard::Key k) { const int i = index(k); if (i < 0) return false; const bool r = m_press[i]; m_press[i] = false; return r; }
    bool takeTap(sf::Keyboard::Key k)   { const int i = index(k); if (i < 0) return false; const bool r = m_tap[i];   m_tap[i] = false;   return r; }

    void clearLatches() { for (int i = 0; i < N; ++i) m_press[i] = m_tap[i] = false; }   // stale presses (menu, round intro)
    void clearAll()     { clearLatches(); for (bool& d : m_down) d = false; }              // window lost focus

private:
    static constexpr int N = 256;
    static int index(sf::Keyboard::Key k) { const int i = static_cast<int>(k); return (i >= 0 && i < N) ? i : -1; }
    bool m_down[N] = {};
    bool m_press[N] = {};
    bool m_tap[N] = {};
};
