#include "Game.h"
#include "Config.h"
#include "CpuController.h"
#include "HumanController.h"
#include "InputState.h"
#include "Utils.h"
#include "NaturalSort.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <optional>
#include <random>
#include <stdexcept>

namespace {
    std::mt19937& rng() {
        static std::mt19937 r{std::random_device{}()};
        return r;
    }

    // ---- VFX helpers ----
    float rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng()); }

    sf::Color mixColor(sf::Color a, sf::Color b, float t) {
        auto ch = [t](std::uint8_t x, std::uint8_t y) { return static_cast<std::uint8_t>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t); };
        return sf::Color(ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b));
    }

    sf::Color withAlpha(sf::Color c, float a) {
        c.a = static_cast<std::uint8_t>(255.f * std::clamp(a, 0.f, 1.f));
        return c;
    }

    // Flame colours of a character's fireball (core = hottest, outer = edge of the flame).
    struct FlameColors { sf::Color core, mid, outer; };
    FlameColors flameColors(const std::string& name) {
        std::string n = name;
        for (char& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (n == "IORI") return { sf::Color(255, 225, 255), sf::Color(200, 90, 255), sf::Color(110, 30, 210) };   // purple flames
        return { sf::Color(255, 250, 205), sf::Color(255, 170, 40), sf::Color(225, 60, 20) };                    // orange flames
    }

    constexpr std::size_t MAX_PARTICLES = 1400;
}

Game::Game()
    : m_window(sf::VideoMode(sf::Vector2u(static_cast<unsigned>(Config::WIN_W), static_cast<unsigned>(Config::WIN_H))),
               "KUROKEN", sf::Style::Titlebar | sf::Style::Close),
      m_bar1(sf::Vector2f(40.f, 40.f), sf::Vector2f(520.f, 32.f), false),
      m_bar2(sf::Vector2f(Config::WIN_W - 40.f - 520.f, 40.f), sf::Vector2f(520.f, 32.f), true) {

    m_window.setFramerateLimit(60);
    Controls::get().load();                 // controls.cfg (keys / gamepad), defaults if there is none

    if (!loadFont())
        throw std::runtime_error("Could not load a font. Copy any .ttf file to assets/font.ttf");

    m_worldW = Config::WIN_W;
    scanCharacters();
    if (m_characters.empty())
        throw std::runtime_error("No characters found. Put them in assets/characters/<NAME>/idle/1.png ...");
    scanStages();

    m_sound.loadAll();
    m_sound.playMusic();
    m_menu.setSound(&m_sound);
    m_menu.open(m_characters, m_stageNames);
    m_state = GameState::Menu;
}

bool Game::loadFont() {
    const char* candidates[] = {
        "assets/font.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf"
    };
    for (const char* path : candidates)
        if (m_font.openFromFile(path)) return true;
    return false;
}

// ------------------------------------------------------------------ main loop

void Game::run() {
    sf::Clock clock;
    while (m_window.isOpen()) {
        const float dt = std::min(clock.restart().asSeconds(), 0.05f);
        handleEvents();
        update(dt);
        render();
    }
}

void Game::handleEvents() {
    while (const std::optional<sf::Event> event = m_window.pollEvent()) {
        if (event->is<sf::Event::Closed>()) m_window.close();
        // every key press / release goes to InputState: the fight reads keys from there as well as by polling,
        // so a quick tap between two frames is not lost
        if (const auto* up = event->getIf<sf::Event::KeyReleased>()) InputState::get().onReleased(up->code);
        if (event->is<sf::Event::FocusLost>()) InputState::get().clearAll();
        if (const auto* down = event->getIf<sf::Event::KeyPressed>()) InputState::get().onPressed(down->code);
        const auto* key = event->getIf<sf::Event::KeyPressed>();
        if (!key) continue;

        // F3 = controls screen (works in the menu and in a fight). While it is open it takes every key.
        if (key->code == sf::Keyboard::Key::F3) {
            m_controlsScreen.toggle();
            InputState::get().clearLatches();
            continue;
        }
        if (m_controlsScreen.isOpen()) {
            m_controlsScreen.handleKey(key->code);
            InputState::get().clearLatches();
            continue;
        }

        if (key->code == sf::Keyboard::Key::M) m_sound.toggleMute();

        if (m_state == GameState::Menu) {
            if (m_menu.handleKey(key->code)) beginMatch();
            if (m_menu.quitRequested()) m_window.close();
            continue;
        }

        switch (key->code) {
            case sf::Keyboard::Key::Escape:    returnToMenu(); break;
            case sf::Keyboard::Key::F1:        m_debug = !m_debug; break;
            case sf::Keyboard::Key::F2:        m_inputDebug = !m_inputDebug; break;
            case sf::Keyboard::Key::Tab:
                if (!m_stagePaths.empty()) loadBackground((m_stageIndex + 1) % m_stagePaths.size());
                break;
            case sf::Keyboard::Key::Enter:     if (m_state == GameState::MatchOver) startMatch(); break;
            case sf::Keyboard::Key::Backspace: if (m_state == GameState::MatchOver) returnToMenu(); break;
            default: break;
        }
    }
}

// ------------------------------------------------------------------ match flow

void Game::createFighters(const MatchSetup& s) {
    m_vsCpu = s.vsCpu;
    m_cpuLevel = s.cpuLevel;

    std::unique_ptr<Controller> c2;
    if (s.vsCpu) c2 = std::make_unique<CpuController>(s.cpuLevel);
    else         c2 = std::make_unique<HumanController>(1);

    // true = the drawings face right. Use false for a character that faces left.
    m_p1 = std::make_unique<Fighter>(s.p1, std::make_unique<HumanController>(0), true);
    m_p2 = std::make_unique<Fighter>(s.p2, std::move(c2), true);
    m_p1->setPlaceholderColor(sf::Color(70, 120, 220));
    m_p2->setPlaceholderColor(sf::Color(220, 90, 70));
    m_p1->setSound(&m_sound);
    m_p2->setSound(&m_sound);
    m_p1->loadAnimations();
    m_p2->loadAnimations();
}

void Game::beginMatch() {
    const MatchSetup s = m_menu.setup();
    m_roundsToWin = s.roundsToWin;
    m_roundTime = s.roundTime;
    createFighters(s);
    if (!m_stagePaths.empty()) {
        const std::size_t idx = s.stage >= 0
            ? static_cast<std::size_t>(s.stage)
            : std::uniform_int_distribution<std::size_t>(0, m_stagePaths.size() - 1)(rng());
        loadBackground(idx);
    }
    startMatch();
}

void Game::returnToMenu() {
    m_projectiles.clear();
    m_sparks.clear();
    m_menu.goToTitle();
    m_state = GameState::Menu;
}

void Game::startMatch() {
    m_wins1 = m_wins2 = 0;
    m_round = 1;
    m_replay = false;
    startRound();
}

void Game::startRound() {
    // Start in the middle of the stage, 40% of the screen width apart
    const float mid = m_worldW * 0.5f;
    m_p1->resetForRound(mid - Config::WIN_W * 0.20f, +1);
    m_p2->resetForRound(mid + Config::WIN_W * 0.20f, -1);
    updateCamera();
    applyFighterBounds();
    m_bar1.reset();
    m_bar2.reset();
    m_projectiles.clear();
    m_sparks.clear();
    m_combo[0] = m_combo[1] = 0;
    m_streak[0] = m_streak[1] = 0;
    m_streakTimer[0] = m_streakTimer[1] = 0.f;
    m_auraAcc[0] = m_auraAcc[1] = 0.f;
    m_particles.clear();
    m_rings.clear();
    m_wasAirborne[0] = m_wasAirborne[1] = false;
    m_runAcc[0] = m_runAcc[1] = 0.f;
    m_hitStop = m_shake = 0.f;
    m_roundTimer = m_roundTime;
    m_cornerTime[0] = m_cornerTime[1] = 0.f;
    m_replay = false;
    m_fightSoundPlayed = false;
    m_state = GameState::RoundIntro;
    m_stateTimer = 0.f;
}

void Game::update(float dt) {
    if (!m_window.hasFocus()) return;     // pause when the window is not active
    if (m_controlsScreen.isOpen()) return; // F3 screen: the game waits
    m_sound.update();

    if (m_state == GameState::Menu) { m_menu.update(dt); return; }

    // effects keep running while the fight is frozen by a hit
    m_shake = std::max(0.f, m_shake - 60.f * dt);
    for (Spark& s : m_sparks) s.age += dt;
    m_sparks.erase(std::remove_if(m_sparks.begin(), m_sparks.end(), [](const Spark& s) { return s.age > 0.25f; }), m_sparks.end());
    for (Particle& p : m_particles) {                     // particles move, slow down and fade
        p.vel.y += p.gravity * dt;
        if (p.drag > 0.f) p.vel *= std::max(0.f, 1.f - p.drag * dt);
        p.pos += p.vel * dt;
        p.life -= dt;
    }
    for (Ring& r : m_rings) r.age += dt;
    m_rings.erase(std::remove_if(m_rings.begin(), m_rings.end(), [](const Ring& r) { return r.age > r.maxAge; }), m_rings.end());
    m_particles.erase(std::remove_if(m_particles.begin(), m_particles.end(), [](const Particle& p) { return p.life <= 0.f; }), m_particles.end());

    if (m_hitStop > 0.f) {                                 // hit-stop: freeze the whole fight for a moment
        m_hitStop -= dt;
        const bool fighting = (m_state == GameState::Fighting);
        m_p1->sampleInput(*m_p2, fighting);                // ...but keep listening: no key press is lost while frozen
        m_p2->sampleInput(*m_p1, fighting);
        return;
    }

    m_stateTimer += dt;

    // dust: landing from a jump, hitting the floor after a knockdown, running and sliding
    for (int i = 0; i < 2; ++i) {
        const Fighter& f = (i == 0) ? *m_p1 : *m_p2;
        const bool air = f.y() < Config::GROUND_Y - 1.f;
        if (m_wasAirborne[i] && !air) {
            const bool hard = (f.state() == State::Knockdown || f.state() == State::KO);
            const int n = hard ? 7 : 4;
            const float k = hard ? 1.5f : 1.f;
            spawnDust(f.x() - 25.f, Config::GROUND_Y, -1, n, k);
            spawnDust(f.x() + 25.f, Config::GROUND_Y, +1, n, k);
            if (hard) m_shake = std::max(m_shake, 4.f);
        }
        m_wasAirborne[i] = air;
        if (!air && (f.state() == State::Run || f.state() == State::CrouchSlide)) {
            m_runAcc[i] += (f.state() == State::Run ? 14.f : 22.f) * dt;
            const int n = static_cast<int>(m_runAcc[i]);
            m_runAcc[i] -= static_cast<float>(n);
            if (n > 0) spawnDust(f.x() - static_cast<float>(f.facing()) * 30.f, Config::GROUND_Y, -f.facing(), n, 0.55f);
        } else {
            m_runAcc[i] = 0.f;
        }
    }

    // hit streak: runs out after a gap without hits; the power aura grows with every hit above the start value
    for (int i = 0; i < 2; ++i) {
        if (m_streak[i] > 0) {
            m_streakTimer[i] -= dt;
            if (m_streakTimer[i] <= 0.f) { m_streak[i] = 0; m_streakTimer[i] = 0.f; }
        }
        const int level = m_streak[i] - Config::STREAK_POWER_START;
        if (level > 0 && m_state == GameState::Fighting) {
            m_auraAcc[i] += (25.f + 12.f * static_cast<float>(std::min(level, Config::STREAK_FULL_AURA))) * dt;
            const int n = static_cast<int>(m_auraAcc[i]);
            m_auraAcc[i] -= static_cast<float>(n);
            spawnPowerParticles(i == 0 ? *m_p1 : *m_p2, level, n);
        }
    }
    if (m_background) m_background->update(dt);
    const bool fighting = (m_state == GameState::Fighting);
    if (!fighting) InputState::get().clearLatches();      // presses from the menu / round intro must not fire at the start

    applyFighterBounds();
    m_p1->update(dt, *m_p2, fighting);
    m_p2->update(dt, *m_p1, fighting);
    separateFighters(dt);
    updateCamera(dt);

    // a combo ends when the victim is no longer in hit-stun
    if (m_p2->state() != State::Hit) m_combo[0] = 0;
    if (m_p1->state() != State::Hit) m_combo[1] = 0;

    m_bar1.update(dt, m_p1->health(), Config::MAX_HEALTH);
    m_bar2.update(dt, m_p2->health(), Config::MAX_HEALTH);

    switch (m_state) {
        case GameState::RoundIntro:
            if (!m_fightSoundPlayed && m_stateTimer >= 1.2f) { m_fightSoundPlayed = true; m_sound.play("fight"); }
            if (m_stateTimer >= 2.2f) { m_state = GameState::Fighting; m_stateTimer = 0.f; }
            break;

        case GameState::Fighting:
            resolveAttacks();
            updateProjectiles(dt);
            if (m_roundTime > 0.f) m_roundTimer -= dt;      // infinite time: the clock does not run
            if (m_p1->isDead() || m_p2->isDead() || (m_roundTime > 0.f && m_roundTimer <= 0.f)) finishRound();
            break;

        case GameState::RoundOver:
            if (m_stateTimer >= 3.f) {
                if (m_wins1 >= m_roundsToWin || m_wins2 >= m_roundsToWin) {
                    m_headline = (m_wins1 > m_wins2 ? m_p1->name() : m_p2->name()) + " WINS THE MATCH!";
                    m_subline = "ENTER: play again    BACKSPACE: menu    ESC: menu";
                    m_state = GameState::MatchOver;
                    m_stateTimer = 0.f;
                } else {
                    if (!m_replay) ++m_round;
                    startRound();
                }
            }
            break;

        case GameState::MatchOver:
        case GameState::Menu:
            break;
    }
}

// ------------------------------------------------------------------ fighting

// One hit lands: damage (reduced inside a combo), sound, spark, hit-stop, shake, combo counter.
void Game::applyHit(Fighter& attacker, Fighter& victim, int attackerIndex,
                    const AttackData& attack, const sf::FloatRect& hitArea) {
    const bool inCombo = (victim.state() == State::Hit);              // victim is still stunned from the last hit
    int& combo = m_combo[attackerIndex];
    combo = inCombo ? combo + 1 : 1;

    const float steps = static_cast<float>(combo - 1);
    AttackData d = attack;
    d.damage = std::max(1, static_cast<int>(std::lround(attack.damage * std::max(Config::COMBO_MIN_SCALE, 1.f - Config::COMBO_DAMAGE_STEP * steps))));
    d.hitStun = attack.hitStun * std::max(0.5f, 1.f - Config::COMBO_STUN_STEP * steps);

    // Hit streak power: above STREAK_POWER_START hits every extra hit makes the attacker stronger
    const int nextStreak = m_streak[attackerIndex] + 1;
    const float power = std::min(Config::STREAK_POWER_MAX,
        1.f + Config::STREAK_POWER_STEP * static_cast<float>(std::max(0, nextStreak - Config::STREAK_POWER_START)));
    d.damage = std::max(1, static_cast<int>(std::lround(static_cast<float>(d.damage) * power)));

    const HitResult result = victim.takeHit(d, attacker.facing());
    attacker.markHitDelivered();

    Spark spark;
    spark.pos = sf::Vector2f(hitArea.position.x + hitArea.size.x / 2.f, hitArea.position.y + hitArea.size.y / 2.f);

    if (result == HitResult::Blocked) {
        combo = 0;
        spark.blocked = true;
        m_sound.play("block");
        m_hitStop = std::max(m_hitStop, Config::HIT_STOP_BLOCK);
        spawnHitBurst(spark.pos, attacker.facing(), true, false);
    } else {
        const bool heavy = (attack.damage >= 12 || attack.knockdown);
        // impact sound: the right one for the move that landed (fireball / kick / punch)
        const bool isFireball = (&attack == &Fighter::fireballAttack());
        // light / medium / heavy depends on the move itself (not on the combo-reduced damage)
        const char* tier = (attack.damage >= 15 || attack.knockdown) ? "heavy" : (attack.damage >= 10 ? "medium" : "light");
        if (isFireball)                         m_sound.play("fireball_hit");
        else if (isKickState(attacker.state())) m_sound.play(std::string("kick_hit_") + tier);
        else                                    m_sound.play(std::string("punch_hit_") + tier);
        m_hitStop = std::max(m_hitStop, victim.isDead() ? Config::HIT_STOP_KO : Config::HIT_STOP);
        m_shake = std::max(m_shake, victim.isDead() ? Config::SHAKE_KO : (heavy ? Config::SHAKE_HEAVY : Config::SHAKE_HIT));
        if (victim.isDead()) m_sound.play("ko");
        spawnHitBurst(spark.pos, attacker.facing(), false, heavy);
        if (victim.isDead()) {                                      // KO: a second burst and a big shockwave
            spawnHitBurst(spark.pos, attacker.facing(), false, true);
            Ring r; r.pos = spark.pos; r.maxAge = 0.55f; r.radius = 220.f; r.thickness = 14.f; r.color = sf::Color(255, 240, 180);
            m_rings.push_back(r);
            Ring flash; flash.pos = spark.pos; flash.maxAge = 0.22f; flash.radius = 110.f; flash.color = sf::Color(255, 255, 255); flash.filled = true;
            m_rings.push_back(flash);
        }
        m_streak[attackerIndex] = nextStreak;                       // counts up while he keeps hitting
        m_streakTimer[attackerIndex] = Config::STREAK_GAP_TIME;
        m_streak[1 - attackerIndex] = 0;                            // the one who got hit loses his own streak
        m_streakTimer[1 - attackerIndex] = 0.f;
        if (nextStreak > Config::STREAK_POWER_START)                // power-up burst on every boosted hit
            spawnPowerParticles(attacker, nextStreak - Config::STREAK_POWER_START, 16);
    }
    m_sparks.push_back(spark);
}

void Game::resolveAttacks() {
    // Check both attacks first, then apply -> trades are fair (no player advantage)
    const AttackData* a1 = m_p1->activeAttack();
    const AttackData* a2 = m_p2->activeAttack();
    const sf::FloatRect box1 = m_p1->attackBox();
    const sf::FloatRect box2 = m_p2->attackBox();
    const std::optional<sf::FloatRect> area1 = a1 ? box1.findIntersection(m_p2->hurtbox()) : std::nullopt;
    const std::optional<sf::FloatRect> area2 = a2 ? box2.findIntersection(m_p1->hurtbox()) : std::nullopt;

    if (area1) applyHit(*m_p1, *m_p2, 0, *a1, *area1);
    if (area2) applyHit(*m_p2, *m_p1, 1, *a2, *area2);
}

void Game::updateProjectiles(float dt) {
    // new fireballs
    Projectile spawn;
    if (m_p1->takeFireball(spawn)) { spawn.owner = 0; m_projectiles.push_back(spawn); spawnFireballCast(spawn, m_p1->name()); }
    if (m_p2->takeFireball(spawn)) { spawn.owner = 1; m_projectiles.push_back(spawn); spawnFireballCast(spawn, m_p2->name()); }

    // tell each fighter whether an enemy fireball is coming at them (back key then blocks it)
    {
        bool threat[2] = {false, false};
        for (const Projectile& p : m_projectiles) {
            const int victimIdx = (p.owner == 0) ? 1 : 0;
            const Fighter& v = victimIdx == 0 ? *m_p1 : *m_p2;
            const float dx = v.x() - p.x;
            if (p.alive && dx * p.vx > 0.f && std::abs(dx) < 400.f) threat[victimIdx] = true;
        }
        m_p1->setProjectileThreat(threat[0]);
        m_p2->setProjectileThreat(threat[1]);
    }

    for (Projectile& p : m_projectiles) {
        p.x += p.vx * dt;
        p.time += dt;
        Fighter& owner = (p.owner == 0) ? *m_p1 : *m_p2;
        Fighter& victim = (p.owner == 0) ? *m_p2 : *m_p1;
        spawnFireballTrail(p, dt, owner.name());
        if (const auto area = p.box().findIntersection(victim.hurtbox())) {
            applyHit(owner, victim, p.owner, Fighter::fireballAttack(), *area);
            spawnFireballExplosion(sf::Vector2f(p.x, p.y), p.size, owner.name());
            p.alive = false;
        } else if (p.x < -120.f || p.x > m_worldW + 120.f) {
            p.alive = false;
        }
    }
    m_projectiles.erase(std::remove_if(m_projectiles.begin(), m_projectiles.end(),
                        [](const Projectile& p) { return !p.alive; }), m_projectiles.end());
}

void Game::updateCamera(float dt) {
    // Like King of Fighters / Street Fighter: the screen follows the middle point of the two
    // fighters, but never shows anything outside the stage.
    // The camera is SMOOTHED (it eases towards the middle point instead of copying it every frame):
    // when a fighter jumps / kicks over to the other side, or gets pushed, the middle point makes
    // sudden jumps - copying them directly made the whole screen and the background flicker.
    const float mid = (m_p1->x() + m_p2->x()) * 0.5f;
    const float maxCam = std::max(0.f, m_worldW - Config::WIN_W);
    const float target = std::clamp(mid - Config::WIN_W * 0.5f, 0.f, maxCam);
    if (dt < 0.f) m_camXf = target;                                    // new round / new stage: no sliding
    else          m_camXf += (target - m_camXf) * (1.f - std::exp(-Config::CAMERA_SMOOTHING * dt));
    m_camXf = std::clamp(m_camXf, 0.f, maxCam);
    m_camX = std::round(m_camXf);                                      // whole pixels = no shimmer
}

void Game::applyFighterBounds() {
    // A fighter may go anywhere on the stage as long as he stays on the screen
    // (so the fighters can never be further apart than one screen width).
    const float half = Config::BODY_WIDTH * 0.5f;
    const float lo = std::max(half, m_camX + half);
    const float hi = std::min(m_worldW - half, m_camX + Config::WIN_W - half);
    m_p1->setBounds(lo, hi);
    m_p2->setBounds(lo, hi);
}

void Game::separateFighters(float dt) {
    const float dx = m_p2->x() - m_p1->x();

    // A crouch slide goes THROUGH the enemy: no pushing while it lasts. Keep m_sepSign on the side where the
    // fighters really are, so when the slide ends inside the enemy they are pushed apart on the NEW side.
    if (m_p1->state() == State::CrouchSlide || m_p2->state() == State::CrouchSlide) {
        if (std::fabs(dx) > 1.f) m_sepSign = (dx > 0.f) ? 1.f : -1.f;
        m_cornerTime[0] = m_cornerTime[1] = 0.f;
        return;
    }
    const float minDist = Config::BODY_WIDTH;
    const bool sameHeight = std::fabs(m_p1->y() - m_p2->y()) < Config::FIGHTER_HEIGHT * 0.9f;

    if (!(std::fabs(dx) < minDist && sameHeight)) {
        // Not touching (e.g. one is flying OVER the other): just remember who is on the left.
        if (std::fabs(dx) > 1.f) m_sepSign = (dx > 0.f) ? 1.f : -1.f;
        m_cornerTime[0] = m_cornerTime[1] = 0.f;
        return;
    }

    // Cornered: a fighter with his back at the wall, walking into the opponent, cannot move at all
    // (forward is blocked by the opponent, back by the wall). If he keeps pushing forward for a moment,
    // the two swap sides and he slips out.
    for (int i = 0; i < 2; ++i) {
        const Fighter& f = (i == 0) ? *m_p1 : *m_p2;
        const int towardsOpponent = static_cast<int>((i == 0) ? m_sepSign : -m_sepSign);
        const bool pushing = f.inputDir() == towardsOpponent && (f.state() == State::Walk || f.state() == State::Run);
        m_cornerTime[i] = (f.atWall() && pushing) ? m_cornerTime[i] + dt : 0.f;
    }
    if (m_cornerTime[0] >= Config::CORNER_ESCAPE_TIME || m_cornerTime[1] >= Config::CORNER_ESCAPE_TIME) {
        m_sepSign = -m_sepSign;
        m_cornerTime[0] = m_cornerTime[1] = 0.f;
    }

    // Touching. The push direction is the side they were on BEFORE touching (m_sepSign), not the sign of
    // dx right now - otherwise it flips every frame when they cross each other and the fighters get
    // thrown from one side to the other (this was the flicker). The push is also limited per frame,
    // so nobody is teleported: they slide apart.
    const float sign = m_sepSign;
    const float gap = dx * sign;                       // distance along the "correct" side (can be < 0)
    const float step = std::min(minDist - gap, Config::SEPARATION_SPEED * dt);
    m_p1->nudgeX(-sign * step * 0.5f);
    m_p2->nudgeX(sign * step * 0.5f);

    // One of them may be pinned against the edge of the screen and could not move away:
    // the other one then gets the rest of the push, so they never stay on top of each other.
    const float gapAfter = (m_p2->x() - m_p1->x()) * sign;
    const float rest = step - (gapAfter - gap);
    if (rest > 0.f) {
        m_p1->nudgeX(-sign * rest);
        m_p2->nudgeX(sign * rest);
    }
}

void Game::finishRound() {
    const bool dead1 = m_p1->isDead();
    const bool dead2 = m_p2->isDead();
    const bool timeUp = !dead1 && !dead2;
    m_projectiles.clear();

    Fighter* winner = nullptr;
    Fighter* loser = nullptr;
    if (dead1 && !dead2)      { winner = m_p2.get(); loser = m_p1.get(); }
    else if (dead2 && !dead1) { winner = m_p1.get(); loser = m_p2.get(); }
    else if (timeUp) {
        if (m_p1->health() > m_p2->health())      { winner = m_p1.get(); loser = m_p2.get(); }
        else if (m_p2->health() > m_p1->health()) { winner = m_p2.get(); loser = m_p1.get(); }
    }

    m_headline = timeUp ? "TIME UP" : "K.O.";
    if (winner) {
        (winner == m_p1.get() ? m_wins1 : m_wins2)++;
        winner->declareWinner(timeUp);                 // time over -> separate win / lose animations
        if (!loser->isDead()) { loser->loseOnTime(); m_sound.play("ko"); }
        m_sound.play("win");
        m_subline = winner->name() + " WINS THE ROUND";
        m_replay = false;
    } else {
        m_subline = "DRAW - ROUND WILL BE REPLAYED";
        m_replay = true;
    }
    m_state = GameState::RoundOver;
    m_stateTimer = 0.f;
}

// ------------------------------------------------------------------ drawing

void Game::drawHud() {
    m_bar1.draw(m_window);
    m_bar2.draw(m_window);

    text(m_p1->name(), 22, 40.f, 88.f, sf::Color::White, Align::Left);
    text(m_p2->name() + (m_vsCpu ? " (CPU)" : ""), 22, Config::WIN_W - 40.f, 88.f, sf::Color::White, Align::Right);

    // special bar (special punch / kick): only visible while it recharges
    for (int i = 0; i < 2; ++i) {
        const Fighter& f = (i == 0) ? *m_p1 : *m_p2;
        if (f.specialReady()) continue;
        const float w = 240.f, h = 8.f, y = 76.f;
        const float x = (i == 0) ? 40.f : Config::WIN_W - 40.f - w;
        sf::RectangleShape back(sf::Vector2f(w, h));
        back.setPosition(sf::Vector2f(x, y));
        back.setFillColor(sf::Color(40, 40, 40));
        back.setOutlineColor(sf::Color(200, 200, 200));
        back.setOutlineThickness(1.5f);
        m_window.draw(back);
        const float fw = w * f.specialCharge();
        sf::RectangleShape fill(sf::Vector2f(fw, h));
        fill.setPosition(sf::Vector2f(i == 0 ? x : x + w - fw, y));
        fill.setFillColor(sf::Color(255, 150, 30));
        m_window.draw(fill);
        text("SPECIAL", 13, i == 0 ? x + w + 8.f : x - 8.f, y - 4.f, sf::Color(255, 190, 90), i == 0 ? Align::Left : Align::Right);
    }

    if (m_roundTime > 0.f) {
        const int secs = std::max(0, static_cast<int>(std::ceil(m_roundTimer)));
        text(std::to_string(secs), 44, Config::WIN_W / 2.f, 30.f, sf::Color::White);
    } else {
        text("INF", 40, Config::WIN_W / 2.f, 32.f, sf::Color::White);      // infinite time
    }

    // health bars left (lives): every lost round empties one marker
    for (int i = 0; i < m_roundsToWin; ++i) {
        sf::CircleShape c(9.f);
        c.setOutlineColor(sf::Color::White);
        c.setOutlineThickness(2.f);

        c.setFillColor(i < m_roundsToWin - m_wins2 ? sf::Color(255, 210, 0) : sf::Color::Transparent);
        c.setPosition(sf::Vector2f(40.f + i * 28.f, 122.f));
        m_window.draw(c);

        c.setFillColor(i < m_roundsToWin - m_wins1 ? sf::Color(255, 210, 0) : sf::Color::Transparent);
        c.setPosition(sf::Vector2f(Config::WIN_W - 40.f - 18.f - i * 28.f, 122.f));
        m_window.draw(c);
    }

    // combo counters
    for (int i = 0; i < 2; ++i) {
        if (m_streak[i] < 2) continue;
        const float alpha = std::min(1.f, m_streakTimer[i] / 0.4f);
        const sf::Color col(255, 220, 0, static_cast<std::uint8_t>(255 * alpha));
        const float x = (i == 0) ? 40.f : Config::WIN_W - 40.f;
        text(std::to_string(m_streak[i]) + " HITS!", 40, x, 160.f, col, i == 0 ? Align::Left : Align::Right);
        const int over = m_streak[i] - Config::STREAK_POWER_START;
        if (over > 0) {                                            // power bonus
            const float power = std::min(Config::STREAK_POWER_MAX, 1.f + Config::STREAK_POWER_STEP * static_cast<float>(over));
            const std::string label = "POWER +" + std::to_string(static_cast<int>(std::lround((power - 1.f) * 100.f))) + "%";
            text(label, 26, x, 208.f, sf::Color(255, 120, 40, static_cast<std::uint8_t>(255 * alpha)), i == 0 ? Align::Left : Align::Right);
        }
    }

    // control hints (two lines)
    const std::string p2keys = m_vsCpu ? "P2: CPU" : "P2: " + Controls::get().hint(1);
    text("P1: " + Controls::get().hint(0) + "        " + p2keys,
         14, Config::WIN_W / 2.f, Config::WIN_H - 44.f, sf::Color(205, 205, 205));
    text("Fireball: down, forward, punch        Uppercut: forward, down, forward, punch        "
         "F1 hitboxes   Tab stage   F2 key test   F3 controls   M mute   Esc menu",
         14, Config::WIN_W / 2.f, Config::WIN_H - 24.f, sf::Color(170, 170, 170));

    if (m_inputDebug) {                                      // F2: which keys does the computer report right now?
        using K = sf::Keyboard::Key;
        auto seen = [](int player) {                          // the actions the game receives from this player right now
            std::string s;
            for (int a = 0; a < kActCount; ++a)
                if (Controls::get().isDown(player, static_cast<Act>(a))) s += std::string(actLabel(a)) + "  ";
            return s;
        };
        int total = 0;
        for (int i = 0; i < static_cast<int>(sf::Keyboard::KeyCount); ++i)
            if (sf::Keyboard::isKeyPressed(static_cast<K>(i))) ++total;
        text("KEY TEST (F2)   keys down on the whole keyboard: " + std::to_string(total) +
             "   (if you hold more keys than this number, your keyboard cannot report them - hardware limit)",
             16, Config::WIN_W / 2.f, 190.f, sf::Color(255, 230, 90));
        text("P1 gets: " + seen(0), 16, Config::WIN_W / 2.f, 214.f, sf::Color(255, 230, 90));
        text("P2 gets: " + seen(1), 16, Config::WIN_W / 2.f, 238.f, sf::Color(255, 230, 90));
    }
}

// Rising sparks around a fighter whose hit streak has made him stronger. More hits = more, hotter, bigger sparks.
void Game::spawnPowerParticles(const Fighter& f, int level, int count) {
    std::uniform_real_distribution<float> u(0.f, 1.f);
    const float t = std::min(1.f, static_cast<float>(level) / static_cast<float>(Config::STREAK_FULL_AURA));
    for (int n = 0; n < count && m_particles.size() < 500; ++n) {
        Particle p;
        p.pos = sf::Vector2f(f.x() + (u(rng()) - 0.5f) * Config::BODY_WIDTH * 1.4f,
                             f.y() - u(rng()) * Config::FIGHTER_HEIGHT * 0.95f);
        p.vel = sf::Vector2f((u(rng()) - 0.5f) * 50.f, -(70.f + u(rng()) * 110.f + t * 90.f));
        p.maxLife = p.life = 0.45f + u(rng()) * 0.45f;
        p.size = 2.5f + u(rng()) * 3.f + t * 3.f;
        // yellow at the start of the power-up -> deep orange / red at full power
        p.color = sf::Color(255, static_cast<std::uint8_t>(225.f - 150.f * t - 40.f * u(rng())),
                            static_cast<std::uint8_t>(70.f * (1.f - t)));
        m_particles.push_back(p);
    }
}

// ======================= VFX =======================

// Sparks flying out of a punch / kick. Mostly forward (in the direction of the attack), some in every direction.
void Game::spawnHitBurst(sf::Vector2f pos, int dir, bool blocked, bool heavy) {
    const int n = blocked ? 8 : (heavy ? 24 : 13);
    for (int i = 0; i < n && m_particles.size() < MAX_PARTICLES; ++i) {
        Particle p;
        p.pos = pos;
        const float ang = (rnd(0.f, 1.f) < 0.7f) ? rnd(-1.0f, 1.0f) : rnd(0.f, 6.2832f);   // radians, 0 = forward
        const float speed = rnd(260.f, 680.f) * (heavy ? 1.3f : 1.f);
        p.vel = sf::Vector2f(std::cos(ang) * speed * static_cast<float>(dir), std::sin(ang) * speed);
        p.maxLife = p.life = rnd(0.16f, 0.38f);
        p.size = rnd(2.2f, 4.2f) * (heavy ? 1.3f : 1.f);
        p.streak = true;
        p.drag = 4.5f;
        p.gravity = blocked ? 0.f : 600.f;
        p.color = blocked ? mixColor(sf::Color(140, 200, 255), sf::Color::White, rnd(0.f, 0.6f))
                          : mixColor(sf::Color(255, 190, 70), sf::Color(255, 250, 200), rnd(0.f, 1.f));
        m_particles.push_back(p);
    }
    if (!blocked) {                                           // a few glowing embers that float on
        for (int i = 0; i < (heavy ? 8 : 4) && m_particles.size() < MAX_PARTICLES; ++i) {
            Particle p;
            p.pos = pos;
            p.vel = sf::Vector2f(rnd(-140.f, 140.f), rnd(-220.f, -30.f));
            p.maxLife = p.life = rnd(0.3f, 0.6f);
            p.size = rnd(3.f, 6.f);
            p.drag = 2.f;
            p.gravity = 250.f;
            p.color = sf::Color(255, static_cast<std::uint8_t>(rnd(140.f, 220.f)), 60);
            m_particles.push_back(p);
        }
    }
}

// The fireball leaves the hands: a flash ring and a spray of embers in the direction it flies.
void Game::spawnFireballCast(const Projectile& pr, const std::string& name) {
    const FlameColors fc = flameColors(name);
    const float sc = pr.size / Config::FIREBALL_SIZE;

    Ring ring; ring.pos = sf::Vector2f(pr.x, pr.y); ring.maxAge = 0.3f; ring.radius = pr.size * 0.6f; ring.thickness = 8.f; ring.color = fc.mid;
    m_rings.push_back(ring);
    Ring flash; flash.pos = sf::Vector2f(pr.x, pr.y); flash.maxAge = 0.18f; flash.radius = pr.size * 0.5f; flash.color = fc.core; flash.filled = true;
    m_rings.push_back(flash);

    for (int i = 0; i < 28 && m_particles.size() < MAX_PARTICLES; ++i) {
        Particle p;
        p.pos = sf::Vector2f(pr.x, pr.y + rnd(-0.3f, 0.3f) * pr.size);
        p.vel = sf::Vector2f(static_cast<float>(pr.facing) * rnd(60.f, 460.f), rnd(-280.f, 280.f));
        p.maxLife = p.life = rnd(0.25f, 0.6f);
        p.size = rnd(3.f, 7.f) * (0.5f + 0.5f * sc);
        p.drag = 2.5f;
        p.color = mixColor(fc.mid, fc.core, rnd(0.f, 1.f));
        m_particles.push_back(p);
    }
    if (pr.y + pr.size * 0.5f >= Config::GROUND_Y - 2.f)       // rolling on the floor: kick up dust
        spawnDust(pr.x - static_cast<float>(pr.facing) * pr.size * 0.3f, Config::GROUND_Y, -pr.facing, 5, 0.6f + 0.3f * sc);
}

// While the fireball flies: a tail of embers, and dust if it rolls on the floor.
void Game::spawnFireballTrail(Projectile& pr, float dt, const std::string& name) {
    const FlameColors fc = flameColors(name);
    const float sc = pr.size / Config::FIREBALL_SIZE;
    pr.emit += (70.f + 30.f * sc) * dt;
    const int n = static_cast<int>(pr.emit);
    pr.emit -= static_cast<float>(n);
    const bool onFloor = (pr.y + pr.size * 0.5f >= Config::GROUND_Y - 2.f);
    for (int i = 0; i < n && m_particles.size() < MAX_PARTICLES; ++i) {
        Particle p;
        p.pos = sf::Vector2f(pr.x - static_cast<float>(pr.facing) * pr.size * rnd(0.05f, 0.35f),
                             pr.y + rnd(-0.32f, 0.32f) * pr.size);
        p.vel = sf::Vector2f(-static_cast<float>(pr.facing) * rnd(20.f, 130.f), rnd(-140.f, 30.f));
        p.maxLife = p.life = rnd(0.25f, 0.6f);
        p.size = rnd(3.f, 7.f) * (0.5f + 0.5f * sc);
        p.gravity = -120.f;                                    // hot embers rise
        p.drag = 1.5f;
        p.color = mixColor(mixColor(fc.core, fc.mid, rnd(0.f, 1.f)), fc.outer, rnd(0.f, 0.5f));
        m_particles.push_back(p);
        if (onFloor && rnd(0.f, 1.f) < 0.4f)
            spawnDust(pr.x - static_cast<float>(pr.facing) * pr.size * 0.35f, Config::GROUND_Y, -pr.facing, 1, 0.7f);
    }
}

// The fireball hits: flash, two shockwave rings, a ball of embers and some sparks.
void Game::spawnFireballExplosion(sf::Vector2f pos, float size, const std::string& name) {
    const FlameColors fc = flameColors(name);
    const float sc = size / Config::FIREBALL_SIZE;

    Ring flash; flash.pos = pos; flash.maxAge = 0.2f; flash.radius = size * 0.7f; flash.color = fc.core; flash.filled = true;
    m_rings.push_back(flash);
    Ring big; big.pos = pos; big.maxAge = 0.45f; big.radius = size * 0.95f; big.thickness = 12.f; big.color = fc.mid;
    m_rings.push_back(big);
    Ring small; small.pos = pos; small.maxAge = 0.3f; small.radius = size * 0.55f; small.thickness = 6.f; small.color = fc.core;
    m_rings.push_back(small);

    for (int i = 0; i < 44 && m_particles.size() < MAX_PARTICLES; ++i) {
        const float ang = rnd(0.f, 6.2832f);
        const float speed = rnd(80.f, 520.f) * (0.6f + 0.4f * sc);
        Particle p;
        p.pos = pos + sf::Vector2f(rnd(-0.15f, 0.15f) * size, rnd(-0.15f, 0.15f) * size);
        p.vel = sf::Vector2f(std::cos(ang) * speed, std::sin(ang) * speed);
        p.maxLife = p.life = rnd(0.3f, 0.8f);
        p.size = rnd(4.f, 10.f) * (0.5f + 0.5f * sc);
        p.drag = 3.f;
        p.gravity = -60.f;
        p.color = mixColor(mixColor(fc.core, fc.mid, rnd(0.f, 1.f)), fc.outer, rnd(0.f, 0.6f));
        m_particles.push_back(p);
    }
    for (int i = 0; i < 16 && m_particles.size() < MAX_PARTICLES; ++i) {
        const float ang = rnd(0.f, 6.2832f);
        const float speed = rnd(300.f, 800.f);
        Particle p;
        p.pos = pos;
        p.vel = sf::Vector2f(std::cos(ang) * speed, std::sin(ang) * speed);
        p.maxLife = p.life = rnd(0.2f, 0.45f);
        p.size = rnd(2.5f, 4.5f);
        p.streak = true;
        p.drag = 4.f;
        p.gravity = 500.f;
        p.color = mixColor(fc.mid, fc.core, rnd(0.f, 1.f));
        m_particles.push_back(p);
    }
    m_shake = std::max(m_shake, 6.f);
    if (pos.y + size * 0.5f >= Config::GROUND_Y - 2.f)         // ground fireball: a cloud of dust too
    {
        spawnDust(pos.x, Config::GROUND_Y, +1, 5, 1.1f);
        spawnDust(pos.x, Config::GROUND_Y, -1, 5, 1.1f);
    }
}

// Dust puffs rolling away from a point on the floor. dir = which way they drift (+1 right, -1 left).
void Game::spawnDust(float x, float y, int dir, int count, float strength) {
    for (int i = 0; i < count && m_particles.size() < MAX_PARTICLES; ++i) {
        Particle p;
        p.pos = sf::Vector2f(x + rnd(-8.f, 8.f), y - rnd(0.f, 6.f));
        p.vel = sf::Vector2f(static_cast<float>(dir) * rnd(25.f, 150.f) * strength + rnd(-30.f, 30.f), -rnd(15.f, 80.f) * strength);
        p.maxLife = p.life = rnd(0.35f, 0.75f);
        p.size = rnd(5.f, 10.f) * strength;
        p.grow = 1.2f;
        p.drag = 2.5f;
        p.gravity = -20.f;
        p.maxAlpha = 0.45f;
        p.additive = false;
        p.color = sf::Color(200, 182, 150);
        m_particles.push_back(p);
    }
}

void Game::drawParticles() {
    sf::RenderStates add;
    add.blendMode = sf::BlendAdd;
    const sf::RenderStates normal;
    for (const Particle& p : m_particles) {
        const float a = std::clamp(p.life / p.maxLife, 0.f, 1.f);
        const sf::Color col(p.color.r, p.color.g, p.color.b, static_cast<std::uint8_t>(255.f * a * p.maxAlpha));
        const sf::RenderStates& rs = p.additive ? add : normal;
        if (p.streak) {                                         // spark: a short line along its flight direction
            const float speed = std::hypot(p.vel.x, p.vel.y);
            const float len = 4.f + speed * 0.05f;
            const float th = std::max(1.5f, p.size * 0.6f * (0.4f + 0.6f * a));
            sf::RectangleShape line(sf::Vector2f(len, th));
            line.setOrigin(sf::Vector2f(len * 0.5f, th * 0.5f));
            line.setPosition(p.pos);
            line.setRotation(sf::radians(std::atan2(p.vel.y, p.vel.x)));
            line.setFillColor(col);
            m_window.draw(line, rs);
            continue;
        }
        const float radius = (p.grow != 0.f) ? p.size * (1.f + p.grow * (1.f - a)) : p.size * (0.5f + 0.5f * a);
        sf::CircleShape c(radius, 12);
        c.setOrigin(sf::Vector2f(radius, radius));
        c.setPosition(p.pos);
        c.setFillColor(col);
        m_window.draw(c, rs);
    }
}

// Shockwave rings (and filled flashes) that expand and fade.
void Game::drawRings() {
    sf::RenderStates add;
    add.blendMode = sf::BlendAdd;
    for (const Ring& r : m_rings) {
        const float k = std::clamp(r.age / r.maxAge, 0.f, 1.f);
        const float radius = r.radius * (1.f - (1.f - k) * (1.f - k));      // fast start, slow end
        const float fade = 1.f - k;
        sf::CircleShape c(radius, 40);
        c.setOrigin(sf::Vector2f(radius, radius));
        c.setPosition(r.pos);
        if (r.filled) {
            c.setFillColor(withAlpha(r.color, 0.85f * fade));
        } else {
            c.setFillColor(sf::Color::Transparent);
            c.setOutlineColor(withAlpha(r.color, fade));
            c.setOutlineThickness(std::max(1.f, r.thickness * fade));
        }
        m_window.draw(c, add);
    }
}

void Game::drawProjectiles() {
    for (const Projectile& p : m_projectiles) {
        const Fighter& owner = (p.owner == 0) ? *m_p1 : *m_p2;
        const Animation* art = owner.fireballArt();
        const sf::Texture* tex = art ? art->textureAtTime(p.time) : nullptr;

        // glow: soft coloured halo behind the fireball (+ a light patch on the floor if it rolls on the ground)
        {
            const FlameColors fc = flameColors(owner.name());
            const float pulse = 0.92f + 0.08f * std::sin(p.time * 32.f);
            sf::RenderStates add;
            add.blendMode = sf::BlendAdd;
            const sf::Color layers[3] = { withAlpha(fc.outer, 0.16f), withAlpha(fc.mid, 0.20f), withAlpha(fc.core, 0.22f) };
            for (int l = 0; l < 3; ++l) {
                const float gr = p.size * (0.85f - 0.25f * static_cast<float>(l)) * pulse;
                sf::CircleShape g(gr, 32);
                g.setOrigin(sf::Vector2f(gr, gr));
                g.setPosition(sf::Vector2f(p.x, p.y));
                g.setFillColor(layers[l]);
                m_window.draw(g, add);
            }
            if (p.y + p.size * 0.5f >= Config::GROUND_Y - 2.f) {
                const float fr = p.size * 0.9f;
                sf::CircleShape floorGlow(fr, 32);
                floorGlow.setOrigin(sf::Vector2f(fr, fr));
                floorGlow.setScale(sf::Vector2f(1.f, 0.16f));
                floorGlow.setPosition(sf::Vector2f(p.x, Config::GROUND_Y));
                floorGlow.setFillColor(withAlpha(fc.mid, 0.28f * pulse));
                m_window.draw(floorGlow, add);
            }
        }
        if (tex && tex->getSize().y > 0) {
            sf::Sprite s(*tex);
            const float sc = p.size / static_cast<float>(tex->getSize().y);
            s.setOrigin(sf::Vector2f(tex->getSize().x / 2.f, tex->getSize().y / 2.f));
            s.setScale(sf::Vector2f(sc * p.facing, sc));
            s.setPosition(sf::Vector2f(p.x, p.y));
            m_window.draw(s);
        } else {                                                    // no art yet -> a glowing ball
            sf::CircleShape orb(p.size * 0.33f);
            orb.setOrigin(sf::Vector2f(orb.getRadius(), orb.getRadius()));
            orb.setPosition(sf::Vector2f(p.x, p.y));
            orb.setFillColor(sf::Color(255, 170, 40));
            orb.setOutlineColor(sf::Color(255, 240, 160));
            orb.setOutlineThickness(5.f);
            m_window.draw(orb);
        }
        if (m_debug) {
            const sf::FloatRect b = p.box();
            sf::RectangleShape r(b.size);
            r.setPosition(b.position);
            r.setFillColor(sf::Color::Transparent);
            r.setOutlineColor(sf::Color::Red);
            r.setOutlineThickness(2.f);
            m_window.draw(r);
        }
    }
}

void Game::drawSparks() {
    for (const Spark& s : m_sparks) {
        const float k = std::min(1.f, s.age / 0.25f);
        const float radius = 14.f + 46.f * k;
        const std::uint8_t alpha = static_cast<std::uint8_t>(255.f * (1.f - k));
        const sf::Color col = s.blocked ? sf::Color(120, 190, 255, alpha) : sf::Color(255, 230, 90, alpha);

        sf::CircleShape ring(radius);
        ring.setOrigin(sf::Vector2f(radius, radius));
        ring.setPosition(s.pos);
        ring.setFillColor(sf::Color::Transparent);
        ring.setOutlineColor(col);
        ring.setOutlineThickness(2.f + 6.f * (1.f - k));
        m_window.draw(ring);

        const float core = 16.f * (1.f - k);
        sf::CircleShape c(core);
        c.setOrigin(sf::Vector2f(core, core));
        c.setPosition(s.pos);
        c.setFillColor(sf::Color(255, 255, 255, alpha));
        m_window.draw(c);
    }
}

void Game::render() {
    m_window.clear(sf::Color(30, 30, 50));

    if (m_state == GameState::Menu) {
        m_window.setView(m_window.getDefaultView());
        m_menu.draw(m_window, m_font);
        if (m_controlsScreen.isOpen()) m_controlsScreen.draw(m_window, m_font);
        m_window.display();
        return;
    }

    // World layer (background + fighters) is drawn through the camera (with a little shake after hits) ...
    sf::Vector2f shake(0.f, 0.f);
    if (m_shake > 0.f) {
        std::uniform_real_distribution<float> d(-m_shake, m_shake);
        shake = sf::Vector2f(std::round(d(rng())), std::round(d(rng())));
    }
    m_window.setView(sf::View(sf::Vector2f(m_camX + Config::WIN_W * 0.5f, Config::WIN_H * 0.5f) + shake,
                              sf::Vector2f(Config::WIN_W, Config::WIN_H)));

    if (m_background) {
        m_background->draw(m_window, m_camX);
    } else {
        sf::RectangleShape ground(sf::Vector2f(Config::WIN_W, Config::WIN_H - Config::GROUND_Y));
        ground.setPosition(sf::Vector2f(0.f, Config::GROUND_Y));
        ground.setFillColor(sf::Color(70, 55, 45));
        m_window.draw(ground);
    }

    m_p1->drawShadow(m_window);
    m_p2->drawShadow(m_window);
    m_p1->draw(m_window, m_debug);
    m_p2->draw(m_window, m_debug);
    drawProjectiles();
    drawSparks();
    drawParticles();
    drawRings();

    // ... the HUD stays fixed on the screen
    m_window.setView(m_window.getDefaultView());
    drawHud();

    const float cx = Config::WIN_W / 2.f;
    switch (m_state) {
        case GameState::RoundIntro:
            if (m_stateTimer < 1.2f) text("ROUND " + std::to_string(m_round), 96, cx, 230.f, sf::Color(255, 220, 0));
            else                     text("FIGHT!", 110, cx, 230.f, sf::Color(255, 80, 40));
            break;
        case GameState::RoundOver:
            text(m_headline, 110, cx, 200.f, sf::Color(255, 80, 40));
            text(m_subline, 42, cx, 330.f, sf::Color::White);
            break;
        case GameState::MatchOver:
            text(m_headline, 72, cx, 220.f, sf::Color(255, 220, 0));
            text(m_subline, 32, cx, 330.f, sf::Color::White);
            break;
        default:
            break;
    }

    if (m_controlsScreen.isOpen()) {
        m_window.setView(m_window.getDefaultView());
        m_controlsScreen.draw(m_window, m_font);
    }
    m_window.display();
}

// ------------------------------------------------------------------ assets

// Every folder in assets/characters (not starting with _ or .) that has an idle animation.
void Game::scanCharacters() {
    namespace fs = std::filesystem;
    auto scan = [&](const std::string& dir) {
        if (!fs::is_directory(dir)) return;
        for (const auto& e : fs::directory_iterator(dir)) {
            if (!e.is_directory()) continue;
            const std::string name = e.path().filename().string();
            if (name.empty() || name[0] == '_' || name[0] == '.' || name == "backgrounds") continue;
            if (!fs::is_directory(e.path() / "idle")) continue;
            if (std::find(m_characters.begin(), m_characters.end(), name) == m_characters.end())
                m_characters.push_back(name);
        }
    };
    m_characters.clear();
    scan(Config::CHARACTERS_DIR);
    scan(Config::SAMPLES_DIR);                // placeholder characters, only when there is nothing better
    std::sort(m_characters.begin(), m_characters.end());
}

// A stage is a picture / GIF in assets/backgrounds, or a sub-folder of layer pictures (parallax).
void Game::scanStages() {
    namespace fs = std::filesystem;
    struct Entry { std::string path, name; };
    std::vector<Entry> found;
    auto scan = [&](const std::string& dir) {
        if (!fs::is_directory(dir)) return;
        for (const auto& e : fs::directory_iterator(dir)) {
            if (e.is_regular_file() && util::isImageFile(e.path())) {
                found.push_back({e.path().string(), e.path().stem().string()});
            } else if (e.is_directory()) {
                bool hasImage = false;
                for (const auto& f : fs::directory_iterator(e.path()))
                    if (f.is_regular_file() && util::isStillImage(f.path())) { hasImage = true; break; }
                if (hasImage) found.push_back({e.path().string(), e.path().filename().string()});
            }
        }
    };
    scan(Config::BACKGROUNDS_DIR);
    if (found.empty()) scan(std::string(Config::SAMPLES_DIR) + "/backgrounds");   // sample stage
    std::sort(found.begin(), found.end(), [](const Entry& a, const Entry& b) { return naturalLess(a.name, b.name); });

    m_stagePaths.clear();
    m_stageNames.clear();
    for (const Entry& e : found) {
        m_stagePaths.push_back(e.path);
        std::string upper = e.name;
        std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        std::replace(upper.begin(), upper.end(), '_', ' ');
        m_stageNames.push_back(upper);
    }
}

// Only one background is kept in memory at a time (big GIFs use a lot of RAM).
void Game::loadBackground(std::size_t index) {
    if (index >= m_stagePaths.size()) return;
    auto bg = std::make_unique<Background>();
    if (bg->load(m_stagePaths[index])) {
        m_background = std::move(bg);
        m_stageIndex = index;
        m_worldW = std::max(Config::WIN_W, m_background->worldWidth());
        if (m_p1 && m_p2) {                    // switched while playing -> keep the fighters on the new stage
            applyFighterBounds();
            updateCamera();
        }
    }
}
