#include "HealthBar.h"
#include <algorithm>

HealthBar::HealthBar(sf::Vector2f pos, sf::Vector2f size, bool fillFromRight)
    : m_pos(pos), m_size(size), m_fromRight(fillFromRight) {}

void HealthBar::reset() { m_current = m_chip = 1.f; }

void HealthBar::update(float dt, int health, int maxHealth) {
    m_current = static_cast<float>(health) / static_cast<float>(maxHealth);
    if (m_chip > m_current) m_chip = std::max(m_current, m_chip - 0.5f * dt);
    else m_chip = m_current;
}

void HealthBar::draw(sf::RenderTarget& target) const {
    sf::RectangleShape back(m_size);
    back.setPosition(m_pos);
    back.setFillColor(sf::Color(40, 40, 40));
    back.setOutlineColor(sf::Color::White);
    back.setOutlineThickness(3.f);
    target.draw(back);

    auto part = [&](float fraction, sf::Color color) {
        const float w = m_size.x * fraction;
        sf::RectangleShape r(sf::Vector2f(w, m_size.y));
        r.setFillColor(color);
        r.setPosition(sf::Vector2f(m_fromRight ? m_pos.x + m_size.x - w : m_pos.x, m_pos.y));
        target.draw(r);
    };
    part(m_chip, sf::Color(230, 200, 40));
    part(m_current, m_current > 0.3f ? sf::Color(60, 200, 60) : sf::Color(220, 50, 50));
}
