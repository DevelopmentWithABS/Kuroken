#include "SoundManager.h"
#include "Config.h"
#include <filesystem>
#include <algorithm>
#include <cctype>
#include <iostream>
#include <random>
#include <vector>

namespace {
    const char* kExts[] = {".wav", ".ogg", ".flac", ".mp3"};

    std::string findFile(const std::string& name) {
        for (const char* ext : kExts) {
            const std::string p = std::string(Config::SOUNDS_DIR) + "/" + name + ext;
            if (std::filesystem::exists(p)) return p;
        }
        return "";
    }

    bool isAudio(const std::filesystem::path& p) {
        std::string e = p.extension().string();
        for (char& c : e) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        for (const char* ext : kExts) if (e == ext) return true;
        return false;
    }

    // "punch_hit2" -> "punch_hit" (a trailing number only numbers the variants)
    std::string baseName(std::string stem) {
        while (stem.size() > 1 && std::isdigit(static_cast<unsigned char>(stem.back()))) stem.pop_back();
        return stem;
    }
}

void SoundManager::loadAll() {
    namespace fs = std::filesystem;
    sf::Listener::setGlobalVolume(Config::MASTER_VOLUME);
    int files = 0;
    if (fs::is_directory(Config::SFX_DIR)) {
        std::vector<fs::path> paths;
        for (const auto& e : fs::directory_iterator(Config::SFX_DIR))
            if (e.is_regular_file() && isAudio(e.path())) paths.push_back(e.path());
        std::sort(paths.begin(), paths.end());
        for (const fs::path& p : paths) {
            sf::SoundBuffer buf;
            if (!buf.loadFromFile(p.string())) { std::cout << "[sound] could not load " << p.string() << "\n"; continue; }
            m_buffers[baseName(p.stem().string())].push_back(std::move(buf));
            ++files;
        }
    }
    const std::string music = findFile("music");
    if (!music.empty() && m_music.openFromFile(music)) {
        m_music.setLooping(true);
        m_music.setVolume(m_musicVolume);
        m_hasMusic = true;
    }
    std::cout << "[sound] " << files << " files loaded (" << m_buffers.size() << " different sounds), music: "
              << (m_hasMusic ? "yes" : "no") << "\n";
}

void SoundManager::play(const std::string& name, float pitch) {
    auto it = m_buffers.find(name);
    if (it == m_buffers.end() || it->second.empty()) return;
    static std::mt19937 rng{std::random_device{}()};
    const auto& variants = it->second;
    const sf::SoundBuffer& buf = variants[variants.size() == 1 ? 0 : rng() % variants.size()];
    m_active.emplace_back(buf);
    m_active.back().setPitch(pitch);
    m_active.back().setVolume(m_effectVolume);
    m_active.back().play();
}

void SoundManager::playMusic() {
    if (m_hasMusic && m_music.getStatus() != sf::SoundSource::Status::Playing) m_music.play();
}

void SoundManager::update() {
    m_active.remove_if([](const sf::Sound& s) { return s.getStatus() == sf::SoundSource::Status::Stopped; });
}

void SoundManager::setVolumes(float music, float effects) {
    m_musicVolume = std::clamp(music, 0.f, 100.f);
    m_effectVolume = std::clamp(effects, 0.f, 100.f);
    if (m_hasMusic) m_music.setVolume(m_musicVolume);
    for (auto& sound : m_active) sound.setVolume(m_effectVolume);
}

void SoundManager::toggleMute() {
    m_muted = !m_muted;
    sf::Listener::setGlobalVolume(m_muted ? 0.f : Config::MASTER_VOLUME);
}
