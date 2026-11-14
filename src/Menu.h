#pragma once
#include <SFML/Graphics.hpp>
#include <map>
#include <string>
#include <vector>
#include "Animation.h"
#include "Config.h"

class SoundManager;

// Everything the menus decide.
struct MatchSetup {
    bool vsCpu = false;
    int  cpuLevel = 2;         // 1 easy, 2 normal, 3 hard
    std::string p1, p2;        // character folder names
    int  stage = -1;           // index of the stage, -1 = random
    int  roundsToWin = Config::ROUNDS_TO_WIN;   // health bars each fighter has (1..5): the match ends when one loses all
    float roundTime = Config::ROUND_TIME;       // seconds per round, 0 = infinite
};

// Title screen -> character select -> stage select. Game forwards key presses and draws it.
class Menu {
public:
    enum class Screen { Title, CharSelect, Options, StageSelect };

    void setSound(SoundManager* s) { m_sound = s; }
    // characters = folder names, stages = display names. Starts on the title screen.
    void open(const std::vector<std::string>& characters, const std::vector<std::string>& stages);
    void goToTitle();

    bool handleKey(sf::Keyboard::Key key);      // true = the setup is complete, start the match
    void update(float dt);
    void draw(sf::RenderTarget& target, const sf::Font& font) const;

    bool quitRequested() const { return m_quit; }
    const MatchSetup& setup() const { return m_setup; }

private:
    void toCharSelect();
    void playSound(const char* name) const;
    void drawTitle(sf::RenderTarget& t, const sf::Font& f) const;
    void drawCharSelect(sf::RenderTarget& t, const sf::Font& f) const;
    void drawOptions(sf::RenderTarget& t, const sf::Font& f) const;
    int  defaultOpponent(int p1Index) const;
    void drawStageSelect(sf::RenderTarget& t, const sf::Font& f) const;

    SoundManager* m_sound = nullptr;
    Screen m_screen = Screen::Title;
    MatchSetup m_setup;
    bool m_quit = false;

    std::vector<std::string> m_characters;
    std::vector<std::string> m_stages;
    std::map<std::string, Animation> m_previews;   // idle animation of each character

    int  m_titleCursor = 1;
    int  m_cursor[2] = {0, 0};        // character cursors of P1 / P2
    bool m_locked[2] = {false, false};
    bool m_p2Manual = false;          // 1-player game: the opponent was picked by hand (no more automatic choice)
    int  m_optCursor = 0;             // options screen: 0 = health bars, 1 = round time
    int  m_stageCursor = 0;           // 0 = RANDOM, 1.. = stage index + 1
    float m_time = 0.f;
};
