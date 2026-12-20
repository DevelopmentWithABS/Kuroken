#include "CpuController.h"
#include "Config.h"
#include "Fighter.h"
#include <algorithm>
#include <cmath>

CpuController::CpuController(int level)
    : m_level(std::clamp(level, 1, 3)), m_rng(std::random_device{}()) {}

float CpuController::rand01() { return std::uniform_real_distribution<float>(0.f, 1.f)(m_rng); }
float CpuController::randRange(float a, float b) { return a + (b - a) * rand01(); }

float CpuController::chance(float easy, float normal, float hard) const {
    return m_level == 1 ? easy : (m_level == 2 ? normal : hard);
}

Input CpuController::poll(const Fighter& self, const Fighter& opp) {
    const float dt = std::min(m_clock.restart().asSeconds(), 0.05f);
    m_planTimer -= dt;
    m_blockTimer -= dt;

    Input in;
    if (self.comboStep() == 0) m_comboAttempt = 0;
    if (const auto next = self.nextComboButton(); next && m_comboAttempt != self.comboStep()) {
        m_comboAttempt = self.comboStep();
        if (rand01() < chance(0.20f, 0.55f, 0.85f)) {
            if (*next == ChainButton::Punch) in.punch = true;
            else in.kick = true;
            return in;
        }
    }
    const float dx = opp.x() - self.x();
    const float dist = std::fabs(dx);
    const int toward = dx >= 0.f ? 1 : -1;

    // 1) React to an incoming attack: sometimes guard for a moment.
    if (opp.isAttacking() && dist < 260.f) {
        if (!m_reactionRolled) {
            m_reactionRolled = true;
            if (rand01() < chance(0.15f, 0.45f, 0.80f)) m_blockTimer = randRange(0.35f, 0.6f);
        }
    } else {
        m_reactionRolled = false;
    }
    if (m_blockTimer > 0.f) { in.block = true; return in; }

    // 1b) In the air, close to the opponent: sometimes attack (jump-in). Decided once per jump.
    if (self.state() == State::Jump) {
        if (!m_airRolled && dist < 230.f && self.y() < Config::GROUND_Y - Config::AIR_MOVE_MIN_HEIGHT - 20.f) {
            m_airRolled = true;
            if (rand01() < chance(0.25f, 0.55f, 0.80f)) {
                const bool kick = rand01() < 0.5f;
                (kick ? in.kick : in.punch) = true;
            }
        }
    } else {
        m_airRolled = false;
    }

    // 2) Decide what to do next (only every now and then -> easy CPU is slower to think).
    if (m_planTimer <= 0.f) think(self, opp, in);

    // 3) Carry out the current plan.
    switch (m_plan) {
        case Plan::Approach:
            (toward > 0 ? in.right : in.left) = true;
            in.run = m_planRun;
            break;
        case Plan::Retreat:
            (toward > 0 ? in.left : in.right) = true;
            break;
        case Plan::Crouch:
            in.down = true;
            if (dist < 150.f && rand01() < chance(0.004f, 0.008f, 0.014f))    // crouching and close: low punch / kick
                (rand01() < 0.5f ? in.kick : in.punch) = true;
            break;
        case Plan::Wait:
            break;
    }
    return in;
}

void CpuController::think(const Fighter& self, const Fighter& opp, Input& in) {
    const float dx = opp.x() - self.x();
    const float dist = std::fabs(dx);
    const int toward = dx >= 0.f ? 1 : -1;
    const bool oppAirborne = opp.y() < Config::GROUND_Y - 70.f;
    const float r = rand01();

    m_planTimer = randRange(chance(0.55f, 0.28f, 0.12f), chance(0.9f, 0.5f, 0.3f));
    m_plan = Plan::Wait;
    m_planRun = false;

    // Anti-air: an opponent jumping at us in range -> uppercut
    if (oppAirborne && dist < 240.f && self.uppercutReady() && rand01() < chance(0.2f, 0.55f, 0.9f)) {
        in.special2 = true;
        m_planTimer = 0.6f;
        return;
    }

    if (dist > 430.f) {                                        // far away
        if (self.fireballReady() && r < chance(0.15f, 0.30f, 0.45f)) {
            in.special1 = true;
            m_planTimer = 0.7f;
        } else if (r < 0.9f) {
            m_plan = Plan::Approach;
            m_planRun = rand01() < chance(0.2f, 0.5f, 0.7f);
            m_planTimer = randRange(0.4f, 0.9f);
        } else {
            in.jump = true;                                    // jump towards the opponent
            (toward > 0 ? in.right : in.left) = true;
        }
    } else if (dist > 175.f) {                                 // middle range
        if (r < 0.55f)      { m_plan = Plan::Approach; m_planTimer = randRange(0.2f, 0.5f); }
        else if (r < 0.68f) { in.jump = true; (toward > 0 ? in.right : in.left) = true; }
        else if (r < 0.80f && self.fireballReady()) { in.special1 = true; m_planTimer = 0.7f; }
        else if (r < 0.88f) { m_plan = Plan::Crouch; m_planTimer = randRange(0.3f, 0.6f); }
        else                { m_plan = Plan::Wait; }
    } else {                                                   // close: fight
        if (r < 0.32f)      { in.punch = true;  m_planTimer = randRange(0.25f, 0.5f);
                              if (m_level > 1 && self.specialReady() && rand01() < chance(0.f, 0.2f, 0.4f)) in.specialPunch = true; }
        else if (r < 0.52f) { in.kick = true;   m_planTimer = randRange(0.3f, 0.6f);
                              if (m_level > 1 && self.specialReady() && rand01() < chance(0.f, 0.2f, 0.4f)) in.specialKick = true; }
        else if (r < 0.62f && self.uppercutReady() && m_level > 1) { in.special2 = true; m_planTimer = 0.7f; }
        else if (r < 0.74f) { m_blockTimer = randRange(0.3f, 0.6f); }
        else if (r < 0.88f) { m_plan = Plan::Retreat; m_planTimer = randRange(0.25f, 0.5f); }
        else                { m_plan = Plan::Crouch; m_planTimer = randRange(0.3f, 0.5f); }
    }
}
