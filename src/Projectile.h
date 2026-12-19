#pragma once
#include <SFML/Graphics.hpp>
#include <cmath>
#include "Config.h"

// A fireball flying across the stage. Plain data: Game moves it and checks hits.
struct Projectile {
    float x = 0.f, y = 0.f;   // centre
    float vx = 0.f;
    int   facing = 1;
    int   owner = 0;          // 0 = player 1, 1 = player 2
    float time = 0.f;         // age, drives the animation
    float emit = 0.f;         // trail particle spawn accumulator (VFX)
    bool  alive = true;
    float baseY = 0.f, waveAmplitude = 0.f;
    float size = Config::FIREBALL_SIZE;   // on-screen height of the fireball (IORI's is bigger)

    void advance(float dt) {
        x += vx * dt;
        time += dt;
        y = baseY + waveAmplitude * std::sin(time * 9.f);
    }

    sf::FloatRect box() const {
        const float s = size * 0.7f;
        return sf::FloatRect(sf::Vector2f(x - s / 2.f, y - s / 2.f), sf::Vector2f(s, s));
    }
};
