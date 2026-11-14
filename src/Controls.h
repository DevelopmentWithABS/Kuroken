#pragma once
#include <SFML/Window.hpp>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

// ---------------------------------------------------------------------------------------------------------------
// The input layer. One place that knows "which physical button does what" for both players.
//
//  * every action has TWO keyboard slots (any of them triggers it) - so an action can be put on a second key
//  * a gamepad (SFML joystick) works next to the keyboard: a pad has NO key limit, every button works together
//  * keys can be changed in the game (F3) and are saved in controls.cfg
//
// Why this exists: a keyboard can only report a limited number of keys held together (and some COMBINATIONS
// never get through, depending on how its key matrix is wired - "ghosting"). That is a hardware limit and no code
// can read a key the keyboard never sent. What code CAN do: (1) let the player put keys where the keyboard does
// report them - the Ctrl / Shift keys are wired separately and never ghost, (2) accept a gamepad.
// ---------------------------------------------------------------------------------------------------------------

enum class Act { Left = 0, Right, Down, Jump, Punch, Kick, Block, Count };
constexpr int kActCount = static_cast<int>(Act::Count);

inline const char* actName(int a) {          // also the name used in controls.cfg
    static const char* n[kActCount] = {"left", "right", "down", "jump", "punch", "kick", "block"};
    return (a >= 0 && a < kActCount) ? n[a] : "?";
}
inline const char* actLabel(int a) {         // shown on the controls screen
    static const char* n[kActCount] = {"Move left", "Move right", "Crouch", "Jump", "Punch", "Kick", "Block"};
    return (a >= 0 && a < kActCount) ? n[a] : "?";
}

class Controls {
public:
    static constexpr int kSlots = 2;
    static constexpr const char* kFile = "controls.cfg";

    struct Player {
        sf::Keyboard::Key key[kActCount][kSlots];
        int pad = 0;                         // gamepad number (0..7), -1 = no gamepad for this player
    };

    // Gamepad layout (SFML button numbers of a standard Xbox-style pad: 0=A 1=B 2=X 3=Y 4=LB 5=RB).
    // Directions: D-pad or left stick. Change here if your pad is numbered differently.
    static constexpr unsigned PAD_JUMP = 0, PAD_PUNCH = 2, PAD_KICK = 3;
    static constexpr unsigned PAD_BLOCK_1 = 1, PAD_BLOCK_2 = 4, PAD_BLOCK_3 = 5;
    static constexpr float    PAD_DEADZONE = 50.f;       // 0..100 (percent of the stick travel)
    static constexpr bool     POV_UP_IS_POSITIVE = true; // if D-pad up / down are swapped on your pad, set false

    static Controls& get() { static Controls c; return c; }

    Player&       player(int p)       { return m_p[p & 1]; }
    const Player& player(int p) const { return m_p[p & 1]; }

    void setDefaults() {
        using K = sf::Keyboard::Key;
        for (Player& pl : m_p)
            for (auto& row : pl.key) for (K& k : row) k = K::Unknown;
        const K p1[kActCount] = {K::A, K::D, K::S, K::W, K::F, K::G, K::H};
        const K p2[kActCount] = {K::Left, K::Right, K::Down, K::Up, K::Comma, K::Period, K::Slash};
        for (int a = 0; a < kActCount; ++a) { m_p[0].key[a][0] = p1[a]; m_p[1].key[a][0] = p2[a]; }
        // Second slot: crouch on the Ctrl key. Crouch is the key that is held the longest, and the Ctrl keys are
        // wired apart from the letter keys, so "crouch + forward + punch" needs only 2 normal keys instead of 3.
        m_p[0].key[static_cast<int>(Act::Down)][1] = K::LControl;
        m_p[1].key[static_cast<int>(Act::Down)][1] = K::RControl;
        m_p[0].pad = 0;
        m_p[1].pad = 1;
    }

    // ---- reading ----
    bool padDown(int p, Act a) const {
        const int id = m_p[p & 1].pad;
        if (id < 0 || !sf::Joystick::isConnected(static_cast<unsigned>(id))) return false;
        const unsigned u = static_cast<unsigned>(id);
        const float x  = sf::Joystick::getAxisPosition(u, sf::Joystick::Axis::X);
        const float y  = sf::Joystick::getAxisPosition(u, sf::Joystick::Axis::Y);
        const float px = sf::Joystick::getAxisPosition(u, sf::Joystick::Axis::PovX);
        const float py = sf::Joystick::getAxisPosition(u, sf::Joystick::Axis::PovY);
        const bool povUp   = POV_UP_IS_POSITIVE ? (py >  PAD_DEADZONE) : (py < -PAD_DEADZONE);
        const bool povDown = POV_UP_IS_POSITIVE ? (py < -PAD_DEADZONE) : (py >  PAD_DEADZONE);
        switch (a) {
            case Act::Left:  return x < -PAD_DEADZONE || px < -PAD_DEADZONE;
            case Act::Right: return x >  PAD_DEADZONE || px >  PAD_DEADZONE;
            case Act::Down:  return y >  PAD_DEADZONE || povDown;
            case Act::Jump:  return sf::Joystick::isButtonPressed(u, PAD_JUMP) || y < -PAD_DEADZONE || povUp;
            case Act::Punch: return sf::Joystick::isButtonPressed(u, PAD_PUNCH);
            case Act::Kick:  return sf::Joystick::isButtonPressed(u, PAD_KICK);
            case Act::Block: return sf::Joystick::isButtonPressed(u, PAD_BLOCK_1) || sf::Joystick::isButtonPressed(u, PAD_BLOCK_2) ||
                                    sf::Joystick::isButtonPressed(u, PAD_BLOCK_3);
            default: return false;
        }
    }

    // Is this action down right now (any of its keys, or the gamepad)? Plain polling, nothing is consumed.
    bool isDown(int p, Act a) const {
        const Player& pl = m_p[p & 1];
        for (sf::Keyboard::Key k : pl.key[static_cast<int>(a)])
            if (k != sf::Keyboard::Key::Unknown && sf::Keyboard::isKeyPressed(k)) return true;
        return padDown(p, a);
    }

    sf::Keyboard::Key firstKey(int p, Act a) const {
        const Player& pl = m_p[p & 1];
        for (sf::Keyboard::Key k : pl.key[static_cast<int>(a)]) if (k != sf::Keyboard::Key::Unknown) return k;
        return sf::Keyboard::Key::Unknown;
    }

    // One-line control hint for the HUD, built from the current bindings.
    std::string hint(int p) const {
        auto n = [&](Act a) { return keyName(firstKey(p, a)); };
        return n(Act::Left) + "/" + n(Act::Right) + " move (double-tap = run)  " + n(Act::Jump) + " jump  " + n(Act::Down) +
               " crouch  " + n(Act::Punch) + " punch  " + n(Act::Kick) + " kick  " + n(Act::Block) + " block";
    }

    // ---- names ----
    static std::string keyName(sf::Keyboard::Key k) {
        using K = sf::Keyboard::Key;
        const int i = static_cast<int>(k);
        if (k == K::Unknown) return "-";
        if (k >= K::A && k <= K::Z) return std::string(1, static_cast<char>('A' + (i - static_cast<int>(K::A))));
        if (k >= K::Num0 && k <= K::Num9) return std::string(1, static_cast<char>('0' + (i - static_cast<int>(K::Num0))));
        if (k >= K::Numpad0 && k <= K::Numpad9) return "Num" + std::to_string(i - static_cast<int>(K::Numpad0));
        switch (k) {
            case K::Left: return "Left";       case K::Right: return "Right";
            case K::Up: return "Up";           case K::Down: return "Down";
            case K::LControl: return "LCtrl";  case K::RControl: return "RCtrl";
            case K::LShift: return "LShift";   case K::RShift: return "RShift";
            case K::LAlt: return "LAlt";       case K::RAlt: return "RAlt";
            case K::Space: return "Space";     case K::Enter: return "Enter";
            case K::Backspace: return "Backspace";
            case K::Comma: return ",";         case K::Period: return ".";
            case K::Slash: return "/";         case K::Backslash: return "\\";
            case K::Semicolon: return ";";     case K::Apostrophe: return "'";
            case K::LBracket: return "[";      case K::RBracket: return "]";
            case K::Equal: return "=";         case K::Hyphen: return "-";
            case K::Grave: return "`";
            case K::Insert: return "Ins";      case K::Delete: return "Del";
            case K::Home: return "Home";       case K::End: return "End";
            case K::PageUp: return "PgUp";     case K::PageDown: return "PgDn";
            case K::Add: return "Num+";        case K::Subtract: return "Num-";
            case K::Multiply: return "Num*";   case K::Divide: return "Num/";
            default: return "Key#" + std::to_string(i);
        }
    }

    // ---- save / load (controls.cfg: "p1.punch=5,-1" = key codes of slot 1 and slot 2) ----
    bool save(const std::string& path = kFile) const {
        std::ofstream f(path);
        if (!f) return false;
        f << "# KUROKEN controls. Change them in the game with F3. Delete this file to get the defaults back.\n";
        f << "# Values are SFML key codes (-1 = not used): slot 1, slot 2.  pad = gamepad number, -1 = none.\n";
        for (int p = 0; p < 2; ++p) {
            for (int a = 0; a < kActCount; ++a)
                f << "p" << (p + 1) << "." << actName(a) << "=" << static_cast<int>(m_p[p].key[a][0]) << ","
                  << static_cast<int>(m_p[p].key[a][1]) << "\n";
            f << "p" << (p + 1) << ".pad=" << m_p[p].pad << "\n";
        }
        return true;
    }

    void load(const std::string& path = kFile) {
        std::ifstream f(path);
        if (!f) return;                                       // no file yet: the defaults stay
        const int keyCount = static_cast<int>(sf::Keyboard::KeyCount);
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty() || line[0] == '#') continue;
            const std::size_t eq = line.find('=');
            if (eq == std::string::npos || line.size() < 4) continue;
            const std::string name = line.substr(0, eq), val = line.substr(eq + 1);
            if (name.size() < 4 || name[0] != 'p' || (name[1] != '1' && name[1] != '2') || name[2] != '.') continue;
            Player& pl = m_p[name[1] - '1'];
            const std::string field = name.substr(3);
            if (field == "pad") { pl.pad = std::clamp(std::atoi(val.c_str()), -1, 7); continue; }
            for (int a = 0; a < kActCount; ++a) {
                if (field != actName(a)) continue;
                int k0 = -1, k1 = -1;
                if (std::sscanf(val.c_str(), "%d,%d", &k0, &k1) < 1) break;
                // -1 = deliberately unused; any other bad code is ignored (the current key stays)
                auto fix = [&](int k, sf::Keyboard::Key keep) {
                    if (k == -1) return sf::Keyboard::Key::Unknown;
                    return (k >= 0 && k < keyCount) ? static_cast<sf::Keyboard::Key>(k) : keep;
                };
                pl.key[a][0] = fix(k0, pl.key[a][0]);
                pl.key[a][1] = fix(k1, pl.key[a][1]);
            }
        }
    }

private:
    Controls() { setDefaults(); }
    Player m_p[2];
};
