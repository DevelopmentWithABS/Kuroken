#pragma once
#include <SFML/Graphics.hpp>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include "Animation.h"
#include "Config.h"
#include "FighterStyles.h"
#include "Controller.h"
#include "Projectile.h"
#include "CombatRules.h"

class SoundManager;

enum class State { Idle, Walk, Run, Crouch, CrouchSlide, Block, Jump, Punch, Punch2, Punch3, Punch4, Kick, Kick2, Kick3, Kick4, StrongPunch, StrongKick,
                   SpecialPunch, SpecialKick, Uppercut, Special, Throw, Thrown, Hit, Knockdown, GetUp, KO, Win, TimeWin, TimeLose };
enum class HitResult { Hit, Blocked };
// Which version of a move is being performed: normal, in the air (jumping) or crouching (down held).
enum class MoveVariant { None, Air, Crouch };

inline bool isKickState(State s) {
    return s == State::Kick || s == State::Kick2 || s == State::Kick3 || s == State::Kick4 ||
           s == State::StrongKick || s == State::SpecialKick;
}

// Melee attacks (they have a hit box). Special = the fireball cast, it spawns a Projectile instead.
inline bool isAttackState(State s) {
    return s == State::Punch || s == State::Punch2 || s == State::Punch3 || s == State::Punch4 ||
           s == State::Kick || s == State::Kick2 || s == State::Kick3 || s == State::Kick4 ||
           s == State::StrongPunch || s == State::StrongKick || s == State::SpecialPunch ||
           s == State::SpecialKick || s == State::Uppercut;
}

// Numbers that describe one attack.
struct AttackData {
    int   damage;
    float duration;      // total time of the attack (seconds)
    float activeStart;   // hit window start (0..1 of duration)
    float activeEnd;     // hit window end   (0..1 of duration)
    float reach;         // how far the attack goes past the body (pixels)
    float boxTop;        // top of hit box, as fraction of height from the feet
    float boxHeight;     // height of hit box, as fraction of fighter height
    float knockback;     // push speed given to the enemy
    float hitStun;       // how long the enemy is stunned
    float launch;        // vertical speed given to the enemy (negative = up), 0 = none
    bool  knockdown = false;   // true: the enemy flies off (KO animation), lies down, then gets up
    bool  breaksGuard = false; // true: blocking does not help against this hit
    const AttackData* second = nullptr;   // 2-hit move: data of the 2nd hit (its activeStart/End = 2nd window)
};

class Fighter {
public:
    // characterName = folder name inside assets/characters (e.g. "RYO", "IORI")
    Fighter(std::string characterName,
            std::unique_ptr<Controller> controller, bool spriteFacesRight = true);

    void loadAnimations();
    void resetForRound(float startX, int facing);
    void setSound(SoundManager* sound) { m_sound = sound; }

    void update(float dt, const Fighter& opponent, bool inputEnabled);
    // Called while the game is frozen (hit-stop): remembers key presses so none of them is lost.
    void sampleInput(const Fighter& opponent, bool inputEnabled);
    void drawShadow(sf::RenderTarget& target) const;
    void draw(sf::RenderTarget& target, bool debug) const;

    // combat
    const AttackData* activeAttack() const;   // non-null only during the hit window
    sf::FloatRect attackBox() const;
    sf::FloatRect hurtbox() const;
    void markHitDelivered(bool confirmed) { m_hitDelivered = true; m_hitConfirmed = confirmed; }
    std::size_t comboStep() const { return m_chain.size(); }
    bool comboReady() const;
    std::optional<ChainButton> nextComboButton() const;
    const Input& lastInput() const { return m_lastInput; }
    bool throwActive() const;
    bool canBeThrown() const;
    void confirmThrow() { m_throwConnected = true; }
    void beginThrown();
    void placeThrown(float x, float y, int facing, float progress);
    void releaseThrown();
    static const AttackData& throwAttack();
    void setProjectileThreat(bool t) { m_projectileThreat = t; }   // Game: an enemy fireball is flying at us
    HitResult takeHit(const AttackData& attack, int attackerFacing);
    static const AttackData& fireballAttack();
    bool takeFireball(Projectile& out);       // true once, when the cast releases a fireball
    const Animation* fireballArt() const { return findAnim("fireball"); }

    // round flow
    void declareWinner(bool onTime = false);   // onTime: round won on health when the timer ran out
    void loseOnTime();                         // round lost on health when the timer ran out
    void knockOut();
    void nudgeX(float dx);
    // The area the fighter's centre may move in (the stage edges / the edges of the screen)
    void setBounds(float minX, float maxX) { m_minX = minX; m_maxX = maxX; }

    // getters
    const std::string& name() const { return m_name; }
    int health() const { return m_health; }
    bool isDead() const { return m_health <= 0; }
    float x() const { return m_x; }
    float y() const { return m_y; }
    int facing() const { return m_facing; }
    State state() const { return m_state; }
    bool isAttacking() const { return isAttackState(m_state) || m_state == State::Special || m_state == State::Throw; }
    bool isAirMove() const { return m_airMove; }   // the current attack is the AIR version
    bool isCrouchMove() const { return m_crouchMove; }   // the current attack / block is the CROUCHING version
    bool fireballReady() const { return m_fireballCd <= 0.f && m_state != State::Special; }
    bool uppercutReady() const { return m_uppercutCd <= 0.f; }
    bool  specialReady() const { return m_specialCharge >= 1.f; }   // special punch / kick allowed?
    float specialCharge() const { return m_specialCharge; }         // 0..1, the recharge bar
    int   inputDir() const { return m_inputDir; }                   // -1 left, +1 right, 0 none (this frame's keys)
    bool  atWall() const { return m_x <= m_minX + 1.f || m_x >= m_maxX - 1.f; }
    void setPlaceholderColor(sf::Color c) { m_placeholder = c; }

private:
    static const AttackData& attackFor(State s);      // ground version of an attack
    static const AttackData& airAttackFor(State s);   // the 4 punches / kicks performed in the air
    static const AttackData& crouchAttackFor(State s);   // crouching punch / kick (+ with forward held)
    const AttackData& moveData() const;
    std::size_t punchStep() const { return m_style ? m_style->punchOrder[m_punchIdx] : m_punchIdx; }
    std::size_t kickStep() const { return m_style ? m_style->kickOrder[m_kickIdx] : m_kickIdx; }
    float attackProgress() const;          // 0..1 through the attack: counted in frames for special punch / kick
    const AttackData& hitData() const;     // the hit of the current attack that is (or will be) active
    void setState(State s, bool restart = false, MoveVariant v = MoveVariant::None);   // v: air / crouch version of the move
    void startAttack(State s, MoveVariant v = MoveVariant::None);
    void startGroundButton(ChainButton button);
    bool continueChain(const Input& in);
    void startUppercut();
    void startFireball();
    void tryAirMove(const Input& in);      // jumping + attack input -> start the matching air move
    void setupAirSync(std::size_t prevJumpFrame, std::size_t jumpFrames);   // air art with rise + attack + fall frames follows the jump
    std::size_t airSyncFrame() const;      // which frame of that art to show now
    void bufferPresses(const Input& in);   // remember this frame's key presses (punch, kick, jump, specials)
    void applyBuffered(Input& in);         // add the remembered presses that are still fresh
    void clearBuffer();                    // a press was used (or the fighter is stunned): forget them
    void enterCrouchHeld(bool replay = false);   // back to the crouch pose (replay: whole crouch animation again)
    void finishMove();                     // attack over: back to idle, or (in the air) back to the jump pose
    std::string baseAnimName() const;      // ground art name of the current state ("punch", "kick2" ...)
    std::string animName() const;          // art name actually looked up: "air_" + base while it is an air move
    bool pictureTravels(const Animation* a) const;     // art that moves inside its canvas (see anchorFirst)
    float pictureScreenFix(const Animation& a) const;  // sideways correction that keeps the picture on screen
    const Animation* findAnim(const std::string& name) const;
    Animation* findAnim(const std::string& name);
    const Animation* currentAnim() const;
    Animation* currentAnim();
    void sfx(const char* name, float pitch = 1.f) const;

    std::string m_name;
    std::string m_folder;
    const FighterStyle* m_style = nullptr;
    mutable AttackData m_tunedMove{}, m_tunedSecond{};
    std::unique_ptr<Controller> m_controller;
    bool m_spriteFacesRight;
    SoundManager* m_sound = nullptr;

    std::map<std::string, Animation> m_anims;   // key = move name (idle, walk, run, jump, kick ...)
    float m_scale = 1.f;
    sf::Color m_placeholder = sf::Color(200, 80, 80);

    State m_state = State::Idle;
    float m_timer = 0.f;
    float m_hitStun = 0.3f;
    bool m_hitDelivered = false;
    bool m_hitConfirmed = false, m_throwConnected = false;
    CombatChain m_chain;
    Input m_lastInput;
    int  m_hitIndex = 0;            // 2-hit moves: 0 = first hit, 1 = second hit
    bool m_walkBackward = false;    // walking away from the opponent -> walk frames play in reverse
    float m_flash = 0.f;            // > 0: draw a white flash (just got hit)
    float m_fireballCd = 0.f, m_uppercutCd = 0.f;
    float m_specialCharge = 1.f;    // special punch / kick bar: 1 = ready, 0 = just used
    int   m_inputDir = 0;
    bool m_fireballSpawned = false, m_fireballPending = false;
    bool  m_crouchMove = false;                 // current attack / block is the crouching version (art "crouch_<move>")
    static constexpr int kBufN = 7;             // punch, kick, jump, special1, special2, specialPunch, specialKick
    float m_buf[kBufN] = {0, 0, 0, 0, 0, 0, 0};   // seconds each remembered key press stays valid
    bool  m_slideBack = false;                  // the crouch slide goes BACKWARD (crouch + double back)
    float m_crouchLock = 0.f;                   // seconds the crouch animation still has to play before the fighter may stand
    bool  m_slideLatch = false;                 // this double-tap already started a crouch slide
    bool  m_downHeld = false;                   // "down" was held on the last frame
    bool  m_airMove = false;                    // current attack / special is the air version (art "air_<move>")
    int   m_jumpDir = 0;                        // direction of the current jump: 1 forward, -1 back, 0 straight up
    int   m_airMoveCount = 0;                  // air moves used during this jump
    float m_airTime = 0.f;                      // seconds since the fighter left the floor
    // synced air art (see Config.h "air attack art that follows the jump"): rise R | attack A | fall F frames
    bool  m_airSync = false;                    // the current air move uses such art
    bool  m_syncLanding = false;                // the fighter touched down before the fall frames: they play out on the floor
    std::size_t m_syncJ = 0, m_syncR = 0, m_syncA = 0, m_syncStart = 0;   // jump frames, rise frames, attack frames, frame the move started on
    float m_syncRiseTime = 0.f;                 // seconds the rest of the rise frames take before the attack frames start
    float m_syncLandT = 0.f;                    // seconds spent in the landing frames
    bool m_projectileThreat = false;
    int  m_punchIdx = 0, m_kickIdx = 0;           // which punch / kick comes next (0..3 = punch 1..4), then it starts again

    float m_x = 0.f, m_y = 0.f;
    float m_minX = Config::BODY_WIDTH * 0.5f;
    float m_maxX = Config::WIN_W - Config::BODY_WIDTH * 0.5f;
    float m_vx = 0.f, m_vy = 0.f;
    int m_facing = 1;
    int m_health = 100;
};
