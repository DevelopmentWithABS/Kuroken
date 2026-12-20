#pragma once
#include <cstddef>
#include <random>
#include "Controller.h"
#include <SFML/System.hpp>

// A computer opponent. It looks at the other fighter and produces the same Input a keyboard would.
// level 1 = easy (slow to react, rarely blocks), 2 = normal, 3 = hard (fast, blocks and anti-airs a lot).
class CpuController : public Controller {
public:
    explicit CpuController(int level);
    Input poll(const Fighter& self, const Fighter& opponent) override;

private:
    enum class Plan { Wait, Approach, Retreat, Crouch };

    float chance(float easy, float normal, float hard) const;   // value for the current level
    float rand01();
    float randRange(float a, float b);
    void  think(const Fighter& self, const Fighter& opp, Input& in);

    int m_level;
    std::mt19937 m_rng;
    sf::Clock m_clock;
    Plan m_plan = Plan::Wait;
    float m_planTimer = 0.f;     // time until the next decision
    float m_blockTimer = 0.f;    // keep guarding for this long
    bool m_reactionRolled = false;
    bool m_planRun = false;
    bool m_airRolled = false;    // already decided about an air attack during this jump
    std::size_t m_comboAttempt = 0;
};
