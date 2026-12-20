#include <cctype>
#include "Fighter.h"
#include "FighterAtlases.h"
#include "Config.h"
#include "SoundManager.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <iterator>

namespace {
    // anchorFirst:     false = anchor between the feet, median of all frames (steady loops / short moves)
    //                  true  = anchor between the feet of the FIRST frame (the picture moves inside the
    //                          canvas: jump, uppercut, ko, win) so the move starts exactly where the fighter stood
    // perFrameGround:  every frame stands on its own lowest pixel (jump: removes the drawn arc, physics does it)
    struct AnimInfo { const char* name; bool loop; float frameTime; bool anchorFirst; bool perFrameGround; };

    // Move name = folder name:  assets/characters/RYO/<name>/1.png, 2.png ...
    // frameTime = seconds per frame (idle/walk/run/crouch/block/ko/win). Punch, kick, uppercut, special, hit
    // and jump are stretched to their own duration automatically, so any number of frames works.
    constexpr float KNOCKDOWN_TIME = 1.0f;   // flying + lying on the floor after a special punch / kick
    constexpr float GETUP_TIME = 0.6f;       // get-up animation (the fighter cannot be hit meanwhile)

    const AnimInfo kAnimTable[] = {
        {"idle",     true,  0.10f, false, false},
        {"walk",     true,  0.08f, false, false},
        {"run",      true,  0.06f, false, false},
        {"crouch",   false, 0.06f, false, false},   // holds its last frame while the key is held
        {"block",    false, 0.05f, false, false},   // holds its last frame while the key is held
        // ---- CROUCHING versions (down held). Missing art -> the standing move, squashed, is shown instead.
        {"crouch_forward",       false, 0.06f, true,  false},   // crouch + double forward: a full sequence (slides / rolls forward, may pass the enemy)
        {"crouch_punch",         false, 0.06f, true,  false},   // down + punch
        {"crouch_kick",          false, 0.06f, true,  false},   // down + kick
        {"crouch_forward_punch", false, 0.06f, true,  false},   // down + forward + punch
        {"crouch_forward_kick",  false, 0.06f, true,  false},   // down + forward + kick
        {"crouch_block",         false, 0.05f, false, false},   // down + block key (holds its last frame)
        {"jump",     false, 0.10f, true,  true},
        {"jump_forward", false, 0.10f, true, true},   // jump with the forward key held (no art -> "jump")
        {"jump_back",    false, 0.10f, true, true},   // jump with the back key held    (no art -> "jump")
        {"punch",    false, 0.06f, true, false},
        {"punch2",   false, 0.06f, true, false},   // 2nd punch (same key: punch 1, 2, 3, 4, 1 ...)
        {"punch3",   false, 0.06f, true, false},   // 3rd punch
        {"punch4",   false, 0.06f, true, false},   // 4th punch
        {"kick",     false, 0.06f, true, false},
        {"kick2",    false, 0.06f, true, false},   // 2nd kick (same key: kick 1, 2, 3, 4, 1 ...)
        {"kick3",    false, 0.06f, true, false},   // 3rd kick
        {"kick4",    false, 0.06f, true, false},   // 4th kick
        {"strong_punch", false, 0.06f, true, false},   // forward + punch
        {"strong_kick",  false, 0.06f, true, false},   // forward + kick
        {"special_punch", false, 0.06f, true, false},  // back + punch: launches the enemy
        {"special_kick",  false, 0.06f, true, false},  // back + kick: launches the enemy
        {"getup",    false, 0.08f, true,  false},   // stands up after being launched
        {"timeup_win",  false, 0.10f, true, false}, // round won when the timer ran out
        {"timeup_lose", false, 0.10f, true, false}, // round lost when the timer ran out
        {"uppercut", false, 0.06f, true,  false},
        {"special",  false, 0.06f, true, false},   // fireball cast
        {"fireball", true,  0.06f, false, false},   // the flying fireball itself
        {"throw",   false, 0.06f, true,  false},
        {"thrown",  false, 0.06f, false, true},

        // ---- AIR versions (a move started while jumping). Missing art -> the ground move is shown instead.
        // Like "jump": anchored on the first frame, every frame stands on its own lowest pixel (physics moves
        // the fighter, the picture must not add its own arc).
        {"air_punch",         false, 0.06f, true, true},
        {"air_punch2",        false, 0.06f, true, true},
        {"air_punch3",        false, 0.06f, true, true},
        {"air_punch4",        false, 0.06f, true, true},
        {"air_kick",          false, 0.06f, true, true},
        {"air_kick2",         false, 0.06f, true, true},
        {"air_kick3",         false, 0.06f, true, true},
        {"air_kick4",         false, 0.06f, true, true},
        {"hit_face", false, 0.08f, false, false},
        {"crouch_hit", false, 0.08f, false, false},   // hit while crouching (no art -> "hit_face", squashed)
        {"ko",       false, 0.10f, true,  false},
        {"win",      false, 0.10f, true,  false},
    };
}

Fighter::Fighter(std::string characterName,
                 std::unique_ptr<Controller> controller, bool spriteFacesRight)
    : m_name(characterName),
      m_folder(std::string(Config::CHARACTERS_DIR) + "/" + characterName),
      m_style(customFighterStyle(characterName)),
      m_controller(std::move(controller)),
      m_spriteFacesRight(spriteFacesRight) {}

const AttackData& Fighter::attackFor(State s) {
    //                               dmg  dur    start  end    reach  top    h      knock  stun   launch
    static const AttackData punch   { 8, 0.40f, 0.30f, 0.60f,  80.f, 0.80f, 0.25f, 200.f, 0.45f,    0.f};
    static const AttackData kick    {12, 0.55f, 0.35f, 0.65f, 115.f, 0.50f, 0.30f, 320.f, 0.50f,    0.f};   // low: hits crouching fighters
    static const AttackData uppercut{14, 0.60f, 0.15f, 0.50f,  70.f, 1.25f, 0.95f, 160.f, 0.55f, -650.f};   // tall: anti-air, launches
    static const AttackData punch2  { 9, 0.42f, 0.30f, 0.60f,  90.f, 0.78f, 0.25f, 220.f, 0.45f,    0.f};
    static const AttackData kick2   {13, 0.58f, 0.35f, 0.65f, 120.f, 0.60f, 0.30f, 340.f, 0.50f,    0.f};
    static const AttackData punch3  {10, 0.44f, 0.30f, 0.60f,  95.f, 0.80f, 0.25f, 230.f, 0.45f,    0.f};
    static const AttackData punch4  {11, 0.46f, 0.32f, 0.62f, 100.f, 0.82f, 0.25f, 260.f, 0.48f,    0.f};
    static const AttackData kick3   {14, 0.60f, 0.35f, 0.65f, 125.f, 0.55f, 0.30f, 350.f, 0.50f,    0.f};
    static const AttackData kick4   {15, 0.62f, 0.36f, 0.66f, 130.f, 0.55f, 0.30f, 370.f, 0.52f,    0.f};
    static const AttackData strongPunch{15, 0.70f, 0.45f, 0.70f, 105.f, 0.85f, 0.30f, 420.f, 0.65f, 0.f};   // slow, big knockback
    static const AttackData strongKick {19, 0.85f, 0.45f, 0.70f, 145.f, 0.60f, 0.35f, 480.f, 0.70f, 0.f};
    //                                      dmg  dur    start  end    reach  top    h      knock  stun  launch  knockdown
    // Special punch / kick = TWO hits. Hit 1: short pop-up, the enemy stays in front of the attacker.
    // Hit 2 (while he is still in the air): the big one - he flies off, lies down, gets up. Neither can be blocked.
    // Move the 2 windows (activeStart / activeEnd) to match the frames of your art.
    //                                       dmg  dur    start  end    reach  top    h      knock  stun  launch  knockdown guard
    static const AttackData specialPunch2{ 9, Config::SPECIAL_PUNCH_TIME, 0.55f, 0.75f, 110.f, 0.85f, 0.30f, 520.f, 0.f,   -500.f, true,  true, nullptr};
    static const AttackData specialPunch { 5, Config::SPECIAL_PUNCH_TIME, 0.25f, 0.40f, 110.f, 0.85f, 0.30f,  80.f, 0.55f, -330.f, false, true, &specialPunch2};
    static const AttackData specialKick2 {11, Config::SPECIAL_KICK_TIME, 0.55f, 0.72f, 150.f, 0.60f, 0.35f, 600.f, 0.f,   -550.f, true,  true, nullptr};
    static const AttackData specialKick  { 7, Config::SPECIAL_KICK_TIME, 0.25f, 0.38f, 150.f, 0.60f, 0.35f,  80.f, 0.65f, -330.f, false, true, &specialKick2};
    switch (s) {
        case State::SpecialPunch: return specialPunch;
        case State::SpecialKick:  return specialKick;
        case State::Punch2:      return punch2;
        case State::Kick2:       return kick2;
        case State::Punch3:      return punch3;
        case State::Punch4:      return punch4;
        case State::Kick3:       return kick3;
        case State::Kick4:       return kick4;
        case State::StrongPunch: return strongPunch;
        case State::StrongKick:  return strongKick;
        case State::Kick:     return kick;
        case State::Uppercut: return uppercut;
        default:              return punch;
    }
}

// The same attacks performed IN THE AIR. Own numbers, so you can tune every air move separately:
// shorter than on the ground (a jump lasts only ~1 s) and the hit box reaches LOWER (top / height are measured
// from the feet) so a jump-in can hit a standing or crouching enemy below. Landing ends an air move.
const AttackData& Fighter::airAttackFor(State s) {
    //                                dmg  dur    start  end    reach  top    h      knock  stun   launch
    static const AttackData punch   { 8, 0.35f, 0.25f, 0.65f,  75.f, 0.75f, 0.55f, 180.f, 0.45f,    0.f};
    static const AttackData punch2  { 9, 0.36f, 0.25f, 0.65f,  80.f, 0.75f, 0.55f, 200.f, 0.45f,    0.f};
    static const AttackData punch3  {10, 0.38f, 0.25f, 0.65f,  85.f, 0.75f, 0.55f, 210.f, 0.45f,    0.f};
    static const AttackData punch4  {11, 0.40f, 0.27f, 0.67f,  90.f, 0.75f, 0.55f, 230.f, 0.48f,    0.f};
    static const AttackData kick    {12, 0.45f * Config::AIR_KICK_SLOWDOWN, 0.30f, 0.70f, 100.f, 0.65f, 0.60f, 280.f, 0.50f,    0.f};
    static const AttackData kick2   {13, 0.47f * Config::AIR_KICK_SLOWDOWN, 0.30f, 0.70f, 105.f, 0.65f, 0.60f, 300.f, 0.50f,    0.f};
    static const AttackData kick3   {14, 0.49f * Config::AIR_KICK_SLOWDOWN, 0.30f, 0.70f, 110.f, 0.65f, 0.60f, 310.f, 0.50f,    0.f};
    static const AttackData kick4   {15, 0.50f * Config::AIR_KICK_SLOWDOWN, 0.31f, 0.71f, 115.f, 0.65f, 0.60f, 330.f, 0.52f,    0.f};
    switch (s) {
        case State::Punch2:      return punch2;
        case State::Kick2:       return kick2;
        case State::Punch3:      return punch3;
        case State::Punch4:      return punch4;
        case State::Kick3:       return kick3;
        case State::Kick4:       return kick4;
        case State::Kick:        return kick;
        default:                 return punch;
    }
}

// Crouching attacks (down held): low boxes, so they hit legs / crouching fighters and pass under high hits.
// Punch / kick = plain version, StrongPunch / StrongKick = the same with FORWARD held.
const AttackData& Fighter::crouchAttackFor(State s) {
    //                                   dmg  dur    start  end    reach  top    h      knock  stun   launch
    static const AttackData punch      { 7, 0.35f, 0.30f, 0.60f,  75.f, 0.50f, 0.25f, 160.f, 0.40f, 0.f};
    static const AttackData kick       {10, 0.45f, 0.35f, 0.65f, 120.f, 0.25f, 0.22f, 260.f, 0.45f, 0.f};
    // forward versions = ONE hit that sends the enemy flying: he lies down and gets up again (or is K.O.d). Can be blocked.
    //                                       dmg  dur    start  end    reach  top    h      knock  stun  launch  knockdown guard
    static const AttackData fwdPunch   {11, 0.50f, 0.35f, 0.65f, 100.f, 0.55f, 0.30f, 420.f, 0.f, -420.f, true, false, nullptr};
    static const AttackData fwdKick    {14, 0.60f, 0.35f, 0.65f, 150.f, 0.25f, 0.22f, 520.f, 0.f, -380.f, true, false, nullptr};
    switch (s) {
        case State::Kick:        return kick;
        case State::StrongPunch: return fwdPunch;
        case State::StrongKick:  return fwdKick;
        default:                 return punch;
    }
}

// New fighters have their own timing, reach and strength. Legacy fighters keep
// the original attack data, including its address and two-hit references.
const AttackData& Fighter::moveData() const {
    const AttackData& base = m_airMove ? airAttackFor(m_state)
                           : (m_crouchMove ? crouchAttackFor(m_state) : attackFor(m_state));
    if (!m_style) return base;
    auto tune = [&](AttackData a) {
        a.damage = std::max(1, static_cast<int>(std::lround(a.damage * m_style->damage)));
        a.duration *= isKickState(m_state) ? m_style->kickTime : m_style->punchTime;
        a.reach *= m_style->reach;
        a.knockback *= m_style->damage;
        return a;
    };
    m_tunedMove = tune(base);
    if (base.second) {
        m_tunedSecond = tune(*base.second);
        m_tunedSecond.second = nullptr;
        m_tunedMove.second = &m_tunedSecond;
    }
    return m_tunedMove;
}

const AttackData& Fighter::fireballAttack() {
    static const AttackData fb{Config::FIREBALL_DAMAGE, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 240.f, 0.45f, 0.f};
    return fb;
}

void Fighter::sfx(const char* name, float pitch) const {
    if (m_sound) m_sound->play(name, pitch);
}

void Fighter::loadAnimations() {
    int real = 0;
    // Decode each atlas once. Original fighters and incomplete installations
    // continue through the existing folder loader below.
    if (m_style) {
        for (const std::string_view group : fighterAtlasGroups) {
            const std::string path = fighterAtlasPath(m_folder, group);
            sf::Image atlas;
            if (!atlas.loadFromFile(path)) continue;
            std::map<unsigned, Animation> rowCache;
            for (const AnimInfo& info : kAnimTable) {
                const FighterAtlasRow* entry = fighterAtlasFor(info.name);
                if (!entry || entry->atlas != group) continue;
                // Preserve the original cycle duration when an interpolated atlas is installed.
                const float frameScale = atlas.getSize().x == 320u * 19u ? 10.f / 19.f : 1.f;
                Animation anim(info.loop, info.frameTime * frameScale);
                const auto mode = info.anchorFirst ? Animation::AnchorMode::FirstFrame
                                                  : Animation::AnchorMode::Median;
                auto cached = rowCache.find(entry->row);
                const Animation* shared = cached == rowCache.end() ? nullptr : &cached->second;
                if (anim.loadFromAtlas(atlas, entry->row, mode, info.perFrameGround, shared)) {
                    if (!shared) rowCache.emplace(entry->row, anim);
                    m_anims.emplace(info.name, std::move(anim));
                    ++real;
                }
            }
        }
    }
    for (const AnimInfo& info : kAnimTable) {
        if (m_anims.find(info.name) != m_anims.end()) continue;
        const std::string realDir = m_folder + "/" + info.name;
        const std::string sampleDir = std::string(Config::SAMPLES_DIR) + "/" + m_name + "/" + info.name;
        Animation anim(info.loop, info.frameTime);
        const Animation::AnchorMode mode = info.anchorFirst ? Animation::AnchorMode::FirstFrame
                                                            : Animation::AnchorMode::Median;

        std::string source;
        if (anim.loadFromFolder(realDir, mode, info.perFrameGround)) { source = realDir; ++real; }
        else if (anim.loadFromFolder(sampleDir, mode, info.perFrameGround)) source = "SAMPLE placeholder";
        else {
            std::cout << "[" << m_name << "] " << info.name << ": no PNGs yet (put them in " << realDir << ")\n";
            continue;
        }
        std::cout << "[" << m_name << "] " << info.name << ": " << anim.frameCount()
                  << " frame(s)  <-  " << source << "\n";
        m_anims.emplace(info.name, std::move(anim));
    }

    // The air attack controller expects the jump's rise and landing frames
    // around the attack frames. Compose them for the new atlas animations.
    if (m_style) {
        const Animation* jump = findAnim("jump");
        if (jump && jump->frameCount() >= 2) {
            for (const char* name : {"air_punch", "air_punch2", "air_punch3", "air_punch4",
                                     "air_kick", "air_kick2", "air_kick3", "air_kick4"}) {
                Animation* air = findAnim(name);
                if (air && air->frameCount() == jump->frameCount()) air->addAirTransitions(*jump);
            }
        }
    }

    // One scale for ALL moves of this character, from the height of the drawn idle body
    // (not the canvas), so every character ends up exactly the same size on screen.
    auto it = m_anims.find("idle");
    if (it != m_anims.end()) {
        const float body = it->second.bodyHeight();
        if (body > 0.f) {
            m_scale = Config::SPRITE_HEIGHT / body;
        } else {                                   // body size unknown -> use the picture height
            const sf::Texture* t = it->second.currentTexture();
            if (t && t->getSize().y > 0) m_scale = Config::SPRITE_HEIGHT / static_cast<float>(t->getSize().y);
        }
    }
    std::cout << "[" << m_name << "] " << real << "/" << std::size(kAnimTable) << " moves have real art\n";
}

void Fighter::resetForRound(float startX, int facing) {
    m_health = Config::MAX_HEALTH;
    m_x = startX;
    m_y = Config::GROUND_Y;
    m_vx = m_vy = 0.f;
    m_facing = facing;
    m_walkBackward = false;
    m_flash = 0.f;
    m_fireballCd = m_uppercutCd = 0.f;
    m_specialCharge = 1.f;
    m_inputDir = 0;
    m_fireballSpawned = m_fireballPending = false;
    m_airMove = false;
    m_airSync = m_syncLanding = false;
    m_crouchMove = false;
    m_slideLatch = false;
    m_slideBack = false;
    clearBuffer();
    m_downHeld = false;
    m_jumpDir = 0;
    m_airMoveCount = 0;
    m_airTime = 0.f;
    m_punchIdx = m_kickIdx = 0;
    m_state = State::Idle;        // so the old move's picture shift is not applied to the new start position
    setState(State::Idle, true);
}

bool Fighter::pictureTravels(const Animation* a) const {
    if (!a) return false;
    for (const AnimInfo& i : kAnimTable)
        if (i.anchorFirst && findAnim(i.name) == a) return true;   // incl. jump / air art: it ends where the picture ended
    return false;
}

// The picture is drawn with the feet of its FIRST frame on m_x. If the picture travels toward the edge of
// the screen (knocked back against the wall, a lunge ...), this returns how far to pull it back so the
// whole drawn body stays on the screen instead of sticking out - the fighter just drops there.
float Fighter::pictureScreenFix(const Animation& a) const {
    const float sx = m_scale * m_facing * (m_spriteFacesRight ? 1.f : -1.f);
    const float e1 = (a.drawnLeft()  - a.anchor().x) * sx;
    const float e2 = (a.drawnRight() - a.anchor().x) * sx;
    const float left  = m_x + std::min(e1, e2);
    const float right = m_x + std::max(e1, e2);
    const float screenL = m_minX - Config::BODY_WIDTH * 0.5f;     // visible part of the stage
    const float screenR = m_maxX + Config::BODY_WIDTH * 0.5f;
    float dx = 0.f;
    if (right > screenR) dx = screenR - right;
    if (left + dx < screenL) dx = screenL - left;
    return dx;
}

std::string Fighter::animName() const {
    if (m_airMove) return "air_" + baseAnimName();
    if (m_crouchMove) {
        switch (m_state) {
            case State::Punch:       return "crouch_punch";
            case State::Kick:        return "crouch_kick";
            case State::StrongPunch: return "crouch_forward_punch";
            case State::StrongKick:  return "crouch_forward_kick";
            case State::Block:       return "crouch_block";
            case State::Hit:         return "crouch_hit";
            default: break;
        }
    }
    return baseAnimName();
}

std::string Fighter::baseAnimName() const {
    switch (m_state) {
        case State::Idle:     return "idle";
        case State::Walk:     return "walk";
        case State::Run:      return "run";
        case State::Crouch:   return "crouch";
        case State::CrouchSlide: return "crouch_forward";
        case State::Block:    return "block";
        case State::Jump:     return m_jumpDir > 0 ? "jump_forward" : (m_jumpDir < 0 ? "jump_back" : "jump");
        case State::Punch:    return "punch";
        case State::Punch2:   return "punch2";
        case State::Kick:     return "kick";
        case State::Kick2:    return "kick2";
        case State::Punch3:   return "punch3";
        case State::Punch4:   return "punch4";
        case State::Kick3:    return "kick3";
        case State::Kick4:    return "kick4";
        case State::StrongPunch: return "strong_punch";
        case State::StrongKick:  return "strong_kick";
        case State::SpecialPunch: return "special_punch";
        case State::SpecialKick:  return "special_kick";
        case State::Throw:        return "throw";
        case State::Thrown:       return "thrown";
        case State::Knockdown:   return "ko";          // same art as the KO fall
        case State::GetUp:       return "getup";
        case State::TimeWin:     return "timeup_win";
        case State::TimeLose:    return "timeup_lose";
        case State::Uppercut: return "uppercut";
        case State::Special:  return "special";
        case State::Hit:      return "hit_face";
        case State::KO:       return "ko";
        case State::Win:      return "win";
    }
    return "idle";
}

const Animation* Fighter::findAnim(const std::string& name) const {
    auto it = m_anims.find(name);
    return it == m_anims.end() ? nullptr : &it->second;
}

Animation* Fighter::findAnim(const std::string& name) {
    auto it = m_anims.find(name);
    return it == m_anims.end() ? nullptr : &it->second;
}

// The animation to show now. If a move has no art yet: run -> walk, kick/uppercut/special -> punch,
// everything else -> idle.
const Animation* Fighter::currentAnim() const {
    const Animation* a = findAnim(animName());
    if (!a && (m_airMove || m_crouchMove)) a = findAnim(baseAnimName());   // no air / crouch art yet: show the standing move
    if (!a && m_state == State::CrouchSlide) a = findAnim("crouch");   // no crouch_forward art: the crouch pose
    if (!a && m_state == State::Jump) a = findAnim("jump");   // no forward / back jump art: the normal jump
    if (!a) {
        switch (m_state) {
            case State::Throw:    a = findAnim("special_punch"); break;
            case State::Thrown:   a = findAnim("ko"); break;
            case State::Run:      a = findAnim("walk"); break;
            case State::Knockdown:
            case State::TimeLose: a = findAnim("ko"); break;
            case State::TimeWin:  a = findAnim("win"); break;
            case State::Kick3:
            case State::Kick4:                                  // no art yet: use kick 2, then kick 1
                a = findAnim("kick2");
                if (!a) a = findAnim("kick");
                if (!a) a = findAnim("punch");
                break;
            case State::Kick2:
            case State::StrongKick:
            case State::SpecialKick:
                a = findAnim("kick");
                if (!a) a = findAnim("punch");
                break;
            case State::Punch3:
            case State::Punch4:                                 // no art yet: use punch 2, then punch 1
                a = findAnim("punch2");
                if (!a) a = findAnim("punch");
                break;
            case State::Punch2:
            case State::StrongPunch:
            case State::SpecialPunch:
            case State::Kick:
            case State::Uppercut:
            case State::Special:  a = findAnim("punch"); break;
            default: break;
        }
    }
    if (!a) a = findAnim("idle");
    return a;
}

Animation* Fighter::currentAnim() {
    return const_cast<Animation*>(static_cast<const Fighter*>(this)->currentAnim());
}

void Fighter::setState(State s, bool restart, MoveVariant v) {
    if (s == m_state && !restart) return;

    const Animation* prevAnim = currentAnim();                         // the picture on screen before this change
    const State prevState = m_state;
    const std::size_t prevFrame = prevAnim ? prevAnim->frameIndex() : 0;
    const std::size_t prevCount = prevAnim ? prevAnim->frameCount() : 0;

    m_state = s;
    const bool chainMove = s == State::Punch || s == State::Punch2 || s == State::Punch3 || s == State::Punch4 ||
                           s == State::Kick || s == State::Kick2 || s == State::Kick3 || s == State::Kick4;
    if (!chainMove || v != MoveVariant::None) m_chain.clear();
    m_airMove = (v == MoveVariant::Air);        // only attacks (and the crouch block) have variants;
    m_crouchMove = (v == MoveVariant::Crouch);  // every other state clears them
    m_airSync = false;
    m_syncLanding = false;
    if (m_airMove && prevState == State::Jump && isAttackState(s)) setupAirSync(prevFrame, prevCount);

    // Moves whose picture travels inside the canvas (punches, kicks, specials, uppercut, ko / knockdown,
    // get-up, win ...): when the move ends, the fighter really STANDS where the picture ended, so the
    // next move (idle) starts from there instead of jumping back to the starting point.
    // (Not for an air move that continues the jump's picture frame by frame: the picture just goes on.)
    if (prevAnim && pictureTravels(prevAnim) && !m_airSync) {
        const float flip = m_facing * (m_spriteFacesRight ? 1.f : -1.f);
        m_x += prevAnim->footShiftX() * m_scale * flip + pictureScreenFix(*prevAnim);
    }

    m_timer = 0.f;
    m_hitDelivered = false;
    m_hitConfirmed = false;
    m_throwConnected = false;
    m_hitIndex = 0;
    m_crouchLock = 0.f;
    if (s == State::Crouch) {                   // the crouch animation always plays to the end (see m_crouchLock)
        const Animation* ca = currentAnim();
        m_crouchLock = (ca && ca->totalDuration() > 0.f) ? ca->totalDuration() : Config::CROUCH_MIN_TIME;
    }

    Animation* a = currentAnim();
    if (!a) return;
    a->reset();
    if (a == findAnim("crouch_forward")) a->restart(s == State::CrouchSlide && m_slideBack);   // back = last frame -> first frame
    if (a == findAnim("ko")) a->setTotalDuration(static_cast<float>(a->frameCount()) * 0.10f);   // undo knockdown stretching
    // An air move without its own art shows the ground art: that one is timed like the air move too.
    const bool ownArt = (a == findAnim(animName())) || ((m_airMove || m_crouchMove) && a == findAnim(baseAnimName())) ||
                        (s == State::Jump && a == findAnim("jump"));
    if (!ownArt) return;                       // fallback animation keeps its own timing

    if (s == State::SpecialPunch || s == State::SpecialKick)      // slow, last frames slower + held
        a->setTotalDurationSlowTail(moveData().duration, Config::SPECIAL_TAIL_FRACTION, Config::SPECIAL_TAIL_SLOWDOWN);
    else if (isAttackState(s)) a->setTotalDuration(moveData().duration);
    else if (s == State::CrouchSlide) a->setTotalDuration(Config::CROUCH_SLIDE_TIME);
    else if (s == State::Special) a->setTotalDuration(Config::SPECIAL_TIME);
    else if (s == State::Throw) a->setTotalDuration(Config::THROW_TIME);
    else if (s == State::Knockdown) a->setTotalDuration(KNOCKDOWN_TIME);
    else if (s == State::GetUp) a->setTotalDuration(GETUP_TIME);
    else if (s == State::Hit) a->setTotalDuration(m_hitStun);
    else if (s == State::Jump) a->setTotalDuration(Config::AIR_TIME);

    if (m_airSync) a->setFrame(m_syncStart);   // continue the jump's picture: same frame number, now with the attack's art
}

void Fighter::startAttack(State s, MoveVariant v) {
    const bool air = (v == MoveVariant::Air);
    setState(s, false, v);
    clearBuffer();                       // the press has been used
    if (air) ++m_airMoveCount;
    if (s == State::SpecialPunch || s == State::SpecialKick) m_specialCharge = 0.f;   // bar empty: recharge first
    if (!air) m_vx = 0.f;               // in the air the jump keeps its sideways speed
    const bool kickType = isKickState(s);
    const bool strong = (s == State::StrongPunch || s == State::StrongKick || s == State::SpecialPunch || s == State::SpecialKick);
    sfx(strong ? "heavy_swing" : (kickType ? "kick_swing" : "punch_swing"));
}

void Fighter::startGroundButton(ChainButton button) {
    if (m_style) {
        m_chain.begin(button);
        startAttack(button == ChainButton::Punch ? State::Punch : State::Kick);
    } else if (button == ChainButton::Punch) {
        static const State punches[] = {State::Punch, State::Punch2, State::Punch3, State::Punch4};
        startAttack(punches[punchStep()]);
        m_punchIdx = (m_punchIdx + 1) % 4;
    } else {
        static const State kicks[] = {State::Kick, State::Kick2, State::Kick3, State::Kick4};
        startAttack(kicks[kickStep()]);
        m_kickIdx = (m_kickIdx + 1) % 4;
    }
}

bool Fighter::comboReady() const {
    return m_style && m_chain.size() > 0 && m_chain.size() < 4 && !m_airMove && !m_crouchMove &&
           CombatChain::cancelWindow(attackProgress(), m_hitConfirmed);
}

std::optional<ChainButton> Fighter::nextComboButton() const {
    if (!comboReady()) return std::nullopt;
    for (const auto button : {ChainButton::Punch, ChainButton::Kick})
        if (m_chain.accepts(m_style->name, button)) return button;
    return std::nullopt;
}

bool Fighter::continueChain(const Input& in) {
    if (!comboReady() || in.special1 || in.special2 || in.specialPunch || in.specialKick) return false;
    std::optional<ChainButton> button;
    if (in.punch && m_chain.accepts(m_style->name, ChainButton::Punch)) button = ChainButton::Punch;
    else if (in.kick && m_chain.accepts(m_style->name, ChainButton::Kick)) button = ChainButton::Kick;
    if (!button || !m_chain.append(m_style->name, *button)) return false;
    static const State punches[] = {State::Punch, State::Punch2, State::Punch3, State::Punch4};
    static const State kicks[] = {State::Kick, State::Kick2, State::Kick3, State::Kick4};
    startAttack((*button == ChainButton::Punch ? punches : kicks)[m_chain.size() - 1]);
    return true;
}

bool Fighter::throwActive() const {
    return m_state == State::Throw && !m_throwConnected &&
           m_timer >= Config::THROW_GRAB_START && m_timer <= Config::THROW_GRAB_END;
}

bool Fighter::canBeThrown() const {
    return m_y >= Config::GROUND_Y && m_state != State::Thrown && m_state != State::Throw &&
           m_state != State::Hit && m_state != State::Knockdown && m_state != State::GetUp &&
           m_state != State::KO && m_state != State::Win && m_state != State::TimeWin && m_state != State::TimeLose;
}

void Fighter::beginThrown() {
    setState(State::Thrown, true);
    m_vx = m_vy = 0.f;
}

void Fighter::placeThrown(float x, float y, int facing, float progress) {
    if (m_state != State::Thrown) return;
    m_x = std::clamp(x, m_minX, std::max(m_minX, m_maxX));
    m_y = std::min(y, Config::GROUND_Y);
    m_vx = m_vy = 0.f;
    m_facing = facing;
    if (Animation* a = currentAnim(); a && a->frameCount()) {
        const float t = std::clamp(progress, 0.f, 1.f);
        a->setFrame(static_cast<std::size_t>(t * static_cast<float>(a->frameCount() - 1)));
    }
}

void Fighter::releaseThrown() {
    if (m_state != State::Thrown) return;
    setState(State::Idle, true);
    m_y = Config::GROUND_Y;
    m_vx = m_vy = 0.f;
}

const AttackData& Fighter::throwAttack() {
    static const AttackData data{16, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 340.f, 0.f, -430.f, true, true, nullptr};
    return data;
}

void Fighter::startUppercut() {
    setState(State::Uppercut, true);
    clearBuffer();
    m_vx = m_facing * 140.f;          // a little hop forward and up, like a dragon punch
    m_vy = -420.f;
    m_uppercutCd = Config::UPPERCUT_COOLDOWN;
    sfx("uppercut_swing");
}

void Fighter::startFireball() {
    setState(State::Special, true);
    clearBuffer();
    m_vx = 0.f;
    m_fireballCd = Config::FIREBALL_COOLDOWN * (m_style ? m_style->projectileCooldown : 1.f);
    m_fireballSpawned = false;
}

// Jumping and a punch / kick key was pressed: the air version of the next punch / kick (1..4, same cycle as
// on the ground). Direction keys and special motions change nothing in the air - always a plain air punch / kick.
void Fighter::tryAirMove(const Input& in) {
    if (m_airMoveCount >= Config::AIR_MOVES_PER_JUMP) return;
    if (Config::GROUND_Y - m_y < Config::AIR_MOVE_MIN_HEIGHT) return;       // too close to the floor

    if (in.punch || in.special1 || in.special2) {
        static const State punches[4] = {State::Punch, State::Punch2, State::Punch3, State::Punch4};
        startAttack(punches[punchStep()], MoveVariant::Air);
        m_punchIdx = (m_punchIdx + 1) % 4;
    } else if (in.kick) {
        static const State kicks[4] = {State::Kick, State::Kick2, State::Kick3, State::Kick4};
        startAttack(kicks[kickStep()], MoveVariant::Air);
        m_kickIdx = (m_kickIdx + 1) % 4;
    }
}

// Air art with rise + attack + fall frames (more frames than the jump art): it follows the jump frame by frame.
//   rise frames  = the first R frames, as many as the jump goes up (Config::JUMP_RISE_FRAMES, or half the jump)
//   fall frames  = the last J - R frames, as many as the jump comes down
//   attack frames = everything in between (N - J of them)
// Started on jump frame k (while rising) -> it continues with ITS frame k.
void Fighter::setupAirSync(std::size_t prevJumpFrame, std::size_t jumpFrames) {
    const Animation* air = findAnim(animName());           // the air_<move> art itself (not the ground fallback)
    if (!air || air->empty() || jumpFrames < 2) return;
    const std::size_t n = air->frameCount();
    if (n <= jumpFrames) return;                            // old-style art: only the attack, played as before

    std::size_t rise = Config::JUMP_RISE_FRAMES > 0 ? static_cast<std::size_t>(Config::JUMP_RISE_FRAMES) : (jumpFrames + 1) / 2;
    rise = std::clamp<std::size_t>(rise, 1, jumpFrames - 1);

    m_syncJ = jumpFrames;
    m_syncR = rise;
    m_syncA = n - jumpFrames;
    const std::size_t start = std::min(prevJumpFrame, rise);   // already falling: the attack frames start at once
    m_syncStart = (start >= rise) ? 0 : start;
    m_syncRiseTime = static_cast<float>(rise - start) * Config::AIR_RISE_FRAME_TIME *
                     (10.f / static_cast<float>(jumpFrames));
    m_airSync = true;
}

std::size_t Fighter::airSyncFrame() const {
    const std::size_t R = m_syncR, A = m_syncA, J = m_syncJ;
    const float D = std::max(0.001f, moveData().duration);
    std::size_t idx;
    if (m_syncLanding) {                                                 // landing frames, on the floor
        const float frameTime = Config::AIR_LAND_FRAME_TIME * (10.f / static_cast<float>(J));
        idx = R + A + static_cast<std::size_t>(m_syncLandT / frameTime);
    } else if (m_timer < m_syncRiseTime) {                               // the rest of the rise frames
        const float frameTime = Config::AIR_RISE_FRAME_TIME * (10.f / static_cast<float>(J));
        idx = std::min(R - 1, m_syncStart + static_cast<std::size_t>(m_timer / frameTime));
    } else if (m_timer < m_syncRiseTime + D) {                           // the attack frames
        const float f = (m_timer - m_syncRiseTime) / D;
        idx = R + std::min(A - 1, static_cast<std::size_t>(f * static_cast<float>(A)));
    } else {                                                             // fall frames: the same frame as the jump would show
        const float t = std::clamp(m_airTime / Config::AIR_TIME, 0.f, 0.9999f);
        const std::size_t jumpIdx = std::min(J - 1, static_cast<std::size_t>(t * static_cast<float>(J)));
        idx = A + std::max(jumpIdx, R);
    }
    return std::min(idx, J + A - 1);
}

// An attack / cast is over. On the ground -> idle. In the air -> back to the falling jump pose, at the
// same moment of the jump animation as if the air move had not happened.
// ---- input buffer ----
// A key press is a single frame (true only on the frame the key goes down). If the fighter is busy at that moment
// (finishing a move, hit-stop freeze, a slow frame) the press used to be lost - "the button did not work".
// Now the press is remembered for INPUT_BUFFER_TIME and used as soon as the fighter can act.
void Fighter::bufferPresses(const Input& in) {
    const bool now[kBufN] = {in.punch, in.kick, in.jump, in.special1, in.special2, in.specialPunch, in.specialKick};
    const float time = m_style && m_chain.size() ? Config::COMBO_BUFFER_TIME : Config::INPUT_BUFFER_TIME;
    for (int i = 0; i < kBufN; ++i) if (now[i]) m_buf[i] = time;
}

void Fighter::applyBuffered(Input& in) {
    bool* flags[kBufN] = {&in.punch, &in.kick, &in.jump, &in.special1, &in.special2, &in.specialPunch, &in.specialKick};
    for (int i = 0; i < kBufN; ++i) if (m_buf[i] > 0.f) *flags[i] = true;
}

void Fighter::clearBuffer() {
    for (float& b : m_buf) b = 0.f;
}

void Fighter::sampleInput(const Fighter& opponent, bool inputEnabled) {
    if (!inputEnabled || !m_controller || !m_controller->canSampleWhileFrozen()) return;
    bufferPresses(m_controller->poll(*this, opponent));
}

// Back to the crouch state. replay = false: the fighter was already sitting (after a crouch attack / block / hit):
// show the last frame. replay = true (after the crouch slide): the whole crouch animation plays again.
void Fighter::enterCrouchHeld(bool replay) {
    setState(State::Crouch);
    m_vx = 0.f;
    if (!replay) {
        m_crouchLock = 0.f;
        if (Animation* a = currentAnim()) a->update(a->totalDuration());
    }
}

void Fighter::finishMove() {
    if (m_crouchMove && m_downHeld) {
        enterCrouchHeld();                                   // still holding down -> stay crouched
    } else if (m_airMove && m_y < Config::GROUND_Y) {
        setState(State::Jump);
        if (Animation* a = currentAnim()) a->update(m_airTime);
    } else {
        setState(State::Idle);
        m_vx = 0.f;
    }
}

bool Fighter::takeFireball(Projectile& out) {
    if (!m_fireballPending) return false;
    m_fireballPending = false;
    out.x = m_x + m_facing * (Config::BODY_WIDTH * 0.5f + 30.f);
    // Folder name compared case-insensitively ("KYO", "Kyo", "kyo" all work).
    std::string upperName = m_name;
    for (char& c : upperName) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));

    if (m_style) {
        out.size = Config::FIREBALL_SIZE * m_style->projectileSize;
        out.y = m_style->projectileHeight < 0.f
            ? Config::GROUND_Y - out.size * 0.5f
            : m_y - Config::FIGHTER_HEIGHT * m_style->projectileHeight;
        out.x += m_facing * std::max(0.f, out.size - Config::FIREBALL_SIZE) * 0.5f;
    }
    else if (upperName == "IORI" || upperName == "KYO")
    {
        // IORI and KYO: the fireball rolls along the floor - jump over it.
        const float sizeMul = 3.f;                                  // 3x the original fireball size (IORI and KYO)
        out.size = Config::FIREBALL_SIZE * sizeMul;
        out.y = Config::GROUND_Y - out.size * 0.5f;                 // bottom of the ball touches the floor
        out.x += m_facing * (out.size - Config::FIREBALL_SIZE) * 0.5f;   // bigger ball starts a bit further out
    }
    else
    {
        out.size = Config::FIREBALL_SIZE;
        out.y = m_y - Config::FIGHTER_HEIGHT * 0.7f;               // others: chest/head height, crouching ducks it, jumping clears it
    }
    out.vx = m_facing * Config::FIREBALL_SPEED * (m_style ? m_style->projectileSpeed : 1.f);
    out.facing = m_facing;
    out.baseY = out.y;
    out.waveAmplitude = m_style ? m_style->waveAmplitude : 0.f;
    out.time = 0.f;
    out.alive = true;
    return true;
}

void Fighter::update(float dt, const Fighter& opponent, bool inputEnabled) {
    m_timer += dt;
    if (m_crouchLock > 0.f) m_crouchLock -= dt;
    m_flash = std::max(0.f, m_flash - dt);
    m_fireballCd = std::max(0.f, m_fireballCd - dt);
    m_uppercutCd = std::max(0.f, m_uppercutCd - dt);
    m_specialCharge = std::min(1.f, m_specialCharge + dt / Config::SPECIAL_RECHARGE_TIME);
    const bool onGround = m_y >= Config::GROUND_Y;
    if (onGround) { m_airTime = 0.f; m_airMoveCount = 0; }     // a new jump may use its air move again
    else m_airTime += dt;

    Input in;
    if (inputEnabled) in = m_controller->poll(*this, opponent);
    m_lastInput = in;
    for (float& b : m_buf) if (b > 0.f) b -= dt;               // remembered presses get older
    {
        const bool stunned = (m_state == State::Hit || m_state == State::Knockdown || m_state == State::GetUp ||
                              m_state == State::KO || m_state == State::Win || m_state == State::TimeWin ||
                              m_state == State::TimeLose);
        if (stunned || !inputEnabled) clearBuffer();            // nothing is kept through a stun
        else { bufferPresses(in); applyBuffered(in); }
    }
    m_inputDir = (in.right ? 1 : 0) - (in.left ? 1 : 0);
    m_downHeld = in.down;
    if (!(in.down && in.run && m_inputDir != 0)) m_slideLatch = false;   // a new double-tap may slide again

    // Auto-block: holding the back key while the opponent attacks (close enough to reach us) or an
    // enemy fireball is flying at us acts as the block key.
    {
        constexpr float AUTO_BLOCK_RANGE = 300.f;
        const bool holdingBack = (m_facing == 1 && in.left && !in.right) || (m_facing == -1 && in.right && !in.left);
        const bool meleeThreat = opponent.isAttacking() && std::abs(opponent.m_x - m_x) <= AUTO_BLOCK_RANGE;
        const bool crouchDash = in.down && in.run;          // crouch + double back = crouch slide back, not a guard
        if (holdingBack && onGround && !crouchDash && !in.punch && !in.kick && (meleeThreat || m_projectileThreat)) in.block = true;   // back + punch/kick = a normal attack instead of the guard
        // Crouching + back = crouch block, always (no enemy attack needed)
        if (holdingBack && in.down && !in.run && onGround && !in.punch && !in.kick) in.block = true;
    }

    switch (m_state) {
        case State::Idle:
        case State::Walk:
        case State::Run:
        case State::Crouch:
            if (onGround) {
                // Always face the opponent. No turn animation: the sprite just flips instantly
                // (e.g. right after landing from a jump over the other player).
                // Turn only when the opponent has crossed COMPLETELY: his centre must be a whole body width
                // (almost) past ours. While the two bodies are still inside each other, nobody flips.
                const float turnDist = Config::BODY_WIDTH * 0.9f;
                if (opponent.m_x > m_x + turnDist) m_facing = 1;
                else if (opponent.m_x < m_x - turnDist) m_facing = -1;

                const int dir = (in.right ? 1 : 0) - (in.left ? 1 : 0);
                const bool holdingForward = (dir == m_facing);
                // The crouch animation must finish: until it has, the fighter cannot stand / jump / walk off,
                // even if the keys were released (attacks, guard and hits still work).
                const bool crouchLocked = (m_state == State::Crouch && m_crouchLock > 0.f);
                if (in.block) {
                    setState(State::Block, false, in.down ? MoveVariant::Crouch : MoveVariant::None);   // down + block = crouch block
                    m_vx = 0.f;
                } else if (holdingForward && !in.down && in.punch && in.kick) {
                    setState(State::Throw, true);
                    m_vx = 0.f;
                    clearBuffer();
                } else if (in.special2 && uppercutReady()) {
                    startUppercut();
                } else if (in.special1 && fireballReady()) {
                    startFireball();
                } else if (!in.down && in.specialPunch && specialReady()) {   // double forward + punch = special punch (launcher), bar must be full
                    startAttack(State::SpecialPunch);
                } else if (!in.down && in.specialKick && specialReady()) {    // double forward + kick = special kick (launcher), bar must be full
                    startAttack(State::SpecialKick);
                } else if (in.down && (in.punch || in.special1 || in.special2)) {   // crouching: down + punch (+ forward)
                    startAttack(holdingForward ? State::StrongPunch : State::Punch, MoveVariant::Crouch);
                } else if (in.down && in.kick) {                        // crouching: down + kick (+ forward)
                    startAttack(holdingForward ? State::StrongKick : State::Kick, MoveVariant::Crouch);
                } else if (in.punch && holdingForward) {                // forward + punch = strong punch
                    startAttack(State::StrongPunch);
                } else if (in.punch || in.special1 || in.special2) {   // special on cooldown -> plain punch
                    startGroundButton(ChainButton::Punch);
                } else if (in.kick && holdingForward) {                 // forward + kick = strong kick
                    startAttack(State::StrongKick);
                } else if (in.kick) {
                    startGroundButton(ChainButton::Kick);
                } else if (in.jump && !in.down && !crouchLocked) {                       // crouch has priority: no jump while down is held
                    m_jumpDir = (dir == 0) ? 0 : (dir == m_facing ? 1 : -1);   // picks jump / jump_forward / jump_back art
                    setState(State::Jump);
                    m_vy = Config::JUMP_SPEED;
                    m_vx = dir * Config::JUMP_VX * (m_style ? m_style->movement : 1.f);
                    clearBuffer();
                    sfx("jump");
                } else if (in.down || crouchLocked) {
                    // Crouch has priority over standing moves (no jump, no walking while down is held).
                    // Crouch + DOUBLE-tap forward = the crouch_forward sequence, crouch + DOUBLE-tap back = the same sequence
                    // backwards. It plays to the end, the fighter may pass through the enemy. One slide per double-tap (m_slideLatch).
                    if (in.down && dir != 0 && in.run && !m_slideLatch) {
                        m_slideLatch = true;
                        m_slideBack = !holdingForward;         // crouch + double BACK = the same frames played backwards
                        setState(State::CrouchSlide, true);
                        // art that moves the picture does the travelling itself; without art a plain slide shows the move
                        m_vx = dir * (findAnim("crouch_forward") ? Config::CROUCH_SLIDE_SPEED
                                                                 : Config::CROUCH_SLIDE_PLACEHOLDER_SPEED);
                    } else {
                        if (m_state != State::Crouch) setState(State::Crouch);
                        m_vx = 0.f;
                    }
                } else if (dir != 0) {
                    const bool forward = (dir == m_facing);
                    if (forward && in.run) {
                        setState(State::Run);
                        m_walkBackward = false;
                        m_vx = dir * Config::RUN_SPEED * (m_style ? m_style->movement : 1.f);
                    } else {
                        setState(State::Walk);
                        m_walkBackward = !forward;     // walking backwards = walk frames in reverse
                        m_vx = dir * Config::WALK_SPEED * (m_style ? m_style->movement : 1.f);
                    }
                } else {
                    setState(State::Idle);
                    m_vx = 0.f;
                }
                clearBuffer();      // the fighter could act this frame: every press has been used or deliberately ignored
            }
            break;

        case State::CrouchSlide:
            // The slide is not interrupted by letting go of the keys (only by being hit, or - see below - by an attack).
            // Why the attack cancel exists: "down, forward, punch" repeated quickly makes the 2nd forward press a
            // DOUBLE-TAP, which starts this slide a few frames BEFORE the punch key arrives. The punch then used to be
            // thrown away (it was only remembered for INPUT_BUFFER_TIME) = "sometimes it works, sometimes it doesn't".
            if (Config::CROUCH_SLIDE_ATTACK_CANCEL && in.down &&
                (in.punch || in.kick || in.special1 || in.special2)) {
                const int slideDir = (in.right ? 1 : 0) - (in.left ? 1 : 0);
                const bool fwd = (slideDir == m_facing);
                m_vx = 0.f;
                if (in.punch || in.special1 || in.special2) startAttack(fwd ? State::StrongPunch : State::Punch, MoveVariant::Crouch);
                else                                        startAttack(fwd ? State::StrongKick  : State::Kick,  MoveVariant::Crouch);
                break;
            }
            // Then crouching again (full crouch animation), at the place where the picture ended.
            if (m_timer >= Config::CROUCH_SLIDE_TIME) {
                enterCrouchHeld(true);                     // crouching again: the whole crouch animation plays
            }
            break;

        case State::Block:
            m_vx *= (1.f - std::min(1.f, dt * 8.f));      // pushback from blocked hits fades out
            if (!in.block) {
                if (in.down) enterCrouchHeld(); else setState(State::Idle);
            } else if (in.down != m_crouchMove) {                // down pressed / released while guarding: other art
                setState(State::Block, true, in.down ? MoveVariant::Crouch : MoveVariant::None);
            }
            break;

        case State::Punch:
        case State::Punch2:
        case State::Punch3:
        case State::Punch4:
        case State::Kick:
        case State::Kick2:
        case State::Kick3:
        case State::Kick4:
        case State::StrongPunch:
        case State::StrongKick:
        case State::SpecialPunch:
        case State::SpecialKick:
        case State::Uppercut:
            if (const AttackData& base = moveData(); base.second) {   // 2-hit move: 2nd window opens -> hit again
                const int idx = (attackProgress() >= base.second->activeStart) ? 1 : 0;
                if (idx != m_hitIndex) { m_hitIndex = idx; m_hitDelivered = false; m_hitConfirmed = false; }
            }
            if (m_airMove && m_airSync) {
                // synced air art: the move has no end of its own - the fighter stays in it until he lands (see physics below)
            } else if (m_timer >= moveData().duration) {
                finishMove();
            } else if (continueChain(in)) {
                // The next numbered animation starts only after a clean hit.
            } else if (m_style && m_chain.size() && !m_airMove && !m_crouchMove &&
                       CombatChain::cancelWindow(attackProgress(), m_hitConfirmed) &&
                       specialReady() && (in.specialPunch || in.specialKick)) {
                // A confirmed ground attack can finish with a charged special.
                startAttack(in.specialPunch ? State::SpecialPunch : State::SpecialKick);
            } else if (m_hitDelivered && !m_airMove && m_state != State::Uppercut &&
                       m_state != State::SpecialPunch && m_state != State::SpecialKick) {
                // Cancel: a punch or kick that has hit can be cancelled into a special -> combos
                if (in.special2 && uppercutReady())      startUppercut();
                else if (in.special1 && fireballReady()) startFireball();
            }
            break;

        case State::Throw:
            m_vx = 0.f;
            if (m_timer >= Config::THROW_TIME) setState(State::Idle);
            break;
        case State::Thrown:
            m_vx = m_vy = 0.f;   // the match coordinates the shared throw arc
            break;

        case State::Special:
            m_vx = 0.f;
            if (!m_fireballSpawned && m_timer >= Config::SPECIAL_TIME * (m_style ? 0.60f : 0.4f)) {
                m_fireballSpawned = true;
                m_fireballPending = true;
                sfx("fireball");
            }
            if (m_timer >= Config::SPECIAL_TIME) setState(State::Idle);
            break;

        case State::Hit:
            m_vx *= (1.f - std::min(1.f, dt * 6.f));
            if (m_timer >= m_hitStun) {
                if (m_crouchMove && m_downHeld) enterCrouchHeld();     // still holding down: stay crouched
                else { setState(State::Idle); m_vx = 0.f; }
            }
            break;

        case State::Knockdown:
            // flies off, slides a bit, lies there (ko art), then the get-up starts
            m_vx *= (1.f - std::min(1.f, dt * (m_y >= Config::GROUND_Y ? 4.f : 0.3f)));
            if (onGround && m_timer >= KNOCKDOWN_TIME) { setState(State::GetUp); m_vx = 0.f; }
            break;

        case State::GetUp:
            m_vx = 0.f;
            if (m_timer >= GETUP_TIME) setState(State::Idle);
            break;

        case State::KO:
            m_vx *= (1.f - std::min(1.f, dt * 4.f));
            break;

        case State::Win:
        case State::TimeWin:
        case State::TimeLose:
            m_vx = 0.f;
            break;

        case State::Jump:
            tryAirMove(in);                 // punch / kick while jumping = the air version
            break;
    }

    // The match places the thrown fighter and selects their pose.
    if (m_state == State::Thrown) return;

    // physics
    m_vy += Config::GRAVITY * dt;
    m_y += m_vy * dt;
    m_x += m_vx * dt;
    if (m_y >= Config::GROUND_Y) {
        m_y = Config::GROUND_Y;
        m_vy = 0.f;
        if (m_state == State::Jump) { setState(State::Idle); m_vx = 0.f; }
        else if (m_airMove && m_airSync) {                           // landed during an air move with synced art
            m_vx = 0.f;
            if (!m_syncLanding) {
                if (m_timer >= m_syncRiseTime + moveData().duration) {
                    setState(State::Idle);                          // the art's own fall frames already brought him down
                } else {
                    m_syncLanding = true;                           // touched down early: play the landing frames on the floor
                    m_syncLandT = 0.f;
                }
            } else {
                m_syncLandT += dt;
                if (m_syncLandT >= static_cast<float>(m_syncJ - m_syncR) * Config::AIR_LAND_FRAME_TIME *
                                   (10.f / static_cast<float>(m_syncJ))) setState(State::Idle);
            }
        }
        else if (m_airMove) { setState(State::Idle); m_vx = 0.f; }   // landed during an air move: it ends
    }
    // (not while getting up: the fighter may lie closer to the edge than a standing body can, and
    //  pushing him inward would make him pop)
    if (m_state != State::GetUp) m_x = std::clamp(m_x, m_minX, std::max(m_minX, m_maxX));

    if (Animation* a = currentAnim()) {
        const bool crouchBack = (m_state == State::CrouchSlide && m_slideBack && a == findAnim("crouch_forward"));
        a->setReversed((m_state == State::Walk && m_walkBackward && a == findAnim("walk")) || crouchBack);
        if (m_airMove && m_airSync) a->setFrame(airSyncFrame());   // follows the jump instead of its own clock
        else a->update(dt);
    }
}

sf::FloatRect Fighter::hurtbox() const {
    // lying on the floor / getting up: nothing to hit (no hit while down)
    if (m_state == State::Knockdown || m_state == State::GetUp || m_state == State::Thrown)
        return sf::FloatRect(sf::Vector2f(m_x, m_y), sf::Vector2f(0.f, 0.f));
    const float half = Config::BODY_WIDTH * 0.5f;
    const float h = Config::FIGHTER_HEIGHT * ((m_state == State::Crouch || m_state == State::CrouchSlide || m_crouchMove) ? Config::CROUCH_HEIGHT : 1.f);
    return sf::FloatRect(sf::Vector2f(m_x - half, m_y - h), sf::Vector2f(Config::BODY_WIDTH, h));
}

sf::FloatRect Fighter::attackBox() const {
    if (!isAttackState(m_state)) return sf::FloatRect();
    const AttackData& a = hitData();
    const float w = Config::BODY_WIDTH * 0.5f + a.reach;
    const float left = (m_facing > 0) ? m_x : m_x - w;
    return sf::FloatRect(sf::Vector2f(left, m_y - Config::FIGHTER_HEIGHT * a.boxTop),
                         sf::Vector2f(w, Config::FIGHTER_HEIGHT * a.boxHeight));
}

// How far we are through the attack (0..1). Normal attacks: by time. Special punch / kick: by FRAME,
// because their frames have different lengths (slow ending) - so the hit windows stay on the right pictures.
float Fighter::attackProgress() const {
    if (m_airMove && m_airSync) {                         // synced air art: the hit windows belong to the ATTACK frames only
        if (m_syncLanding) return 2.f;                    // already landing: no hit any more
        return (m_timer - m_syncRiseTime) / moveData().duration;   // < 0 while the rest of the rise frames play
    }
    if (m_state == State::SpecialPunch || m_state == State::SpecialKick) {
        const Animation* a = findAnim(animName());
        if (!a && (m_airMove || m_crouchMove)) a = findAnim(baseAnimName());   // variant showing the standing art
        if (a && !a->empty()) return a->frameProgress();
    }
    return m_timer / moveData().duration;
}

const AttackData& Fighter::hitData() const {
    const AttackData& base = moveData();
    return (base.second && m_hitIndex == 1) ? *base.second : base;
}

const AttackData* Fighter::activeAttack() const {
    if (!isAttackState(m_state) || m_hitDelivered) return nullptr;
    const AttackData& a = hitData();
    const float p = attackProgress();
    return (p >= a.activeStart && p <= a.activeEnd) ? &a : nullptr;
}

HitResult Fighter::takeHit(const AttackData& attack, int attackerFacing) {
    // Guarding works against anything that comes from the front - except the special punch / kick
    // (knockdown attacks): they break the guard, hit anyway and send the victim flying.
    if (m_state == State::Block && attackerFacing != m_facing && !attack.breaksGuard) {
        const int chip = std::max(1, static_cast<int>(std::lround(attack.damage * Config::BLOCK_CHIP)));
        m_health = std::max(1, m_health - chip);               // a block can never kill
        m_vx = attackerFacing * attack.knockback * Config::BLOCK_KNOCKBACK;
        return HitResult::Blocked;
    }

    const bool wasCrouched = (m_state == State::Crouch) || (m_state == State::CrouchSlide) || m_crouchMove;   // hit while crouching: crouch_hit art
    m_health -= attack.damage;
    m_vx = attackerFacing * attack.knockback;
    m_hitStun = attack.hitStun;
    m_flash = Config::FLASH_TIME;
    if (attack.launch < 0.f) m_vy = attack.launch;
    if (m_health <= 0) {
        m_health = 0;
        m_vx *= 1.5f;
        m_vy = std::min(m_vy, -350.f);   // small pop up when knocked out
        setState(State::KO, true);
    } else if (attack.knockdown) {
        setState(State::Knockdown, true);      // flies off, then gets up (health left)
    } else {
        setState(State::Hit, true, wasCrouched ? MoveVariant::Crouch : MoveVariant::None);
    }
    return HitResult::Hit;
}

void Fighter::declareWinner(bool onTime) { m_vx = 0.f; setState(onTime ? State::TimeWin : State::Win, true); }
void Fighter::loseOnTime()    { m_vx = 0.f; setState(State::TimeLose, true); }
void Fighter::knockOut()      { setState(State::KO, true); }

void Fighter::nudgeX(float dx) {
    m_x = std::clamp(m_x + dx, m_minX, std::max(m_minX, m_maxX));
}

// A dark ellipse on the floor under the fighter. It shrinks and fades while he is in the air.
void Fighter::drawShadow(sf::RenderTarget& target) const {
    const float height = std::max(0.f, Config::GROUND_Y - m_y);
    const float k = std::clamp(1.f - height / 700.f, 0.35f, 1.f);
    sf::CircleShape s(1.f, 32);
    s.setOrigin(sf::Vector2f(1.f, 1.f));
    s.setScale(sf::Vector2f(Config::SHADOW_WIDTH * 0.5f * k, Config::SHADOW_HEIGHT * 0.5f * k));
    s.setPosition(sf::Vector2f(m_x, Config::GROUND_Y - 2.f));
    s.setFillColor(sf::Color(0, 0, 0, static_cast<std::uint8_t>(120.f * k)));
    target.draw(s);
}

void Fighter::draw(sf::RenderTarget& target, bool debug) const {
    const Animation* anim = currentAnim();
    const sf::Texture* tex = anim ? anim->currentTexture() : nullptr;

    if (tex) {
        sf::Sprite sprite(*tex);
        // Origin = the anchor (middle between the feet, on the floor), so every move stands on the same
        // spot and flipping left/right happens exactly around the feet.
        sprite.setOrigin(anim->anchor());
        const float travelFix = pictureTravels(anim) ? pictureScreenFix(*anim) : 0.f;   // stay on the screen
        sprite.setPosition(sf::Vector2f(m_x + travelFix, m_y));
        const float flip = m_facing * (m_spriteFacesRight ? 1.f : -1.f);
        float scaleY = m_scale;
        // No crouch / block art yet -> squash the idle picture / tint it, so the move is still visible
        if ((m_state == State::Crouch || m_state == State::CrouchSlide) && !findAnim("crouch") && !findAnim(animName())) scaleY *= 0.65f;
        if (m_crouchMove && !findAnim(animName())) scaleY *= 0.65f;      // no crouch art yet: standing art, squashed
        if (m_state == State::Block && !findAnim("block")) sprite.setColor(sf::Color(150, 190, 255));
        sprite.setScale(sf::Vector2f(m_scale * flip, scaleY));
        target.draw(sprite);

        if (m_flash > 0.f) {                       // white flash on the victim (additive blending)
            sf::Sprite glow = sprite;
            glow.setColor(sf::Color(255, 255, 255, static_cast<std::uint8_t>(190.f * m_flash / Config::FLASH_TIME)));
            sf::RenderStates rs;
            rs.blendMode = sf::BlendAdd;
            target.draw(glow, rs);
        }
    } else {
        // no art yet -> coloured box so the game is still playable
        sf::FloatRect hb = hurtbox();
        sf::RectangleShape body(sf::Vector2f(hb.size.x, hb.size.y));
        body.setPosition(sf::Vector2f(hb.position.x, hb.position.y));
        body.setFillColor(m_flash > 0.f ? sf::Color::White : m_placeholder);
        target.draw(body);

        sf::RectangleShape nose(sf::Vector2f(20.f, 14.f));   // shows facing direction
        nose.setFillColor(sf::Color::White);
        nose.setPosition(sf::Vector2f(m_facing > 0 ? hb.position.x + hb.size.x - 4.f : hb.position.x - 16.f, hb.position.y + 40.f));
        target.draw(nose);

        if (isAttackState(m_state)) {
            sf::FloatRect ab = attackBox();
            sf::RectangleShape fist(sf::Vector2f(ab.size.x, ab.size.y));
            fist.setPosition(sf::Vector2f(ab.position.x, ab.position.y));
            fist.setFillColor(sf::Color(255, 255, 255, 140));
            target.draw(fist);
        }
    }

    if (debug) {
        sf::FloatRect hb = hurtbox();
        sf::RectangleShape h(sf::Vector2f(hb.size.x, hb.size.y));
        h.setPosition(sf::Vector2f(hb.position.x, hb.position.y));
        h.setFillColor(sf::Color::Transparent);
        h.setOutlineColor(m_state == State::Block ? sf::Color::Cyan : sf::Color::Green);
        h.setOutlineThickness(2.f);
        target.draw(h);
        if (isAttackState(m_state)) {
            sf::FloatRect ab = attackBox();
            sf::RectangleShape a(sf::Vector2f(ab.size.x, ab.size.y));
            a.setPosition(sf::Vector2f(ab.position.x, ab.position.y));
            a.setFillColor(sf::Color::Transparent);
            a.setOutlineColor(activeAttack() ? sf::Color::Red : sf::Color(120, 0, 0));
            a.setOutlineThickness(2.f);
            target.draw(a);
        }
    }
}
