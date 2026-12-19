#pragma once
#include <SFML/Audio.hpp>
#include <list>
#include <map>
#include <string>
#include <vector>

// Sound effects: every audio file in assets/sounds/sfx is loaded (file name = sound name).
// They are the same for every character. Names used by the game:
//   punch_swing kick_swing heavy_swing uppercut_swing   (a move starts)
//   punch_hit_light/medium/heavy  kick_hit_light/medium/heavy   (a move lands)
//   block  fireball  fireball_hit  jump  ko  fight  win  menu_move  menu_select
// Variants: punch_hit_light1.wav, punch_hit_light2.wav ... -> one is picked at random each time.
// Music: assets/sounds/music.(ogg|mp3|wav|flac), loops in the background.
// A missing file is simply silent - the game never needs a sound to run.
class SoundManager {
public:
    void loadAll();
    void play(const std::string& name, float pitch = 1.f);
    bool has(const std::string& name) const { return m_buffers.count(name) > 0; }
    void playMusic();
    void update();                    // frees finished sounds - call once per frame
    void toggleMute();
    void setVolumes(float music, float effects);
    bool muted() const { return m_muted; }

private:
    std::map<std::string, std::vector<sf::SoundBuffer>> m_buffers;   // one entry per sound, several = variants
    std::list<sf::Sound> m_active;
    sf::Music m_music;
    bool m_hasMusic = false;
    bool m_muted = false;
    float m_musicVolume = 35.f;
    float m_effectVolume = 45.f;
};
