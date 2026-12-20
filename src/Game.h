#pragma once
#include <SFML/Graphics.hpp>
#include <memory>
#include <string>
#include <vector>
#include "Background.h"
#include "ControlsScreen.h"
#include "Fighter.h"
#include "HealthBar.h"
#include "FrontEnd.h"
#include "GameRules.h"
#include "Menu.h"
#include "Projectile.h"
#include "SoundManager.h"
#include "Text.h"

enum class GameState { Menu, RoundIntro, Fighting, RoundOver, MatchOver };

class Game {
public:
    Game();
    void run();

private:
    // ---- main loop ----
    void handleEvents();
    void handleKey(sf::Keyboard::Key key);
    void handleFrontKey(sf::Keyboard::Key key);
    void handleFrontClick(sf::Vector2f point, bool clicked);
    void pollPads(float dt);
    void openPause();
    void openFront(FrontPage page);
    void applySettings();
    void setDisplayMode();
    void advanceMatch();
    void drawMatchResults();
    void update(float dt);
    void render();

    // ---- match flow ----
    void beginMatch();                         // build fighters + stage from the menu choices
    void createFighters(const MatchSetup& setup);
    void startMatch();
    void startRound();
    void finishRound();
    void returnToMenu();

    // ---- fighting ----
    void resolveAttacks();
    void updateThrow(float dt);
    void tryThrow(Fighter& attacker, Fighter& victim, int owner);
    void updateProjectiles(float dt);
    void applyHit(Fighter& attacker, Fighter& victim, int attackerIndex,
                  const AttackData& attack, const sf::FloatRect& hitArea);
    void separateFighters(float dt);
    void updateCamera(float dt = -1.f);   // camera follows the middle point between the two fighters (dt < 0 = jump there at once)
    void applyFighterBounds();    // fighters can't leave the stage or the screen

    // ---- assets ----
    bool loadFont();
    void scanCharacters();
    void scanStages();
    void loadBackground(std::size_t index);

    // ---- drawing ----
    void drawHud();
    void drawProjectiles();
    void drawSparks();
    void drawParticles();
    void spawnPowerParticles(const Fighter& f, int level, int count);   // power-up aura around a fighter
    // ---- VFX ----
    void spawnHitBurst(sf::Vector2f pos, int dir, bool blocked, bool heavy);   // sparks flying out of a punch / kick impact
    void spawnFireballCast(const Projectile& pr, const std::string& name);     // flash + embers when the fireball leaves the hands
    void spawnFireballTrail(Projectile& pr, float dt, const std::string& name);// embers (and floor dust) behind a flying fireball
    void spawnFireballExplosion(sf::Vector2f pos, float size, const std::string& name);   // fireball hits something
    void spawnDust(float x, float y, int dir, int count, float strength);      // dust puffs on the floor
    void drawRings();                                                          // shockwave rings and flashes
    void text(const std::string& s, unsigned size, float x, float y,
              sf::Color color, Align align = Align::Center) { drawText(m_window, m_font, s, size, x, y, color, align); }

    struct Spark { sf::Vector2f pos; float age = 0.f; bool blocked = false; };
    struct Particle {
        sf::Vector2f pos, vel;
        float life = 0.f, maxLife = 1.f, size = 3.f;
        sf::Color color;
        float gravity = 0.f;       // added to vel.y every second (negative = rises)
        float drag = 0.f;          // slows the particle down (1/s)
        float grow = 0.f;          // != 0: the particle gets bigger while it fades (smoke / dust)
        float maxAlpha = 1.f;      // 0..1 multiplier of the fade
        bool  additive = true;     // glowing (fire / sparks) or normal blending (dust)
        bool  streak = false;      // drawn as a short line along its direction (sparks)
    };
    struct Ring { sf::Vector2f pos; float age = 0.f, maxAge = 0.35f, radius = 80.f, thickness = 8.f; sf::Color color; bool filled = false; };

    sf::RenderWindow m_window;
    sf::View m_uiView{sf::Vector2f(Config::WIN_W / 2.f, Config::WIN_H / 2.f),
                      sf::Vector2f(Config::WIN_W, Config::WIN_H)};
    bool m_fullscreen = false;
    sf::Font m_font;
    SoundManager m_sound;
    Menu m_menu;
    FrontEnd m_front;
    GameSettings m_settings;
    PadNavigation m_padNav[2];
    MatchSetup m_activeSetup;
    PlayMode m_mode = PlayMode::Standard;
    std::vector<std::string> m_arcadeOpponents;
    std::size_t m_arcadeStep = 0;
    int m_hits[2] = {0, 0};
    int m_blocks[2] = {0, 0};
    ControlsScreen m_controlsScreen;               // F3: rebind keys + key test

    std::vector<std::string> m_characters;      // folders in assets/characters
    std::vector<std::string> m_stagePaths;      // files / folders in assets/backgrounds
    std::vector<std::string> m_stageNames;
    std::size_t m_stageIndex = 0;
    std::unique_ptr<Background> m_background;
    float m_worldW = 0.f;        // width of the stage (background) in pixels
    float m_camX = 0.f;          // left edge of the screen, in stage coordinates (whole pixels, used for drawing)
    float m_camXf = 0.f;         // the same, smoothed and not rounded
    float m_sepSign = 1.f;       // which fighter is on the left (+1 = P1) - stays fixed while they overlap

    std::unique_ptr<Fighter> m_p1;
    std::unique_ptr<Fighter> m_p2;
    HealthBar m_bar1;
    HealthBar m_bar2;
    bool m_vsCpu = false;
    int m_cpuLevel = 2;

    // effects and combat bookkeeping
    std::vector<Projectile> m_projectiles;
    std::vector<Spark> m_sparks;
    float m_hitStop = 0.f;                       // > 0: everything is frozen for a moment
    float m_shake = 0.f;                         // camera shake amplitude in pixels
    int   m_combo[2] = {0, 0};                   // hits in the combo each player is currently landing
    int   m_comboDamage[2] = {0, 0};
    int m_throwOwner = -1, m_throwDirection = 1;
    float m_throwElapsed = 0.f, m_throwStartX = 0.f;
    std::vector<std::string> m_trainingInputs;
    std::string m_trainingDirection;
    int   m_streak[2] = {0, 0};                  // hit counter of each player (kept until he is hit or a gap passes)
    float m_streakTimer[2] = {0.f, 0.f};         // time left before the streak runs out
    float m_auraAcc[2] = {0.f, 0.f};             // particle spawn accumulator
    std::vector<Particle> m_particles;
    std::vector<Ring> m_rings;                   // shockwaves / flashes
    bool  m_wasAirborne[2] = {false, false};     // for landing dust
    float m_runAcc[2] = {0.f, 0.f};              // running dust spawn accumulator

    GameState m_state = GameState::Menu;
    float m_stateTimer = 0.f;
    float m_roundTimer = 0.f;
    int m_round = 1;
    int   m_roundsToWin = Config::ROUNDS_TO_WIN;   // = health bars each fighter has (menu option)
    float m_roundTime = Config::ROUND_TIME;        // seconds per round, 0 = infinite (menu option)
    float m_cornerTime[2] = {0.f, 0.f};            // how long each fighter has been pushing out of a corner
    int m_wins1 = 0;
    int m_wins2 = 0;
    bool m_replay = false;
    bool m_debug = false;
    bool m_inputDebug = false;                     // F2: show which keys the computer reports
    bool m_fightSoundPlayed = false;
    std::string m_headline;
    std::string m_subline;
};
