# KUROKEN – Source Code Documentation

A 2D, two-player fighting game written in C++17 with SFML 3. It supports local versus play, a single-player mode against a computer opponent with three difficulty levels, gamepads, rebindable keys, parallax stages and sprite animation loaded from folders of PNG files.

This document describes the contents of `src/`: how the program is organised, how each class works, how a match flows, what every move does, how assets are loaded, and which values can be tuned.

\---

## Table of Contents

1. [Overview](#1-overview)
2. [Building and Running](#2-building-and-running)
3. [Project Layout](#3-project-layout)
4. [Architecture](#4-architecture)
5. [Game Flow](#5-game-flow)
6. [Controls](#6-controls)
7. [Moves and Combat](#7-moves-and-combat)
8. [Class Reference](#8-class-reference)
9. [Assets](#9-assets)
10. [Configuration Reference (`Config.h`)](#10-configuration-reference-configh)
11. [Computer Opponent (AI)](#11-computer-opponent-ai)
12. [Rendering and HUD](#12-rendering-and-hud)
13. [Debug Tools](#13-debug-tools)
14. [Extending the Game](#14-extending-the-game)
15. [Notes and Known Limitations](#15-notes-and-known-limitations)

\---

## 1\. Overview

|Item|Value|
|-|-|
|Window title|KUROKEN|
|Window size|1280 × 720 (fixed, not resizable)|
|Frame rate|60 FPS limit, delta time clamped to 0.05 s|
|Language|C++17 (`std::filesystem`, `std::optional`, `std::clamp`)|
|Library|SFML 3 (Graphics, Window, System, Audio)|
|Bundled library|`stb\_image.h` (used only for decoding animated GIFs)|
|Size|About 3,900 lines of project code, not counting `stb\_image.h`|
|Default fighters|`RYO` (player 1) and `IORI` (player 2)|

Main features:

* Local two-player versus mode and a one-player mode against the CPU (easy, normal, hard).
* Normal attacks (four punches and four kicks that cycle), strong attacks, crouching attacks, air attacks, a fireball, an uppercut and a two-hit special punch / special kick.
* Blocking with chip damage, automatic blocking by holding back, and a crouch block.
* Combo damage scaling and a hit streak that increases damage after five hits.
* Hit-stop, screen shake, hit sparks and power-up particles.
* Stages that can be a still image, an animated GIF, or a folder of parallax layers, with a camera that follows the fighters.
* Keyboard and gamepad input, with in-game key rebinding saved to `controls.cfg`.
* Fighters are defined entirely by folders of PNG files. Missing animations fall back to other animations, and missing art falls back to coloured boxes, so the game stays playable with partial art.

\---

## 2\. Building and Running

The archive contains only the source files. It has no build script. Requirements:

* A C++17 compiler.
* SFML 3.x with the System, Window, Graphics and Audio modules. The code uses the SFML 3 API (`sf::Event::getIf<>`, `sf::Vector2u` constructors, `openFromFile`, scoped `sf::Keyboard::Key`), so SFML 2.x will not compile.

An example `CMakeLists.txt` (not part of the archive):

```cmake
cmake\_minimum\_required(VERSION 3.16)
project(KUROKEN CXX)
set(CMAKE\_CXX\_STANDARD 17)
set(CMAKE\_CXX\_STANDARD\_REQUIRED ON)

find\_package(SFML 3 REQUIRED COMPONENTS System Window Graphics Audio)

file(GLOB SRC src/\*.cpp)
add\_executable(KUROKEN ${SRC})
target\_link\_libraries(KUROKEN PRIVATE SFML::System SFML::Window SFML::Graphics SFML::Audio)
```

**Working directory.** All asset paths are relative (`assets/characters`, `assets/backgrounds`, `assets/sounds`, `assets/\_samples`, `assets/font.ttf`) and `controls.cfg` is written next to them. Run the executable from the folder that contains `assets/`.

**Startup errors.** `main()` catches `std::exception` and prints `Error: ...` to `stderr`. The game throws in two cases:

* No usable font is found (see [Assets](#9-assets)).
* No characters are found (no folder in `assets/characters` or `assets/\_samples` with an `idle` sub-folder).

\---

## 3\. Project Layout

```
src/
├── main.cpp               Entry point
├── Config.h               All tunable numbers and asset folder names
├── Game.h / Game.cpp      Main loop, match flow, combat resolution, camera, HUD, asset scanning
├── Fighter.h / .cpp       One fighter: state machine, moves, physics, hit boxes, drawing
├── Controller.h           Abstract controller + the Input struct
├── HumanController.h/.cpp Keyboard / gamepad controller with motion-input detection
├── CpuController.h/.cpp   Computer opponent
├── Controls.h             Key / gamepad bindings, controls.cfg save and load
├── ControlsScreen.h       F3 screen: rebind keys and test input
├── InputState.h           Event-based key press latches (so quick taps are never lost)
├── Animation.h / .cpp     Frame sequences loaded from folders or GIFs, anchors, timing
├── Background.h / .cpp    Stage backgrounds: still, GIF, or parallax layers
├── Menu.h / Menu.cpp      Title, character select, options and stage select screens
├── HealthBar.h / .cpp     Health bar with the yellow "recent damage" trail
├── SoundManager.h / .cpp  Sound effects and looping music
├── Projectile.h           Fireball data
├── Text.h                 drawText helper (outlined text)
├── NaturalSort.h          Human-style file name ordering (2.png before 10.png)
├── Utils.h                File extension helpers
└── stb\_image.h            Third-party image decoder (GIF only here)
```

\---

## 4\. Architecture

### 4.1 Overview

```
                            main()
                              │
                            Game ───────────────────────────────┐
        ┌───────────┬─────────┼───────────┬──────────┐          │
      Menu     ControlsScreen  │        Background  SoundManager  HealthBar ×2
        │                      │
        │              Fighter P1      Fighter P2
        │                  │                │
        │            Controller\*      Controller\*
        │              (Human)       (Human or Cpu)
        │                  │
        │            Controls  ←→  InputState   (singletons)
        └─ MatchSetup (menu choices) ──► Game::beginMatch()
```

### 4.2 Design ideas

* **Controllers are interchangeable.** `Fighter` owns a `std::unique\_ptr<Controller>` and only calls `poll()` to get an `Input` struct. It does not know whether the input comes from a keyboard, a gamepad or the AI. This is the abstraction and polymorphism in the design.
* **Fighter handles the individual, Game handles the interaction.** `Fighter` knows its own state, physics, hit boxes and drawing. `Game` decides whether an attack hits, applies damage scaling, spawns projectiles, separates overlapping fighters, moves the camera and runs the round flow.
* **Data-driven moves.** Each attack is an `AttackData` struct (damage, timing, reach, hit box, knockback, stun, launch). Ground, air and crouch versions of the same move have their own tables.
* **Data-driven art.** The table `kAnimTable` in `Fighter.cpp` lists every animation name and how it should be loaded. Art for a move is simply a folder with the same name.
* **Singletons** are used for `Controls::get()` and `InputState::get()` because both represent global hardware state.
* **Graceful degradation.** Missing sounds are silent. Missing art falls back to similar art, then to the idle picture, then to coloured boxes. Missing stages fall back to a plain floor.

### 4.3 Update order inside one frame

`Game::run()` calls `handleEvents()`, `update(dt)` and `render()` in a loop. `Game::update(dt)` does the following, in order:

1. Returns immediately if the window has no focus (the game pauses) or the F3 controls screen is open.
2. Calls `SoundManager::update()` to free finished sounds.
3. If in the menu, updates the menu and returns.
4. Updates effects: screen shake decay, sparks and particles (these keep running during hit-stop).
5. If hit-stop is active, counts it down, lets both fighters record key presses with `sampleInput()`, and returns. The fight is frozen.
6. Adds `dt` to the state timer, expires hit streaks and spawns power particles.
7. Updates the background (animated GIFs).
8. Clears stale key latches if the match is not in the `Fighting` state.
9. `applyFighterBounds()`, then `update()` on both fighters, `separateFighters()`, `updateCamera()`.
10. Ends combos when the victim is no longer in the `Hit` state, and updates both health bars.
11. Runs the state-specific logic (see [Game Flow](#5-game-flow)).

\---

## 5\. Game Flow

### 5.1 Game states (`GameState`)

|State|Meaning|Ends when|
|-|-|-|
|`Menu`|Title / select screens|`Menu::handleKey` returns true (stage confirmed)|
|`RoundIntro`|"ROUND n" for 1.2 s, then "FIGHT!" (the fight sound plays at 1.2 s)|State timer reaches 2.2 s|
|`Fighting`|Input enabled, attacks resolved, clock runs|A fighter reaches 0 health, or time runs out|
|`RoundOver`|"K.O." or "TIME UP" and a result line|3 seconds pass|
|`MatchOver`|"<name> WINS THE MATCH!"|Enter (play again), Backspace or Esc (menu)|

### 5.2 Menu flow

```
Title ──► Character Select ──► Options ──► Stage Select ──► match starts
  ▲            │ Esc               │ Esc          │ Esc
  └─ Esc ──────┘◄──────────────────┘◄─────────────┘
```

* **Title.** Five items: 1 Player Easy, 1 Player Normal, 1 Player Hard, 2 Players, Quit. The cursor starts on Normal. Esc or Backspace quits.
* **Character select.**

  * In a 1-player game, the player's keys (A/D or Left/Right, with F, Enter or Space to lock in) choose the player's fighter first and then the opponent. The opponent is picked automatically until chosen by hand (`defaultOpponent`: RYO gets IORI, IORI gets RYO, anyone else gets IORI).
  * In a 2-player game, player 1 uses A/D + F and player 2 uses Left/Right + Comma. Both can choose the same fighter.
  * Esc unlocks the last locked fighter, or goes back to the title.
* **Options.** "Health bars" (1 to 5, wraps around) and "Round time" (60 s, 120 s or infinite). One "health bar" equals one round that must be won.
* **Stage select.** Left/Right (or A/D) cycle through `RANDOM` and every stage found. Enter or F starts the match.

### 5.3 Match and round rules

* A **match** ends when one fighter has won `roundsToWin` rounds (default 2, set by the "health bars" option).
* A **round** ends when:

  * a fighter reaches 0 health (K.O.), or
  * the timer reaches 0 and the round time is not infinite (TIME UP). The fighter with more health wins; equal health is a **draw** and the round is replayed without increasing the round number.
* On a time-up win the winner plays `timeup\_win` and the loser plays `timeup\_lose`. On a K.O. the winner plays `win`.
* At the start of every round both fighters are reset to full health at 40% of the screen width apart, centred on the stage, and all projectiles, sparks, particles and streaks are cleared.
* The HUD shows one yellow marker per remaining "life" for each fighter. A lost round empties one marker.

### 5.4 Hit resolution (`Game::applyHit`)

When an attack box overlaps the opponent's hurtbox, `applyHit` runs:

1. **Combo detection.** If the victim is still in the `Hit` state, the attacker's combo counter increases; otherwise it restarts at 1.
2. **Combo scaling.**

   * Damage is reduced by 10% for every extra hit in the combo, down to a minimum of 40% (never below 1).
   * Hit stun is shortened by 8% per extra hit, down to 50%.
3. **Hit streak power.** Streak counts every landed hit and resets when the fighter is hit or 2 seconds pass without a hit. After 5 hits, each additional hit adds +10% damage, capped at ×2.
4. `Fighter::takeHit` applies the damage and returns `Hit` or `Blocked`.
5. **Blocked:** combo is reset to 0, a blue spark appears, the block sound plays, and a short hit-stop (0.04 s) occurs.
6. **Hit:** the hit sound plays (lower pitch for heavy hits: damage of 12 or more, or a knockdown), hit-stop (0.07 s, 0.18 s for a K.O.), screen shake (5, 9 or 16 px), the streak is updated, the victim's streak is reset, and a burst of power particles appears if the attacker is above the streak threshold.

Both players' attacks are checked before either is applied, so trades on the same frame are fair.

### 5.5 Fighter separation and the corner escape

`Game::separateFighters` keeps the two fighters from standing inside each other:

* Fighters closer than `BODY\_WIDTH` at similar height are pushed apart at up to `SEPARATION\_SPEED` pixels per second, so they slide apart rather than teleport.
* `m\_sepSign` remembers which fighter is on the left. This stays fixed while they overlap, which prevents the flicker that happened when the side flipped every frame.
* The crouch slide passes through the opponent, so no pushing happens while either fighter is sliding.
* **Corner escape.** If a fighter with his back to a wall keeps walking toward the opponent for `CORNER\_ESCAPE\_TIME` (0.35 s), the two swap sides, so nobody is stuck.
* If one fighter is pinned against the screen edge, the other receives the remaining push.

### 5.6 Camera

The background is scaled to the window height, which usually makes it wider than the window. The extra width is the "stage". The camera:

* targets the midpoint between the two fighters, clamped to the stage;
* eases toward that target with an exponential smoothing factor (`CAMERA\_SMOOTHING`);
* is rounded to whole pixels for drawing to avoid shimmering;
* snaps instantly when a round starts or a new stage is loaded (`updateCamera()` with no `dt`).

Fighters may move anywhere on the stage as long as they stay on screen (`applyFighterBounds`), so they can never be further apart than one screen width.

\---

## 6\. Controls

### 6.1 Default bindings

|Action|Player 1|Player 2|
|-|-|-|
|Move left|A|Left arrow|
|Move right|D|Right arrow|
|Crouch|S or Left Ctrl|Down arrow or Right Ctrl|
|Jump|W|Up arrow|
|Punch|F|, (comma)|
|Kick|G|. (period)|
|Block|H|/ (slash)|

Every action has two key slots. By default only crouch uses the second slot, on the Ctrl keys. The Ctrl keys are wired separately on most keyboards, so "crouch + forward + punch" is more likely to register while other keys are held.

### 6.2 Gamepad

Each player has a gamepad number (default pad 0 for player 1, pad 1 for player 2, or -1 for none). Pad input works together with the keyboard.

|Action|Pad input|
|-|-|
|Left / right|D-pad or left stick X|
|Crouch|Stick down or D-pad down|
|Jump|Button 0 (A), stick up or D-pad up|
|Punch|Button 2 (X)|
|Kick|Button 3 (Y)|
|Block|Button 1, 4 or 5 (B, LB, RB)|

The dead zone is 50%. If the D-pad up and down directions are swapped on your pad, set `POV\_UP\_IS\_POSITIVE` to `false` in `Controls.h`.

### 6.3 Global keys

|Key|Where|Effect|
|-|-|-|
|F1|Match|Show hit boxes (hurtbox green or cyan when blocking, attack box red when active)|
|F2|Match|Key test overlay (actions the game receives from each player)|
|F3|Anywhere|Open or close the controls screen|
|Tab|Match|Cycle to the next stage|
|M|Anywhere|Mute or unmute|
|Esc|Match|Return to the menu|
|Enter|Match over|Play again|
|Backspace|Match over|Return to the menu|

### 6.4 Controls screen (F3)

|Key|Effect|
|-|-|
|Tab|Switch between player 1 and player 2|
|Up / Down|Select a row (an action, or the gamepad row)|
|Left / Right|Select slot 1 or 2, or change the gamepad number|
|Enter|Capture a new key for the selected slot (Esc cancels)|
|Backspace / Delete|Clear the selected slot|
|F5|Reset all bindings to defaults|
|F3 / Esc|Save and close|

While the screen is open, a dot beside each action turns green when the game currently receives that action. This helps find buttons the keyboard hardware does not report ("ghosting"). Enter, Tab, Esc and F1 to F5 are reserved and cannot be bound. A key can only be bound to one action per player (assigning it removes the old binding).

### 6.5 `controls.cfg`

Written to the working directory whenever a binding changes or the screen closes. Plain text, loaded at startup:

```
# KUROKEN controls. ...
p1.left=0,-1
p1.down=18,37
p1.pad=0
p2.punch=...
```

* Each line is `p<1|2>.<action>=<slot1>,<slot2>` where the values are SFML key codes and `-1` means unused.
* `p<1|2>.pad=<number>` sets the gamepad (-1 to 7 when loaded).
* Invalid key codes are ignored and the current key is kept. Delete the file to restore defaults.

### 6.6 Motion inputs

`HumanController` converts raw input into the special-move flags in `Input`. "Forward" always means toward the direction the fighter currently faces. It records `D` (down pressed) and `F` (forward pressed) tokens with timestamps, keeps at most 8, and a motion only counts if all its tokens were entered within `SPECIAL\_WINDOW` (0.6 s).

|Move|Input|Detection|
|-|-|-|
|Fireball|Down, forward, punch|Tokens `DF`. If down is still held, forward must have been pressed within 0.15 s of the punch (otherwise it is a crouching forward punch)|
|Uppercut|Forward, down, forward, punch|Tokens `FDF`|
|Special punch|Double forward + punch|Tokens `FF`, or running forward|
|Special kick|Double forward + kick|Tokens `FF`, or running forward|
|Run|Double-tap a direction and hold|Second press within 0.25 s (`DOUBLE\_TAP\_TIME`)|
|Crouch slide|Crouch + double-tap a direction|See below|

**Why events and polling are both used.** Polling `sf::Keyboard::isKeyPressed` once per frame can miss a key that is pressed and released between two frames. `InputState` records press events from the window and offers `takePress()` and `takeTap()` latches, so quick taps are not lost. `HumanController::held()` and `pressedOnce()` combine polling with these latches.

**Input buffer.** Presses of punch, kick, jump and the special flags are remembered for `INPUT\_BUFFER\_TIME` (0.12 s) inside `Fighter`. If the fighter is busy when the key is pressed, the action still happens when he can act. Keys are also sampled during hit-stop. The buffer is cleared during stuns.

\---

## 7\. Moves and Combat

### 7.1 Move overview

|Move|How to perform|Notes|
|-|-|-|
|Punch 1 to 4|Punch|Cycles 1, 2, 3, 4, then back to 1|
|Kick 1 to 4|Kick|Cycles the same way|
|Strong punch|Forward + punch|Slow, high knockback|
|Strong kick|Forward + kick|Slowest, longest reach|
|Crouch punch / kick|Down + punch / kick|Low hit box, passes under high hits|
|Crouch forward punch / kick|Down + forward + punch / kick|One hit that knocks the enemy down. Can be blocked|
|Air punch / kick|Punch / kick while jumping|One air move per jump, minimum 50 px above floor. Direction keys do not matter|
|Fireball|Down, forward, punch|1.2 s cooldown|
|Uppercut|Forward, down, forward, punch|1.0 s cooldown, anti-air, launches|
|Special punch|Double forward + punch|Two hits, cannot be blocked, knockdown. Needs a full special bar|
|Special kick|Double forward + kick|Same as the special punch with a longer reach|
|Crouch slide|Crouch + double-tap forward or back|Passes through the enemy. Back plays the animation reversed|
|Block|Block key, or hold back while the enemy attacks|See 7.4|
|Jump|Jump key|Straight, forward or back depending on held direction|

Special cases:

* If the fireball or uppercut input is performed while its cooldown is running, it becomes a normal punch.
* A normal ground attack that has hit can be **cancelled** into a fireball or uppercut (not from air moves, uppercut or special punch/kick).
* During a crouch slide, pressing punch or kick while still holding down **cancels** the slide into the crouching attack (`CROUCH\_SLIDE\_ATTACK\_CANCEL`). This prevents "down, forward, punch" from being swallowed when the second forward press counted as a double-tap.
* Crouch has priority over jumping and walking while down is held. The crouch animation always plays to the end (`m\_crouchLock`) before the fighter can stand or jump.
* Using a special punch or kick empties the special bar. It refills in 6 seconds and is shown under the health bar only while recharging.

### 7.2 `AttackData` fields

|Field|Meaning|
|-|-|
|`damage`|Health removed|
|`duration`|Total length of the attack in seconds|
|`activeStart`, `activeEnd`|Hit window as a fraction (0 to 1) of the attack|
|`reach`|How far the attack extends past the body edge, in pixels|
|`boxTop`|Top of the hit box above the feet, as a fraction of `FIGHTER\_HEIGHT`|
|`boxHeight`|Height of the hit box, as a fraction of `FIGHTER\_HEIGHT`|
|`knockback`|Horizontal speed given to the victim|
|`hitStun`|How long the victim is stunned (seconds)|
|`launch`|Vertical speed given to the victim (negative is up, 0 is none)|
|`knockdown`|The victim flies off, lies down and gets up (or is K.O.d)|
|`breaksGuard`|Blocking does not work against it|
|`second`|Data of a second hit (its `activeStart/End` are the second window)|

The hit box is a rectangle from the fighter's centre (in the facing direction) with width `BODY\_WIDTH/2 + reach`.

### 7.3 Attack tables

Values are `damage / duration (s) / hit window / reach (px) / knockback / hit stun (s) / launch`. The vertical position of each box is set by `boxTop` and `boxHeight` in `Fighter.cpp`.

**Ground attacks**

|Move|Damage|Duration|Hit window|Reach|Knockback|Stun|Launch|
|-|-|-|-|-|-|-|-|
|Punch 1|8|0.40|0.30–0.60|80|200|0.45|–|
|Punch 2|9|0.42|0.30–0.60|90|220|0.45|–|
|Punch 3|10|0.44|0.30–0.60|95|230|0.45|–|
|Punch 4|11|0.46|0.32–0.62|100|260|0.48|–|
|Kick 1|12|0.55|0.35–0.65|115|320|0.50|–|
|Kick 2|13|0.58|0.35–0.65|120|340|0.50|–|
|Kick 3|14|0.60|0.35–0.65|125|350|0.50|–|
|Kick 4|15|0.62|0.36–0.66|130|370|0.52|–|
|Strong punch|15|0.70|0.45–0.70|105|420|0.65|–|
|Strong kick|19|0.85|0.45–0.70|145|480|0.70|–|
|Uppercut|14|0.60|0.15–0.50|70|160|0.55|−650|
|Fireball (projectile)|10|–|–|–|240|0.45|–|

**Special punch and kick (two hits, guard-breaking)**

|Move|Hit|Damage|Duration|Window|Reach|Knockback|Stun|Launch|Result|
|-|-|-|-|-|-|-|-|-|-|
|Special punch|1|5|1.30|0.25–0.40|110|80|0.55|−330|Pop-up|
|Special punch|2|9|(same)|0.55–0.75|110|520|–|−500|Knockdown|
|Special kick|1|7|1.50|0.25–0.38|150|80|0.65|−330|Pop-up|
|Special kick|2|11|(same)|0.55–0.72|150|600|–|−550|Knockdown|

The windows of these two moves are measured in **animation frames** (`Animation::frameProgress`), not in time, because the last frames play slower (`SPECIAL\_TAIL\_FRACTION`, `SPECIAL\_TAIL\_SLOWDOWN`). This keeps the hit on the right picture even if the duration is changed.

**Crouching attacks**

|Move|Damage|Duration|Window|Reach|Knockback|Stun|Launch|Note|
|-|-|-|-|-|-|-|-|-|
|Crouch punch|7|0.35|0.30–0.60|75|160|0.40|–||
|Crouch kick|10|0.45|0.35–0.65|120|260|0.45|–|Very low box|
|Crouch forward punch|11|0.50|0.35–0.65|100|420|–|−420|Knockdown, blockable|
|Crouch forward kick|14|0.60|0.35–0.65|150|520|–|−380|Knockdown, blockable|

**Air attacks** (shorter than on the ground, with a lower hit box so a jump-in can hit a standing or crouching enemy)

|Move|Damage|Duration|Window|Reach|Knockback|Stun|
|-|-|-|-|-|-|-|
|Air punch 1 to 4|8, 9, 10, 11|0.35, 0.36, 0.38, 0.40|0.25–0.65 (punch 4: 0.27–0.67)|75, 80, 85, 90|180, 200, 210, 230|0.45, 0.45, 0.45, 0.48|
|Air kick 1 to 4|12, 13, 14, 15|(0.45, 0.47, 0.49, 0.50) × `AIR\_KICK\_SLOWDOWN`|0.30–0.70 (kick 4: 0.31–0.71)|100, 105, 110, 115|280, 300, 310, 330|0.50, 0.50, 0.50, 0.52|

Landing ends an air move immediately.

### 7.4 Blocking

* **Block key.** Enters the `Block` state while held. If down is also held, the crouch block art (`crouch\_block`) is used.
* **Automatic block by holding back.** When the fighter is on the ground, holds only the back direction, is not pressing punch or kick, and either the opponent is attacking within 300 px or an enemy fireball is flying toward him, the block is applied automatically. Holding back + down always gives a crouch block, even without a threat.
* **Crouch + double back** is a crouch slide backwards, not a guard.
* **Effect of a block.** The hit only works from the front. The victim takes 20% of the damage (`BLOCK\_CHIP`, minimum 1) and the block can never reduce health below 1. Knockback is 40% of normal (`BLOCK\_KNOCKBACK`).
* **Guard break.** Attacks with `breaksGuard` (special punch and kick) ignore blocking.

### 7.5 Fighter states (`State`)

`Idle`, `Walk`, `Run`, `Crouch`, `CrouchSlide`, `Block`, `Jump`, `Punch`, `Punch2`, `Punch3`, `Punch4`, `Kick`, `Kick2`, `Kick3`, `Kick4`, `StrongPunch`, `StrongKick`, `SpecialPunch`, `SpecialKick`, `Uppercut`, `Special` (the fireball cast), `Hit`, `Knockdown`, `GetUp`, `KO`, `Win`, `TimeWin`, `TimeLose`.

`MoveVariant` (`None`, `Air`, `Crouch`) is not a separate state. It is a flag set when the state is entered. It selects the attack table (`attackFor`, `airAttackFor`, `crouchAttackFor`) and the animation name (`air\_\*`, `crouch\_\*`).

Important transitions:

* **Idle / Walk / Run / Crouch** are the "free" states. Input priority on the ground is: block, uppercut, fireball, special punch, special kick, crouching punch, crouching kick, strong punch, normal punch, strong kick, normal kick, jump, crouch (and crouch slide), walk or run, idle.
* **Attacks** return to idle (or to the crouch pose if down is still held, or to the falling jump pose for air moves) when the duration ends.
* **Hit** lasts for the attack's stun time. **Knockdown** lasts at least 1.0 s and until the fighter is on the ground, then goes to **GetUp** (0.6 s, no hurtbox). A hit that brings health to 0 goes to **KO** instead, with a small pop-up.
* A fighter lying down (`Knockdown`, `GetUp`) has a zero-size hurtbox and cannot be hit.
* The fireball is created 40% of the way through the 0.55 s cast.

### 7.6 Fireballs

* Speed 650 px/s, size 90 px, 1.2 s cooldown, 10 damage.
* Spawns in front of the caster. For most fighters it is at chest height (ducking avoids it, jumping clears it). The fighter named `IORI` is special-cased in `Fighter::takeFireball`: his fireball is twice as big and rolls along the floor, so it must be jumped.
* The projectile uses the art in `fireball/`. Without art, a glowing orange circle is drawn.
* Projectiles are removed on hit or when they leave the stage (120 px margin).
* `Game` tells each fighter when an enemy fireball is approaching within 400 px so that holding back blocks it.

\---

## 8\. Class Reference

### 8.1 `Game` (`Game.h` / `Game.cpp`)

The central class. Owns the window, font, sound, menu, controls screen, both fighters, both health bars, the background and all effect lists.

|Member|Purpose|
|-|-|
|`Game()`|Creates the window, loads controls and the font, scans characters and stages, loads sound, opens the menu|
|`run()`|Main loop|
|`handleEvents()`|Window events, key latches, global keys, menu keys|
|`update(dt)`, `render()`|Per-frame logic and drawing|
|`beginMatch()` / `createFighters()`|Build fighters (human or CPU for player 2), load a stage (chosen or random)|
|`startMatch()`, `startRound()`, `finishRound()`, `returnToMenu()`|Match and round flow|
|`resolveAttacks()`|Check both attack boxes against hurtboxes|
|`applyHit()`|Damage scaling, streaks, effects|
|`updateProjectiles()`|Spawn, move, hit-test and remove fireballs|
|`separateFighters()`, `applyFighterBounds()`, `updateCamera()`|Positioning|
|`scanCharacters()`, `scanStages()`, `loadBackground()`, `loadFont()`|Asset discovery|
|`drawHud()`, `drawProjectiles()`, `drawSparks()`, `drawParticles()`, `spawnPowerParticles()`|Drawing|

Effects data: `Spark` (a ring that expands for 0.25 s, blue when blocked, yellow when hit) and `Particle` (an additive-blended circle that rises and fades, up to 500 at a time).

Only one background is kept in memory at a time because large GIFs use a lot of RAM.

### 8.2 `Fighter` (`Fighter.h` / `Fighter.cpp`)

|Area|Members|
|-|-|
|Setup|constructor (`characterName`, controller, `spriteFacesRight`), `loadAnimations()`, `resetForRound()`, `setSound()`|
|Per-frame|`update()`, `sampleInput()` (during hit-stop)|
|Combat|`activeAttack()`, `attackBox()`, `hurtbox()`, `takeHit()`, `takeFireball()`, `fireballAttack()`, `markHitDelivered()`, `setProjectileThreat()`|
|Round flow|`declareWinner()`, `loseOnTime()`, `knockOut()`, `nudgeX()`, `setBounds()`|
|Queries|`name()`, `health()`, `isDead()`, `x()`, `y()`, `facing()`, `state()`, `isAttacking()`, `specialReady()`, `specialCharge()`, `inputDir()`, `atWall()`, `isAirMove()`, `isCrouchMove()`|
|Drawing|`draw()`, `drawShadow()`|

How the picture is positioned:

* Each animation has an **anchor** (the middle between the feet on the floor). The sprite origin is set to the anchor, so every move stands on the same spot and left-right flipping happens around the feet.
* All moves of one fighter share a single scale, calculated so the drawn body of the `idle` animation is `SPRITE\_HEIGHT` (260 px) tall. Every character ends up the same size on screen, whatever the canvas size of the PNG files.
* For animations whose picture travels inside the canvas (jump, attacks, knockdown and so on, marked `anchorFirst` in the table), the fighter's real position is moved to where the picture ended when the move finishes (`setState`). `pictureScreenFix()` keeps the drawn body on the screen.
* The hurtbox is 90 × 300 px (half the height when crouching), independent of the drawing.
* Without art, the fighter is drawn as a coloured box with a white "nose" for the facing direction.

Other details:

* The fighter always faces the opponent. He only turns when the opponent's centre is at least 0.9 body widths past his own, so there is no flicker while the two overlap.
* Walking backwards plays the walk frames in reverse.
* Hit flash: a white additive copy of the sprite fades over 0.12 s.
* Shadow: a dark ellipse under each fighter that shrinks and fades with height.

### 8.3 `Controller`, `HumanController`, `CpuController`

`Controller` is the abstract interface: `Input poll(const Fighter\& self, const Fighter\& opponent)` and `canSampleWhileFrozen()`.

`Input` fields: `left`, `right`, `down`, `run`, `block` (held states), and `jump`, `punch`, `kick`, `special1` (fireball), `special2` (uppercut), `specialPunch`, `specialKick` (true only on the frame they are triggered).

`HumanController` reads one player's keys and pad through `Controls` and implements the motion inputs described in [6.6](#66-motion-inputs). It returns `true` from `canSampleWhileFrozen()`. `CpuController` is described in [Section 11](#11-computer-opponent-ai).

### 8.4 `Controls` and `ControlsScreen`

`Controls` (singleton) stores two key slots per action per player plus a gamepad number, provides `isDown()`, `padDown()`, `hint()` (the HUD control text), `keyName()`, and `save()` / `load()` for `controls.cfg`. `ControlsScreen` is the F3 UI described in [6.4](#64-controls-screen-f3).

### 8.5 `InputState`

Singleton holding, for each of 256 keys, whether it is down, whether a press happened since the last check, and whether a tap happened. Key auto-repeat is ignored. `clearLatches()` forgets stale presses (used when leaving the menu or during the round intro, so that menu keys do not fire attacks). `clearAll()` is called when the window loses focus.

### 8.6 `Animation`

Plays a list of `sf::Texture` frames.

* `loadFromFolder(folder, mode, perFrameGround)` loads every `.png` in natural order (`1.png`, `2.png`, ... `10.png`). For each frame it finds the drawn (non-transparent) area and measures the body height, the lowest pixel, the left and right edges, and the feet position (the horizontal middle of the lowest quarter of the body).
* `AnchorMode::Median` uses the median feet position of all frames (steady loops, no jitter). `AnchorMode::FirstFrame` uses the feet of the first frame (moves where the picture travels).
* `perFrameGround` lets every frame stand on its own lowest pixel. It is used for jumps so that the drawing follows the physics instead of adding its own arc.
* `loadFromGif(file)` decodes an animated GIF with `stb\_image` and uses the delays stored in the file (minimum 0.02 s).
* `setTotalDuration()` stretches all frames to a given total time. `setTotalDurationSlowTail()` does the same but slows the last frames progressively so the final pose is held.
* `frameProgress()` returns how far through the frame sequence the animation is (0 to 1).
* `setReversed()` and `restart(reversed)` play the frames backwards.
* `textureAtTime()` gives a looping lookup by time, used by fireballs, which keep their own clock.

### 8.7 `Background`

Three kinds of stage are supported:

|Kind|Source|Behaviour|
|-|-|-|
|Still picture|`.png`, `.jpg`, `.jpeg`, `.bmp`|Scaled evenly|
|Animated GIF|`.gif`|Frames played in a loop|
|Parallax stage|A **folder** of still images|Layers drawn in name order, back to front|

Rules:

* The picture is never stretched. It is scaled by one factor so that it fills the window height (or the window width if it would still be narrower).
* In a parallax folder, files are sorted naturally (`1\_sky.png`, `2\_far.png`, `3\_mid.png`, `4\_ground.png`). The first layer is the back. Speeds are spread evenly from `PARALLAX\_MIN` (0.10) at the back to 1.0 at the front. The front layer decides the stage width.
* Add `@NN` to a file name to set a layer's speed by hand, for example `2\_far@30.png` moves at 30% of the camera speed.

### 8.8 `Menu`

Holds the menu state and returns a `MatchSetup` (`vsCpu`, `cpuLevel`, `p1`, `p2`, `stage` where -1 means random, `roundsToWin`, `roundTime` where 0 means infinite). It plays the idle animation of each character on the select screen. See [5.2](#52-menu-flow) for the flow and keys.

### 8.9 `SoundManager`

Loads every audio file in `assets/sounds/sfx` at startup (`.wav`, `.ogg`, `.flac`, `.mp3`); the file name is the sound name. The sounds are the same for every character. The music is `assets/sounds/music.\*` and loops at `MUSIC\_VOLUME`. A missing file is simply silent. Every effect plays at `SFX\_VOLUME` (`Config.h`), which is the one number to lower if the effects are too loud.

|Sound|When it plays|
|-|-|
|`punch\_swing`, `kick\_swing`|A normal punch / kick starts|
|`heavy\_swing`|A strong move or special punch / kick starts|
|`uppercut\_swing`|The uppercut starts|
|`punch\_hit\_light/medium/heavy`, `kick\_hit\_light/medium/heavy`|A punch / kick lands. Light: damage under 10. Medium: 10 to 14. Heavy: 15 or more, or a knockdown|
|`block`|A hit is blocked|
|`fireball`, `fireball\_hit`|Fireball cast / fireball lands|
|`jump`, `ko`, `fight`, `win`|Jump, K.O., "FIGHT!", round won|
|`menu\_move`, `menu\_select`|Menu cursor and confirm|

* **Variants.** `punch\_hit\_light1.wav`, `punch\_hit\_light2.wav`, ... are the same sound; one is picked at random each time.
* `play()` accepts a pitch. Finished sounds are removed by `update()`. The M key mutes through the global listener volume.

### 8.10 Small helpers

|File|Content|
|-|-|
|`HealthBar`|Draws the bar. The green part (red under 30%) shows real health, the yellow trail drains slowly at 0.5 bar per second to show recent damage. Player 2's bar fills from the right|
|`Projectile`|Plain data: position, speed, facing, owner, age, size and a box (70% of the size)|
|`Text.h`|`drawText()` with a 2 px black outline and `Align::Left/Center/Right`|
|`NaturalSort.h`|`naturalLess()` compares digit groups as numbers and ignores case|
|`Utils.h`|`util::lowerExt()`, `isImageFile()` (png, jpg, jpeg, bmp, gif), `isStillImage()` (same, without gif)|

\---

## 9\. Assets

All paths are relative to the working directory.

```
assets/
├── font.ttf                       Optional; first font tried
├── characters/
│   └── <NAME>/
│       ├── idle/1.png, 2.png ...  REQUIRED for a character to appear
│       ├── walk/ run/ crouch/ ... (one folder per move, see below)
├── backgrounds/
│   ├── london.gif                 A single image or GIF = one stage
│   └── <stage>/1\_sky.png ...      A folder of layers = a parallax stage
├── sounds/
│   ├── music.ogg                  Background music
│   └── sfx/                       All sound effects (same for every character)
└── \_samples/                      Placeholder art, used only when real art is missing
```

### 9.1 Font

The first file that opens is used: `assets/font.ttf`, `C:/Windows/Fonts/arial.ttf`, `/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf`, `/usr/share/fonts/TTF/DejaVuSans.ttf`, `/System/Library/Fonts/Supplemental/Arial.ttf`. If none exists the game throws an error.

### 9.2 Characters

A folder in `assets/characters` is a character if its name does not start with `\_` or `.`, is not `backgrounds`, and has an `idle` sub-folder. Placeholder characters in `assets/\_samples` are added too. The folder name is the fighter's display name and the name shown in the menu. Names are sorted alphabetically.

Each move is a sub-folder of numbered PNG files. The numbers decide the frame order (natural sort). Frames can have any number and any canvas size. Attacks, hits, jumps and specials are stretched automatically to the duration of the move.

|Folder|Loop|Frame time|Used for|
|-|-|-|-|
|`idle`|yes|0.10|Standing (required)|
|`walk`|yes|0.08|Walking (played in reverse when walking backwards)|
|`run`|yes|0.06|Running|
|`crouch`|no|0.06|Crouching, holds the last frame|
|`block`|no|0.05|Standing guard, holds the last frame|
|`crouch\_block`|no|0.05|Crouching guard|
|`crouch\_forward`|no|0.06|Crouch slide (played reversed for a back slide)|
|`crouch\_punch`, `crouch\_kick`|no|0.06|Crouching attacks|
|`crouch\_forward\_punch`, `crouch\_forward\_kick`|no|0.06|Crouching attacks with forward held|
|`crouch\_hit`|no|0.08|Hit while crouching|
|`jump`, `jump\_forward`, `jump\_back`|no|0.10|Jumps (stretched to the air time)|
|`punch`, `punch2`, `punch3`, `punch4`|no|0.06|Punches 1 to 4|
|`kick`, `kick2`, `kick3`, `kick4`|no|0.06|Kicks 1 to 4|
|`strong\_punch`, `strong\_kick`|no|0.06|Forward attacks|
|`special\_punch`, `special\_kick`|no|0.06|Two-hit specials|
|`uppercut`|no|0.06|Uppercut|
|`special`|no|0.06|Fireball cast|
|`fireball`|yes|0.06|The projectile itself|
|`air\_punch`, `air\_punch2` ... `air\_punch4`|no|0.06|Air punches|
|`air\_kick`, `air\_kick2` ... `air\_kick4`|no|0.06|Air kicks|
|`hit\_face`|no|0.08|Being hit|
|`ko`|no|0.10|K.O. fall, also used for the knockdown|
|`getup`|no|0.08|Standing up after a knockdown|
|`win`|no|0.10|Round won|
|`timeup\_win`, `timeup\_lose`|no|0.10|Round won or lost on time|

**Fallbacks when a folder is missing:**

|Missing|Shows instead|
|-|-|
|`run`|`walk`|
|`air\_\*` or `crouch\_\*`|The matching ground move (crouch versions are squashed to 65% height)|
|`crouch`|`idle`, squashed|
|`crouch\_forward`|`crouch`|
|`jump\_forward`, `jump\_back`|`jump`|
|`kick3`, `kick4`|`kick2`, then `kick`, then `punch`|
|`kick2`, `strong\_kick`, `special\_kick`|`kick`, then `punch`|
|`punch3`, `punch4`|`punch2`, then `punch`|
|`punch2`, `strong\_punch`, `special\_punch`, `kick`, `uppercut`, `special`|`punch`|
|`timeup\_win`, `timeup\_lose`|`win`, `ko`|
|`block`|`idle`, tinted light blue|
|Anything else|`idle`|
|No art at all|A coloured box (blue for player 1, red for player 2)|

On load, `Fighter::loadAnimations` prints to the console which folder each animation came from, how many frames it has, or that it is missing, and a summary such as `RYO: 30/48 moves have real art`.

### 9.3 Stages

Each image or GIF directly in `assets/backgrounds` is a stage. Each sub-folder that contains at least one still image is a parallax stage. If `assets/backgrounds` has nothing, `assets/\_samples/backgrounds` is used. Display names are the file or folder names in capitals with underscores turned into spaces. Stages are sorted naturally by name.

\---

## 10\. Configuration Reference (`Config.h`)

All values are `constexpr` in the `Config` namespace. Change them and rebuild.

**Window and layout**

|Constant|Value|Meaning|
|-|-|-|
|`WIN\_W`, `WIN\_H`|1280, 720|Window size|
|`GROUND\_Y`|650|Floor line (feet position)|
|`FIGHTER\_HEIGHT`|300|Hurtbox height|
|`SPRITE\_HEIGHT`|260|Drawn body height of every character|
|`BODY\_WIDTH`|90|Hurtbox width|
|`CROUCH\_HEIGHT`|0.5|Crouching hurtbox as a fraction of standing|
|`DEFAULT\_P1`, `DEFAULT\_P2`|RYO, IORI|Starting menu cursors|

**Movement**

|Constant|Value|Meaning|
|-|-|-|
|`GRAVITY`|2400|Pixels per second squared|
|`JUMP\_SPEED`|−1200|Initial jump speed (about 300 px apex)|
|`JUMP\_VX`|450|Sideways speed in a jump|
|`WALK\_SPEED`|320||
|`RUN\_SPEED`|704 (2.2 × walk)|Must stay at least 2× walk|
|`DOUBLE\_TAP\_TIME`|0.25|Window for a double-tap|
|`AIR\_TIME`|derived|Length of a jump in seconds|

**Match**

|Constant|Value|Meaning|
|-|-|-|
|`MAX\_HEALTH`|100||
|`ROUNDS\_TO\_WIN`|2|Default for the "health bars" option|
|`ROUND\_TIME`|60|Default seconds per round|

**Blocking, specials, crouch slide, input**

|Constant|Value|Meaning|
|-|-|-|
|`BLOCK\_CHIP`|0.2|Damage taken when blocking|
|`BLOCK\_KNOCKBACK`|0.4|Knockback when blocking|
|`SPECIAL\_WINDOW`|0.6|Time to enter a motion|
|`SPECIAL\_TIME`|0.55|Fireball cast length|
|`FIREBALL\_COOLDOWN`, `UPPERCUT\_COOLDOWN`|1.2, 1.0||
|`FIREBALL\_SPEED`, `FIREBALL\_SIZE`, `FIREBALL\_DAMAGE`|650, 90, 10||
|`SPECIAL\_PUNCH\_TIME`, `SPECIAL\_KICK\_TIME`|1.3, 1.5||
|`SPECIAL\_TAIL\_FRACTION`, `SPECIAL\_TAIL\_SLOWDOWN`|0.30, 3.0|Slow ending of the specials|
|`SPECIAL\_RECHARGE\_TIME`|6.0|Seconds to refill the special bar|
|`CORNER\_ESCAPE\_TIME`|0.35|Time to slip out of a corner|
|`CROUCH\_MIN\_TIME`, `CROUCH\_SLIDE\_TIME`|0.2, 0.55||
|`CROUCH\_SLIDE\_SPEED`, `CROUCH\_SLIDE\_PLACEHOLDER\_SPEED`|0, 420|Slide speed with and without art|
|`CROUCH\_SLIDE\_ATTACK\_CANCEL`|true|Attack can cancel the slide|
|`FIREBALL\_FORWARD\_WINDOW`|0.15|See [6.6](#66-motion-inputs)|
|`INPUT\_BUFFER\_TIME`|0.12||

**Air moves**

|Constant|Value|Meaning|
|-|-|-|
|`AIR\_MOVES\_PER\_JUMP`|1||
|`AIR\_KICK\_SLOWDOWN`|1.6|Air kicks last this many times longer|
|`AIR\_MOVE\_MIN\_HEIGHT`|50|Minimum height to start an air move|

**Combos and streaks**

|Constant|Value|Meaning|
|-|-|-|
|`COMBO\_DAMAGE\_STEP`, `COMBO\_MIN\_SCALE`|0.10, 0.40|Damage scaling inside a combo|
|`COMBO\_STUN\_STEP`|0.08|Stun reduction per combo hit|
|`COMBO\_DISPLAY\_TIME`|1.6|Defined in the configuration|
|`STREAK\_GAP\_TIME`|2.0|Seconds without a hit before the streak ends|
|`STREAK\_POWER\_START`|5|Hits before the power bonus starts|
|`STREAK\_POWER\_STEP`, `STREAK\_POWER\_MAX`|0.10, 2.0|+10% per hit, up to ×2|
|`STREAK\_FULL\_AURA`|10|Hits above the start for the strongest particles|

**Game feel, sound, camera**

|Constant|Value|
|-|-|
|`HIT\_STOP`, `HIT\_STOP\_BLOCK`, `HIT\_STOP\_KO`|0.07, 0.04, 0.18 s|
|`FLASH\_TIME`|0.12 s|
|`SHAKE\_HIT`, `SHAKE\_HEAVY`, `SHAKE\_KO`|5, 9, 16 px|
|`SHADOW\_WIDTH`, `SHADOW\_HEIGHT`|150, 26 px|
|`MASTER\_VOLUME`, `MUSIC\_VOLUME`|70, 35|
|`CAMERA\_SMOOTHING`|12|
|`SEPARATION\_SPEED`|900 px/s|
|`PARALLAX\_MIN`|0.10|

\---

## 11\. Computer Opponent (AI)

`CpuController` produces the same `Input` struct as a human. It runs a simple behaviour loop with random decisions. The level (1 easy, 2 normal, 3 hard) changes probabilities and reaction speed through `chance(easy, normal, hard)`.

Each `poll()`:

1. **React to attacks.** If the opponent is attacking within 260 px, roll once per attack to start guarding for 0.35 to 0.6 s. Chance of blocking: 15% easy, 45% normal, 80% hard.
2. **Air attack.** While jumping, close to the opponent (under 230 px) and high enough, roll once per jump for a punch or kick. Chance: 25%, 55%, 80%.
3. **Think** (when the plan timer runs out). The time between decisions is shorter at higher levels (easy 0.55 to 0.9 s, normal 0.28 to 0.5 s, hard 0.12 to 0.3 s).
4. **Carry out the plan:** `Wait`, `Approach` (optionally running), `Retreat` or `Crouch` (with a small chance of a low punch or kick when close).

Decisions in `think()` depend on distance:

|Situation|Choices|
|-|-|
|Opponent airborne, within 240 px|Uppercut when ready (20%, 55%, 90%)|
|Far (over 430 px)|Fireball (15%, 30%, 45%), otherwise approach (maybe running), occasionally a jump forward|
|Middle (175 to 430 px)|Approach (55%), jump in, fireball, crouch or wait|
|Close (under 175 px)|Punch, kick (normal and hard levels may add a special punch / kick when the bar is full), uppercut (not on easy), block, retreat or crouch|

\---

## 12\. Rendering and HUD

Drawing happens in two layers each frame:

1. **World layer**, drawn through the camera view with a random shake offset: background, shadows, fighters, fireballs, sparks, particles.
2. **HUD layer**, drawn with the default fixed view: health bars, names, special bars, round timer, round markers, hit counters, control hints, round and match messages, and the F3 overlay.

HUD elements:

* Health bars at the top with names beneath. Player 2's name shows "(CPU)" in one-player mode.
* Round timer in the centre (`INF` for infinite time).
* Yellow circles show how many rounds each fighter can still lose.
* "N HITS!" counters appear from 2 hits. Above 5 hits a "POWER +N%" label shows the damage bonus.
* Two lines of control hints at the bottom, built from the current key bindings.
* The special bar is visible only while recharging.
* Round messages: "ROUND n", "FIGHT!", "K.O." or "TIME UP", the round result, and the match result.

Hit effects use additive blending for the white flash and the power particles.

\---

## 13\. Debug Tools

|Tool|How|What it shows|
|-|-|-|
|Hit boxes|F1 in a match|Hurtbox (green, cyan while blocking), attack box (dark red while inactive, bright red while active), fireball boxes|
|Key test|F2 in a match|Number of keys the keyboard reports down, and the actions each player currently gets|
|Controls screen|F3|Per-action green indicators and the key rebinding UI|
|Console log|Always|Which art was loaded for each move, missing folders, sound loading summary|

If a key combination never reaches the game, the keyboard hardware is not sending it. This is a hardware limit ("ghosting"). Use the F2 or F3 tests to see which key drops, then move that action to another key (the Ctrl keys work well) or use a gamepad.

\---

## 14\. Extending the Game

**Add a character.** Create `assets/characters/<NAME>/idle/1.png` and add other move folders as needed. The name appears in the menu automatically. Use the same facing direction for all art (right is the default; `spriteFacesRight` is passed as `true` in `Game::createFighters`).

**Add a stage.** Put an image or GIF in `assets/backgrounds`, or a folder of layered images.

**Tune a move.** Edit the `AttackData` tables in `Fighter.cpp` (`attackFor`, `airAttackFor`, `crouchAttackFor`) or the constants in `Config.h`.

**Add a new animation.**

1. Add a row to `kAnimTable` in `Fighter.cpp` (name, loop, frame time, `anchorFirst`, `perFrameGround`).
2. Return the name from `Fighter::baseAnimName()` for the relevant state.
3. Add a fallback in `Fighter::currentAnim()` if a missing folder should show something else.

**Add a new move.**

1. Add a `State` value and include it in `isAttackState()` if it has a hit box.
2. Add its `AttackData`.
3. Add an input in `Input` and detect it in `HumanController::poll()` and, optionally, `CpuController`.
4. Start it from the state switch in `Fighter::update()` using `startAttack()`.
5. If the input should be buffered, add it to the buffer arrays (`kBufN`, `bufferPresses`, `applyBuffered`).

**Add another controller type.** Derive from `Controller`, implement `poll()`, and pass it to the `Fighter` constructor in `Game::createFighters()`.

**Add a sound.** Place a file with the sound's name in `assets/sounds/sfx` and call `m\_sound->play("name")`.

\---

## 15\. Notes and Known Limitations

These are observations from reading the source, not bugs that stop the game from running.

* **Fireball hint text is fixed.** The second HUD hint line ("Fireball: down, forward, punch ...") is hard-coded. It does not change with rebinding, while the first line does.
* **Gamepad range differs.** The F3 screen lets the pad number go from -1 to 3, but `controls.cfg` accepts -1 to 7.
* **IORI is special-cased in code.** The big rolling fireball is chosen by comparing the character name to `"IORI"` in `Fighter::takeFireball`. A different character gets a normal fireball unless the code is changed.
* **Sprites face right.** `spriteFacesRight` is always `true` from `Game`. Art that faces left would need that argument changed.
* **Single-frame input sampling.** Held directions are polled once per frame (with event latches for taps). Very fast keyboards or heavy frame drops are handled by clamping `dt` to 0.05 s, which slows the game rather than skipping time.
* **Game pauses without focus.** `update()` returns when the window is not focused, so there is no background play.
* **GIF memory.** Every GIF frame becomes a texture. Large animated stages can use a lot of RAM, which is why only one background is loaded at a time.
* **Unused or informational constants.** `COMBO\_DISPLAY\_TIME` is defined in `Config.h`; the on-screen counter is driven by the hit streak timer (`STREAK\_GAP\_TIME`).
* **No build system or assets in the archive.** Only `src/` was provided. The assets folder, build files and `controls.cfg` are needed to run the game.

