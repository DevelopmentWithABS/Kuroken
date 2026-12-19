#pragma once
#include <SFML/Graphics.hpp>
#include <map>
#include <string>
#include <vector>
#include "Animation.h"
#include "Config.h"
#include "TitleArtwork.h"

class SoundManager;


enum class PlayMode { Standard, Training, Arcade };

struct MatchSetup {
    PlayMode mode = PlayMode::Standard;
    bool vsCpu = false;
    int  cpuLevel = 2;         
    std::string p1, p2;        
    int  stage = -1;           
    int  roundsToWin = Config::ROUNDS_TO_WIN;   
    float roundTime = Config::ROUND_TIME;       
};

class Menu {
public:
    enum class Screen { Title, CharSelect, Options, StageSelect };

    void setSound(SoundManager* s) { m_sound = s; }
    void open(const std::vector<std::string>& characters, const std::vector<std::string>& stages,
              const std::vector<std::string>& stagePaths);
    void startMode(PlayMode mode);
    bool onMainTitle() const;
    Screen screen() const { return m_screen; }
    void goToTitle();

    bool handleKey(sf::Keyboard::Key key);      
    bool handleMouse(sf::Vector2f point, bool clicked);
    void update(float dt);
    void draw(sf::RenderTarget& target, const sf::Font& font) const;

    bool quitRequested() const { return m_quit; }
    const MatchSetup& setup() const { return m_setup; }

private:
    void applyTitleResult(TitleArtwork::Result result);
    void toCharSelect();
    void finishSelection();
    void playSound(const char* name) const;
    void drawTitle(sf::RenderTarget& t, const sf::Font& f) const;
    void drawCharSelect(sf::RenderTarget& t, const sf::Font& f) const;
    void drawOptions(sf::RenderTarget& t, const sf::Font& f) const;
    int  defaultOpponent(int p1Index) const;
    void drawStageSelect(sf::RenderTarget& t, const sf::Font& f) const;

    TitleArtwork m_titleArtwork;
    sf::Texture m_submenuBackdrop;
    SoundManager* m_sound = nullptr;
    Screen m_screen = Screen::Title;
    MatchSetup m_setup;
    bool m_quit = false;

    std::vector<std::string> m_characters;
    std::vector<std::string> m_stages;
    std::map<std::string, sf::Texture> m_stagePreviews;
    std::map<std::string, Animation> m_previews;   

    int  m_titleCursor = 1;
    int  m_cursor[2] = {0, 0};        
    bool m_locked[2] = {false, false};
    bool m_p2Manual = false;          
    int  m_optCursor = 0;             
    int  m_stageCursor = 0;           
    float m_time = 0.f;
};
