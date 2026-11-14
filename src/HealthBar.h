#pragma once
#include <SFML/Graphics.hpp>

class HealthBar {
public:
    HealthBar(sf::Vector2f pos, sf::Vector2f size, bool fillFromRight);

    void reset();
    void update(float dt, int health, int maxHealth);
    void draw(sf::RenderTarget& target) const;

private:
    sf::Vector2f m_pos;
    sf::Vector2f m_size;
    bool m_fromRight;
    float m_current = 1.f;   // real health (0..1)
    float m_chip = 1.f;      // yellow "damage just taken" part
};
