#pragma once
#include <SFML/Graphics.hpp>
#include <array>
#include <cmath>
#include <filesystem>
#include <string>
#include "Config.h"

// Artwork-driven title menu. Uses the existing Game event/render loop.
class TitleArtwork {
public:
    enum class Result { None, Easy, Normal, Hard, Versus, Exit };
    bool load(const std::filesystem::path& root = "assets/menu") {
        m_ready = loadTexture(m_background, root / "menu.png") &&
                  loadTexture(m_inactiveFirst, root / "inactive_first.png");
        for (int i = 0; i < 4; ++i)
            m_ready = loadTexture(m_highlights[i], root / ("active_" + std::to_string(i + 1) + ".png")) && m_ready;
        for (int i = 0; i < 3; ++i)
            m_ready = loadTexture(m_difficulty[i], root / ("difficulty_" + std::to_string(i) + ".jpg")) && m_ready;
        m_ready = loadTexture(m_instructions, root / "how_to_play.jpg") && m_ready;
        m_ready = loadTexture(m_credits, root / "credits.jpg") && m_ready;
        reset();
        return m_ready;
    }
    bool ready() const { return m_ready; }
    bool onMain() const { return m_page == Page::Main; }
    void reset() { m_page = Page::Main; m_selected = 0; m_level = 0; m_time = 0.f; }
    void update(float dt) { m_time += dt; }
    bool move(int direction) {
        if (m_page == Page::Main) { m_selected = (m_selected + direction + 5) % 5; return true; }
        if (m_page == Page::Difficulty) { m_level = (m_level + direction + 3) % 3; return true; }
        return false;
    }
    Result confirm() {
        if (m_page == Page::Difficulty) {
            constexpr std::array<Result, 3> results{Result::Easy, Result::Normal, Result::Hard};
            return results[m_level];
        }
        if (m_page != Page::Main) return Result::None;
        switch (m_selected) {
            case 0: m_page = Page::Difficulty; m_level = 0; break;
            case 1: return Result::Versus;
            case 2: m_page = Page::Instructions; break;
            case 3: m_page = Page::Credits; break;
            case 4: return Result::Exit;
        }
        return Result::None;
    }
    Result back() {
        if (m_page == Page::Main) return Result::Exit;
        m_page = Page::Main;
        return Result::None;
    }
    bool hover(sf::Vector2f point, bool& changed) {
        changed = false;
        const float x = point.x * 1648.f / Config::WIN_W;
        const float y = point.y * 928.f / Config::WIN_H;
        if (m_page == Page::Main && x >= 48.f && x <= 675.f) {
            for (int i = 0; i < 5; ++i) {
                if (y >= rowTop[i] && y < rowTop[i] + rowHeight[i]) {
                    changed = m_selected != i; m_selected = i; return true;
                }
            }
        } else if (m_page == Page::Difficulty && x >= 45.f && x <= 675.f) {
            for (int i = 0; i < 3; ++i) {
                const float top = 423.f + 93.f * i;
                if (y >= top && y < top + 70.f) {
                    changed = m_level != i; m_level = i; return true;
                }
            }
        }
        return false;
    }
    void draw(sf::RenderTarget& target, const sf::Font& font) const {
        if (!m_ready) return;
        switch (m_page) {
            case Page::Main:
                drawTexture(target, m_background);
                if (m_selected != 0) {
                    drawTexture(target, m_inactiveFirst, std::round(48.f * sx), std::round(rowTop[0] * sy));
                    drawTexture(target, m_highlights[m_selected - 1], std::round(48.f * sx), std::round(rowTop[m_selected] * sy));
                }
                break;
            case Page::Difficulty: drawTexture(target, m_difficulty[m_level]); break;
            case Page::Instructions: drawTexture(target, m_instructions); break;
            case Page::Credits:
                drawTexture(target, m_credits);
                drawCredits(target, font);
                break;
        }
        drawEmbers(target);
    }
private:
    enum class Page { Main, Difficulty, Instructions, Credits };
    static constexpr float Width = 1672.f, Height = 941.f;
    static constexpr float sx = Width / 1648.f, sy = Height / 928.f;
    static constexpr std::array<float, 5> rowTop{318.f, 416.f, 493.f, 571.f, 648.f};
    static constexpr std::array<float, 5> rowHeight{96.f, 78.f, 78.f, 78.f, 78.f};
    static constexpr float scaleX = Config::WIN_W / Width, scaleY = Config::WIN_H / Height;
    sf::Texture m_background, m_inactiveFirst;
    std::array<sf::Texture, 4> m_highlights;
    std::array<sf::Texture, 3> m_difficulty;
    sf::Texture m_instructions, m_credits;
    Page m_page = Page::Main;
    int m_selected = 0, m_level = 0;
    float m_time = 0.f;
    bool m_ready = false;
    static bool loadTexture(sf::Texture& texture, const std::filesystem::path& path) {
        if (!texture.loadFromFile(path)) return false;
        texture.setSmooth(true); return true;
    }
    static void drawTexture(sf::RenderTarget& t, const sf::Texture& texture, float x = 0.f, float y = 0.f) {
        sf::Sprite sprite(texture);
        sprite.setPosition({x * scaleX, y * scaleY});
        sprite.setScale({scaleX, scaleY});
        t.draw(sprite);
    }
    static void drawCredits(sf::RenderTarget& t, const sf::Font& font) {
        // Cover the placeholder on the credits artwork, keeping the title,
        // project label and keyboard instructions visible.
        sf::RectangleShape panel({676.f * scaleX, 222.f * scaleY});
        panel.setPosition({58.f * scaleX, 579.f * scaleY});
        panel.setFillColor(sf::Color(13, 7, 7));
        t.draw(panel);

        constexpr std::array<const char*, 5> names{{
            "Raja Abdullah Bin Shahid", "Nittin Chughani", "Musab Saeed",
            "Taqi Tahir", "Saba Sehr"
        }};
        for (std::size_t i = 0; i < names.size(); ++i) {
            const float y = 585.f + 41.f * static_cast<float>(i);
            sf::Text number(font, std::to_string(i + 1) + ".", 26);
            number.setFillColor(sf::Color(255, 196, 93));
            number.setScale({scaleX, scaleY});
            number.setPosition({71.f * scaleX, y * scaleY});
            t.draw(number);
            sf::Text name(font, names[i], 26);
            name.setFillColor(sf::Color(242, 222, 183));
            name.setScale({scaleX, scaleY});
            name.setPosition({116.f * scaleX, y * scaleY});
            t.draw(name);
        }
    }
    void drawEmbers(sf::RenderTarget& t) const {
        for (int i = 0; i < 24; ++i) {
            const float phase = static_cast<float>(i);
            const float x = 805.f + std::fmod(phase * 173.1f + m_time * (4.f + i % 5), 830.f);
            const float y = 80.f + std::fmod(std::fmod(phase * 83.7f - m_time * (12.f + i % 7), 740.f) + 740.f, 740.f);
            const float opacity = .5f + .5f * std::sin(m_time * 2.f + phase * 1.8f);
            sf::CircleShape particle((.9f + static_cast<float>(i % 3) * .65f) * scaleX);
            particle.setPosition({x * scaleX, y * scaleY});
            particle.setFillColor(sf::Color(255, 165, 63, static_cast<unsigned char>(opacity * 155.f)));
            t.draw(particle);
        }
    }
};
