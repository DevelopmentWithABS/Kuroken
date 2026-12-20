#pragma once
// All game settings in one place. Change numbers here to tune the game.
namespace Config {
    // ---- asset folders ----
    //   assets/characters/<NAME>/<move>/1.png, 2.png, 3.png ...
    //   assets/backgrounds/london.gif            (a single picture / GIF)
    //   assets/backgrounds/<stage>/1_sky.png ... (a folder of layers = parallax stage)
    //   assets/sounds/punch.wav ...              (see assets/sounds/README.txt)
    constexpr const char* CHARACTERS_DIR  = "assets/characters";
    constexpr const char* BACKGROUNDS_DIR = "assets/backgrounds";
    constexpr const char* SAMPLES_DIR     = "assets/_samples";   // placeholder art, used only when real art is missing
    constexpr const char* SOUNDS_DIR      = "assets/sounds";          // music.(ogg|mp3|wav|flac) lives here
    constexpr const char* SFX_DIR         = "assets/sounds/sfx";      // all sound effects (same for every character)

    // Fighters the menu cursors start on (folder names)
    constexpr const char* DEFAULT_P1 = "RYO";
    constexpr const char* DEFAULT_P2 = "IORI";

    constexpr float WIN_W = 1280.f;
    constexpr float WIN_H = 720.f;
    constexpr float GROUND_Y = 650.f;        // y position of the floor (feet)

    // ---- size ----
    constexpr float FIGHTER_HEIGHT = 300.f;  // height of the hurtbox (collision), not the drawing
    constexpr float SPRITE_HEIGHT = 260.f;   // on-screen height of the DRAWN body - same for every character
    constexpr float BODY_WIDTH = 90.f;       // width of the body (hurtbox)
    constexpr float CROUCH_HEIGHT = 0.5f;    // crouching hurtbox = this fraction of FIGHTER_HEIGHT (punches fly over it)

    // ---- movement ----
    constexpr float GRAVITY = 2400.f;
    constexpr float JUMP_SPEED = -1200.f;    // apex ~300 px: high enough to jump OVER the other player
    constexpr float JUMP_VX = 450.f;         // sideways speed during a jump
    constexpr float WALK_SPEED = 320.f;
    constexpr float RUN_SPEED = WALK_SPEED * 2.2f;   // run = 2.2x walk (must stay at least 2x)
    constexpr float DOUBLE_TAP_TIME = 0.25f; // double-tap forward within this time = run
    constexpr float AIR_TIME = 2.f * (-JUMP_SPEED) / GRAVITY;

    // ---- match ----
    constexpr int   MAX_HEALTH = 100;
    constexpr int   ROUNDS_TO_WIN = 2;       // first to win 2 rounds wins the match
    constexpr float ROUND_TIME = 60.f;       // seconds per round

    // ---- blocking ----
    constexpr float BLOCK_CHIP = 0.2f;       // a blocked hit still does 20% damage (never kills)
    constexpr float BLOCK_KNOCKBACK = 0.4f;  // blocked hits push 40% as far

    // ---- special moves ----
    constexpr float SPECIAL_WINDOW = 0.6f;       // the whole motion must be entered within this time
    constexpr float SPECIAL_TIME = 0.55f;        // length of the fireball cast
    constexpr float FIREBALL_COOLDOWN = 1.2f;
    constexpr float UPPERCUT_COOLDOWN = 1.0f;
    constexpr float FIREBALL_SPEED = 650.f;
    constexpr float FIREBALL_SIZE = 90.f;        // on-screen height of the fireball picture
    constexpr int   FIREBALL_DAMAGE = 10;

    // Special punch / special kick (back + punch / back + kick) - slow, readable animation.
    // The hit windows in Fighter.cpp are measured in FRAMES (0..1 of the picture sequence), so
    // changing these times never moves the hit away from the frame where the punch / kick lands.
    constexpr float SPECIAL_PUNCH_TIME = 1.30f;   // total length of the special punch (was 0.75)
    constexpr float SPECIAL_KICK_TIME  = 1.50f;   // total length of the special kick  (was 0.90)
    constexpr float SPECIAL_TAIL_FRACTION = 0.30f; // the LAST 30% of the frames play slower ...
    constexpr float SPECIAL_TAIL_SLOWDOWN = 3.0f;  // ... the very last frame is held this many times longer

    // Special punch / kick can't be spammed: using one empties the special bar, the next one is possible
    // only when the bar is full again (the bar is shown under the health bar while it recharges).
    constexpr float SPECIAL_RECHARGE_TIME = 6.0f;   // seconds until the bar is full again

    // Cornered fighter (back against the wall, opponent pressing on him): holding forward for this long
    // lets him slip through to the other side instead of being stuck.
    constexpr float CORNER_ESCAPE_TIME = 0.35f;

    // Crouch + double forward = the crouch_forward sequence (art "crouch_forward"), plays to the end.
    constexpr float CROUCH_MIN_TIME = 0.2f;                  // crouch lasts at least this long when there is no crouch art
    constexpr float CROUCH_SLIDE_TIME = 0.55f;               // length of the sequence (the art is stretched to it)
    constexpr float CROUCH_SLIDE_SPEED = 0.f;                // extra sideways speed WITH art (the picture itself travels)
    constexpr float CROUCH_SLIDE_PLACEHOLDER_SPEED = 420.f;  // sideways speed while there is no crouch_forward art yet
    // true  = a punch / kick pressed while the crouch slide is playing cancels it into the crouching attack
    //         (so "crouch, forward, punch" is never swallowed when the forward key was tapped twice by accident).
    // false = the slide is a committed sequence that nothing interrupts (old behaviour; the press is lost).
    constexpr bool  CROUCH_SLIDE_ATTACK_CANCEL = true;

    constexpr float FIREBALL_FORWARD_WINDOW = 0.15f;   // down held: forward must be pressed this close to the punch to be a fireball
    constexpr float INPUT_BUFFER_TIME = 0.12f;   // a key press that comes too early (fighter busy / game frozen) is kept this long
    constexpr float COMBO_BUFFER_TIME = 0.16f;
    constexpr float THROW_TIME = 0.72f;
    constexpr float THROW_GRAB_START = 0.12f;
    constexpr float THROW_GRAB_END = 0.30f;
    constexpr float THROW_RELEASE_TIME = 0.32f;
    constexpr float THROW_RANGE = 135.f;

    // ---- air moves (attacking while jumping) ----
    // Punch / kick pressed while jumping = the AIR punch 1-4 / kick 1-4 (whatever direction is held).
    // Art folders: assets/characters/<NAME>/air_punch, air_punch2 ... air_kick4 (+ jump_forward, jump_back).
    constexpr int   AIR_MOVES_PER_JUMP = 1;        // how many air moves one jump allows
    constexpr float AIR_KICK_SLOWDOWN = 1.6f;      // air kicks 1-4 last this many times longer (animation plays slower)
    constexpr float AIR_MOVE_MIN_HEIGHT = 50.f;    // must be at least this high above the floor to start one

    // ---- air attack art that follows the jump frame by frame ----
    // An air_<move> folder with MORE frames than the jump folder is read as one full sequence:
    //     [ rise frames (same count as the jump's)  |  attack frames  |  fall / landing frames (same count as the jump's) ]
    // Pressed while rising on jump frame k -> the attack art continues from ITS frame k. After the attack frames the
    // fall frames follow the jump's own fall, frame for frame, down to the landing. Folders with as many (or fewer)
    // frames as the jump keep the old behaviour (only the attack is shown, then back to the jump pose).
    constexpr int   JUMP_RISE_FRAMES = 0;          // frames of the jump that go UP (0 = automatic: half of the jump frames)
    constexpr float AIR_RISE_FRAME_TIME = 0.05f;   // the rest of the rise frames play this fast (seconds per frame) before the attack frames
    constexpr float AIR_LAND_FRAME_TIME = 0.05f;   // touched the floor before the fall frames played: they play this fast (seconds per frame)

    // ---- combos ----
    constexpr float COMBO_DAMAGE_STEP = 0.10f;   // each extra hit of a combo does 10% less damage ...
    constexpr float COMBO_MIN_SCALE = 0.40f;     // ... down to 40%
    constexpr float COMBO_STUN_STEP = 0.08f;     // and stuns a bit shorter (so it can't go on forever)
    constexpr float COMBO_DISPLAY_TIME = 1.6f;

    // ---- hit streak (the "N HITS" counter) ----
    // Every hit that lands adds 1. The streak ends when the fighter is hit himself, or when
    // STREAK_GAP_TIME seconds pass without a new hit.
    constexpr float STREAK_GAP_TIME = 2.0f;
    constexpr int   STREAK_POWER_START = 5;      // above this many hits the power starts to grow ...
    constexpr float STREAK_POWER_STEP = 0.10f;   // ... +10% damage for every extra hit ...
    constexpr float STREAK_POWER_MAX = 2.0f;     // ... up to x2
    constexpr int   STREAK_FULL_AURA = 10;       // this many hits above the start = strongest particle effect

    // ---- game feel ----
    constexpr float HIT_STOP = 0.07f;        // freeze for a moment when a hit lands
    constexpr float HIT_STOP_BLOCK = 0.04f;
    constexpr float HIT_STOP_KO = 0.18f;
    constexpr float FLASH_TIME = 0.12f;      // victim flashes white
    constexpr float SHAKE_HIT = 5.f;         // screen shake (pixels)
    constexpr float SHAKE_HEAVY = 9.f;       // kick / uppercut
    constexpr float SHAKE_KO = 16.f;
    constexpr float SHADOW_WIDTH = 150.f;    // floor shadow under each fighter
    constexpr float SHADOW_HEIGHT = 26.f;

    // ---- sound ----
    constexpr float MASTER_VOLUME = 70.f;    // 0..100 (M key = mute)
    constexpr float MUSIC_VOLUME = 35.f;     // relative to the sound effects
    constexpr float SFX_VOLUME = 45.f;      // volume of every sound effect (0-100). Lower = smaller sounds

    // ---- camera ----
    constexpr float CAMERA_SMOOTHING = 12.f;     // higher = camera follows tighter, lower = smoother (per second)
    constexpr float SEPARATION_SPEED = 900.f;    // how fast overlapping fighters are pushed apart (pixels / second)

    // ---- parallax backgrounds ----
    constexpr float PARALLAX_MIN = 0.10f;    // slowest (far) layer; the last (front) layer moves 1:1
}
