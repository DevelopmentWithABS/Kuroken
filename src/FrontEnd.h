#pragma once
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <string>
#include <vector>
#include "Config.h"
#include "Controls.h"
#include "GameRules.h"
#include "Text.h"

enum class FrontPage { Modes, Pause, Moves, Settings };

class FrontEnd {
public:
    bool open() const { return !m_stack.empty(); }
    FrontPage page() const { return m_stack.back().page; }
    int selected() const { return m_stack.back().selected; }
    void push(FrontPage page) { m_stack.push_back({page, 0}); if (page == FrontPage::Moves) m_movePlayer = 0; }
    int movePlayer() const { return m_movePlayer; }
    void setMovePlayer(int player) { m_movePlayer = player & 1; }
    void pop() { if (open()) m_stack.pop_back(); }
    void clear() { m_stack.clear(); }
    int count() const {
        switch (page()) {
            case FrontPage::Modes: return 5;
            case FrontPage::Pause: return 6;
            case FrontPage::Settings: return 5;
            case FrontPage::Moves: return 1;
        }
        return 0;
    }
    void move(int delta) {
        if (open()) m_stack.back().selected = (selected() + delta + count()) % count();
    }
    void select(int index) {
        if (open() && index >= 0 && index < count()) m_stack.back().selected = index;
    }
    static bool titleButtonHit(sf::Vector2f p) {
        return p.x >= 950.f && p.x <= 1260.f && p.y >= 666.f && p.y <= 712.f;
    }
    static void drawTitleButton(sf::RenderTarget& t, const sf::Font& f) {
        sf::RectangleShape r({310.f, 46.f});
        r.setPosition({950.f, 666.f}); r.setFillColor(sf::Color(35, 13, 20, 235));
        r.setOutlineColor(sf::Color(255, 194, 73)); r.setOutlineThickness(1.f); t.draw(r);
        drawText(t, f, "MODES & SETTINGS  /  F4", 19, 1105.f, 677.f, sf::Color(255, 209, 105));
    }
    // Returns the row under the pointer, or -1 outside the panel.
    int rowAt(sf::Vector2f p) const {
        if (!open()) return -1;
        if (page() == FrontPage::Moves)
            return p.x >= 475.f && p.x <= 805.f && p.y >= 540.f && p.y <= 595.f ? 0 : -1;
        if (p.x < 355.f || p.x > 925.f || p.y < 185.f) return -1;
        const int row = static_cast<int>((p.y - 185.f) / 57.f);
        return row < count() ? row : -1;
    }
    void draw(sf::RenderTarget& t, const sf::Font& f, const GameSettings& settings) const {
        if (!open()) return;
        const sf::Color gold(255, 205, 89), white(235, 237, 245), muted(173, 182, 200);
        sf::RectangleShape shade({Config::WIN_W, Config::WIN_H});
        shade.setFillColor(sf::Color(10, 5, 9, 195)); t.draw(shade);
        sf::RectangleShape panel({650.f, 515.f});
        panel.setPosition({315.f, 102.f}); panel.setFillColor(sf::Color(24, 13, 19));
        panel.setOutlineColor(sf::Color(128, 73, 47)); panel.setOutlineThickness(2.f); t.draw(panel);
        sf::RectangleShape line({650.f, 3.f});
        line.setPosition({315.f, 102.f}); line.setFillColor(gold); t.draw(line);
        const char* title = page() == FrontPage::Modes ? "MODES & SETTINGS" :
                            page() == FrontPage::Pause ? "PAUSED" :
                            page() == FrontPage::Moves ? "MOVE LIST" : "SETTINGS";
        drawText(t, f, title, 39, 640.f, 124.f, gold);
        if (page() == FrontPage::Moves) {
            drawText(t, f, "<  Player " + std::to_string(m_movePlayer + 1) + "  /  keyboard bindings  >", 21, 640.f, 187.f, muted);
            const Controls& c = Controls::get();
            auto key = [&](Act a) { return Controls::keyName(c.firstKey(m_movePlayer, a)); };
            const std::string punch = key(Act::Punch), kick = key(Act::Kick), down = key(Act::Down);
            const std::string rows[] = {
                "Move  " + key(Act::Left) + " / " + key(Act::Right) + "     Jump  " + key(Act::Jump),
                "Punch  " + punch + "     Kick  " + kick + "     Block  " + key(Act::Block),
                "Crouch  " + down + "     Run  double-tap forward",
                "Fireball  down, forward + punch",
                "Uppercut  forward, down, forward + punch",
                "Special  double forward + punch or kick",
                "Throw  forward + punch + kick (close range)",
                "P = punch, K = kick  /  link on a clean hit",
                "Akari  P P K P  /  K K P K",
                "Shion  P K P K  /  K P P K",
                "Raizo  P K K P  /  K P K P"
            };
            for (int i = 0; i < 11; ++i) drawText(t, f, rows[i], 19, 640.f, 225.f + i * 29.f, white);
            drawText(t, f, "[ BACK ]", 24, 640.f, 572.f, gold);
            return;
        }
        std::vector<std::string> labels;
        if (page() == FrontPage::Modes) labels = {"Training", "Arcade ladder", "Move list", "Settings", "Back"};
        if (page() == FrontPage::Pause) labels = {"Resume", "Restart match", "Move list", "Settings", "Controls", "Main menu"};
        if (page() == FrontPage::Settings) labels = {
            "Music     " + std::to_string(settings.music) + "%",
            "Effects     " + std::to_string(settings.effects) + "%",
            std::string("Screen shake     ") + (settings.screenShake ? "On" : "Off"),
            std::string("Fullscreen     ") + (settings.fullscreen ? "On" : "Off"), "Back"
        };
        for (int i = 0; i < static_cast<int>(labels.size()); ++i) {
            const float y = 185.f + i * 57.f;
            if (i == selected()) {
                sf::RectangleShape highlight({570.f, 51.f});
                highlight.setPosition({355.f, y}); highlight.setFillColor(sf::Color(75, 22, 29));
                highlight.setOutlineColor(gold); highlight.setOutlineThickness(1.f); t.draw(highlight);
            }
            drawText(t, f, labels[i], 25, 640.f, y + 8.f, i == selected() ? gold : white);
        }
        drawText(t, f, page() == FrontPage::Settings ? "Left / Right: change     Enter: select     Esc: back" :
                 "Up / Down: choose     Enter: select     Esc: back", 17, 640.f, 577.f, muted);
    }
private:
    struct Entry { FrontPage page; int selected; };
    std::vector<Entry> m_stack;
    int m_movePlayer = 0;
};
