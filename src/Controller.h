#pragma once

class Fighter;

// What a controller wants the fighter to do this frame.
struct Input {
    bool left = false;
    bool right = false;
    bool down = false;     // held: crouch
    bool run = false;      // the held direction was started with a double-tap
    bool block = false;    // held: guard
    bool jump = false;     // true only on the frame the key is pressed
    bool punch = false;    // true only on the frame the key is pressed
    bool kick = false;     // true only on the frame the key is pressed
    bool special1 = false; // fireball  (down, forward + punch) - true only on the frame it is completed
    bool special2 = false; // uppercut  (forward, down, forward + punch)
    bool specialPunch = false; // special punch (double forward + punch) - comes together with punch = true
    bool specialKick = false;  // special kick  (double forward + kick)  - comes together with kick = true
};

// Abstract base class (abstraction + polymorphism).
// HumanController reads the keyboard, CpuController decides by looking at the opponent.
// Fighter does not care which one it gets.
class Controller {
public:
    virtual ~Controller() = default;
    virtual Input poll(const Fighter& self, const Fighter& opponent) = 0;
    // A keyboard controller can be read while the fight is frozen (hit-stop) so no key press is lost.
    virtual bool canSampleWhileFrozen() const { return false; }
};
