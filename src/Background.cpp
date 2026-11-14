#include "Background.h"
#include "Config.h"
#include "NaturalSort.h"
#include "Utils.h"
#include <algorithm>
#include <cmath>
#include <filesystem>

bool Background::load(const std::string& path) {
    namespace fs = std::filesystem;
    m_layered = false;
    m_layers.clear();

    if (fs::is_directory(path)) return loadLayers(path);

    if (util::lowerExt(path) == ".gif") {
        m_animated = true;
        if (!m_anim.loadFromGif(path)) return false;
    } else {
        m_animated = false;
        if (!m_still.loadFromFile(path)) return false;
    }

    const sf::Texture* tex = texture();
    if (!tex || tex->getSize().x == 0 || tex->getSize().y == 0) return false;
    const float w = static_cast<float>(tex->getSize().x);
    const float h = static_cast<float>(tex->getSize().y);

    // Same scale on both axes (keeps the original proportions). Fill the window height; if the
    // picture would still be narrower than the window, fill the width instead.
    m_scale = std::max(Config::WIN_H / h, Config::WIN_W / w);
    m_worldW = w * m_scale;
    m_offsetY = Config::WIN_H - h * m_scale;      // <= 0, keeps the floor of the picture at the bottom
    return true;
}

bool Background::loadLayers(const std::string& folder) {
    namespace fs = std::filesystem;
    std::vector<std::string> files;
    for (const auto& e : fs::directory_iterator(folder))
        if (e.is_regular_file() && util::isStillImage(e.path())) files.push_back(e.path().filename().string());
    if (files.empty()) return false;
    std::sort(files.begin(), files.end(), naturalLess);

    const std::size_t n = files.size();
    for (std::size_t i = 0; i < n; ++i) {
        Layer layer;
        if (!layer.texture.loadFromFile(folder + "/" + files[i])) continue;

        // speed: from "@NN" in the file name, otherwise spread evenly from PARALLAX_MIN (back) to 1 (front)
        layer.factor = (n == 1) ? 1.f
                     : Config::PARALLAX_MIN + (1.f - Config::PARALLAX_MIN) * static_cast<float>(i) / static_cast<float>(n - 1);
        const std::string stem = fs::path(files[i]).stem().string();
        const std::size_t at = stem.find('@');
        if (at != std::string::npos) {
            try { layer.factor = std::clamp(std::stof(stem.substr(at + 1)) / 100.f, 0.f, 1.f); } catch (...) {}
        }
        m_layers.push_back(std::move(layer));
    }
    if (m_layers.empty()) return false;
    m_layers.back().factor = (m_layers.size() == 1) ? 1.f : m_layers.back().factor;

    // The FRONT layer decides how wide the stage is.
    Layer& front = m_layers.back();
    const float fw = static_cast<float>(front.texture.getSize().x);
    const float fh = static_cast<float>(front.texture.getSize().y);
    front.scale = std::max(Config::WIN_H / fh, Config::WIN_W / fw);
    m_worldW = fw * front.scale;

    // Every layer must be wide enough for the part of it the camera will ever show.
    for (Layer& l : m_layers) {
        const float w = static_cast<float>(l.texture.getSize().x);
        const float h = static_cast<float>(l.texture.getSize().y);
        if (&l != &front) {
            const float needW = Config::WIN_W + (m_worldW - Config::WIN_W) * l.factor;
            l.scale = std::max(Config::WIN_H / h, needW / w);
        }
        l.offsetY = Config::WIN_H - h * l.scale;
    }
    m_layered = true;
    m_animated = false;
    return true;
}

const sf::Texture* Background::texture() const {
    return m_animated ? m_anim.currentTexture() : &m_still;
}

void Background::update(float dt) {
    if (m_animated && !m_layered) m_anim.update(dt);
}

void Background::draw(sf::RenderTarget& target, float camX) const {
    if (m_layered) {
        for (const Layer& l : m_layers) {
            sf::Sprite sprite(l.texture);
            sprite.setScale(sf::Vector2f(l.scale, l.scale));
            // The view already scrolls everything by camX; a slower layer is moved back by the difference.
            sprite.setPosition(sf::Vector2f(std::round(camX * (1.f - l.factor)), l.offsetY));
            target.draw(sprite);
        }
        return;
    }
    const sf::Texture* tex = texture();
    if (!tex || tex->getSize().x == 0) return;
    sf::Sprite sprite(*tex);
    sprite.setScale(sf::Vector2f(m_scale, m_scale));
    sprite.setPosition(sf::Vector2f(0.f, m_offsetY));
    target.draw(sprite);
}
