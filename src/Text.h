#pragma once
#include <SFML/Graphics.hpp>
#include <string>

enum class Align { Left, Center, Right };

// Text with a black outline, used by the HUD and the menus.
inline void drawText(sf::RenderTarget& target, const sf::Font& font, const std::string& s, unsigned size,
                     float x, float y, sf::Color color, Align align = Align::Center) {
    sf::Text t(font, s, size);
    t.setFillColor(color);
    t.setOutlineColor(sf::Color::Black);
    t.setOutlineThickness(2.f);
    const sf::FloatRect b = t.getLocalBounds();
    float ox = b.position.x;
    if (align == Align::Center) ox += b.size.x / 2.f;
    else if (align == Align::Right) ox += b.size.x;
    t.setOrigin(sf::Vector2f(ox, 0.f));
    t.setPosition(sf::Vector2f(x, y));
    target.draw(t);
}
