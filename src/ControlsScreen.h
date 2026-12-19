#pragma once
#include <SFML/Graphics.hpp>
#include <string>
#include "Config.h"
#include "Controls.h"
#include "Text.h"

// F3: change the keys of both players, choose the gamepad, and TEST which buttons really reach the game.
//   Tab = other player   Up/Down = row   Left/Right = slot   Enter = change the key   Backspace/Delete = clear
//   F5 = defaults   F3 / Esc = save and close
// While it is open a green dot shows every action the game receives RIGHT NOW. Hold a combination (for example
// crouch + forward + punch for both players): a dot that stays dark is a button the keyboard did not send.
class ControlsScreen {
public:
    bool isOpen() const { return m_open; }
    void toggle() { if (m_open) close(); else { m_open = true; m_capture = false; } }
    void close() { m_open = false; m_capture = false; Controls::get().save(); }

    void handleKey(sf::Keyboard::Key key) {
        using K = sf::Keyboard::Key;
        Controls& c = Controls::get();
        if (m_capture) {                                          // waiting for the new key
            if (key == K::Escape) { m_capture = false; return; }
            if (key == K::Unknown || reserved(key)) return;
            Controls::Player& pl = c.player(m_player);
            for (auto& row : pl.key) for (K& k : row) if (k == key) k = K::Unknown;   // one key = one action
            pl.key[m_row][m_slot] = key;
            m_capture = false;
            c.save();
            return;
        }
        switch (key) {
            case K::Escape:    close(); break;
            case K::Tab:       m_player ^= 1; break;
            case K::Up:        m_row = (m_row + kRows - 1) % kRows; break;
            case K::Down:      m_row = (m_row + 1) % kRows; break;
            case K::Left:      if (m_row < kActCount) m_slot = 0; else c.player(m_player).pad = std::max(-1, c.player(m_player).pad - 1); break;
            case K::Right:     if (m_row < kActCount) m_slot = 1; else c.player(m_player).pad = std::min(3, c.player(m_player).pad + 1); break;
            case K::Enter:     if (m_row < kActCount) m_capture = true; break;
            case K::Backspace:
            case K::Delete:    if (m_row < kActCount) c.player(m_player).key[m_row][m_slot] = K::Unknown; break;
            case K::F5:        c.setDefaults(); break;
            default: break;
        }
    }

    void draw(sf::RenderTarget& t, const sf::Font& font) const {
        const Controls& c = Controls::get();
        const float W = Config::WIN_W;
        const sf::Color white(235, 235, 235), grey(160, 160, 160), gold(255, 220, 70), green(90, 255, 120), dark(70, 70, 80);

        sf::RectangleShape bg(sf::Vector2f(Config::WIN_W, Config::WIN_H));
        bg.setFillColor(sf::Color(10, 10, 25, 238));
        t.draw(bg);

        drawText(t, font, "CONTROLS  &  KEY TEST", 34, W / 2.f, 18.f, gold);
        drawText(t, font, "Tab: other player    Up/Down: row    Left/Right: slot    Enter: change key    Backspace: clear    F5: defaults    F3 / Esc: save + close",
                 15, W / 2.f, 66.f, grey);
        drawText(t, font, "Hold buttons: a GREEN dot lights up for every action the game receives. A dot that stays dark = the keyboard did not send that key.",
                 15, W / 2.f, 88.f, white);
        drawText(t, font, "Fix: put that action on another key (the Ctrl keys never drop), or plug in a gamepad (pads have no limit).",
                 15, W / 2.f, 108.f, white);

        for (int p = 0; p < 2; ++p) {
            const float cx = (p == 0) ? 320.f : 960.f;
            const bool selPlayer = (p == m_player);
            drawText(t, font, p == 0 ? "PLAYER 1" : "PLAYER 2", 26, cx, 142.f, selPlayer ? gold : white);
            drawText(t, font, "key 1", 14, cx - 100.f, 178.f, grey, Align::Center);
            drawText(t, font, "key 2", 14, cx + 60.f, 178.f, grey, Align::Center);

            for (int r = 0; r < kRows; ++r) {
                const float y = 200.f + static_cast<float>(r) * 44.f;
                const bool selRow = selPlayer && (r == m_row);
                drawText(t, font, r < kActCount ? actLabel(r) : "Gamepad", 22, cx - 280.f, y, selRow ? gold : white, Align::Left);

                if (r < kActCount) {
                    for (int s = 0; s < Controls::kSlots; ++s) {
                        const bool sel = selRow && (s == m_slot);
                        std::string label = Controls::keyName(c.player(p).key[r][s]);
                        if (sel && m_capture) label = "press a key...";
                        drawText(t, font, label, 22, cx - 100.f + 160.f * static_cast<float>(s), y, sel ? gold : white, Align::Center);
                        if (sel) {                                        // underline the selected slot
                            sf::RectangleShape u(sf::Vector2f(120.f, 3.f));
                            u.setFillColor(gold);
                            u.setPosition(sf::Vector2f(cx - 160.f + 160.f * static_cast<float>(s), y + 30.f));
                            t.draw(u);
                        }
                    }
                    sf::CircleShape dot(10.f);
                    dot.setPosition(sf::Vector2f(cx + 200.f, y + 6.f));
                    dot.setFillColor(c.isDown(p, static_cast<Act>(r)) ? green : dark);
                    t.draw(dot);
                } else {
                    const int pad = c.player(p).pad;
                    std::string v = "OFF";
                    if (pad >= 0) v = "#" + std::to_string(pad) + (sf::Joystick::isConnected(static_cast<unsigned>(pad)) ? "  (connected)" : "  (not found)");
                    drawText(t, font, v, 22, cx - 100.f, y, selRow ? gold : white, Align::Left);
                    drawText(t, font, "Left/Right", 14, cx + 120.f, y + 6.f, grey, Align::Left);
                }
            }
        }

        int total = 0;
        for (int i = 0; i < static_cast<int>(sf::Keyboard::KeyCount); ++i)
            if (sf::Keyboard::isKeyPressed(static_cast<sf::Keyboard::Key>(i))) ++total;
        drawText(t, font, "Keys the computer sees down right now: " + std::to_string(total) +
                          "   (if you hold more keys than this, your keyboard cannot report them)", 18, W / 2.f, Config::WIN_H - 70.f, gold);
        drawText(t, font, "Enter / Esc / Tab / F1-F7 cannot be used as game keys.", 14, W / 2.f, Config::WIN_H - 40.f, grey);
    }

private:
    static constexpr int kRows = kActCount + 1;      // the actions + the gamepad row

    static bool reserved(sf::Keyboard::Key k) {
        using K = sf::Keyboard::Key;
        return k == K::Enter || k == K::Tab || k == K::Escape || k == K::F1 || k == K::F2 || k == K::F3 || k == K::F4 || k == K::F5 || k == K::F6 || k == K::F7;
    }

    bool m_open = false;
    bool m_capture = false;
    int m_player = 0, m_row = 0, m_slot = 0;
};
