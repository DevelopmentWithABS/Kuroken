#include "Animation.h"
#include "NaturalSort.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <unordered_map>
#include <utility>

#define STB_IMAGE_STATIC            // keep these symbols private (static SFML has its own stb_image)
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_GIF
#include "stb_image.h"

Animation::FrameMetrics Animation::measureFrame(const sf::Image& img) {
        constexpr std::uint8_t kSolid = 16;                  // alpha above this counts as "drawn"
        const unsigned w = img.getSize().x, h = img.getSize().y;
        int minX = static_cast<int>(w), maxX = -1, minY = static_cast<int>(h), maxY = -1;
        for (unsigned y = 0; y < h; ++y)
            for (unsigned x = 0; x < w; ++x)
                if (img.getPixel(sf::Vector2u(x, y)).a > kSolid) {
                    minX = std::min(minX, static_cast<int>(x)); maxX = std::max(maxX, static_cast<int>(x));
                    minY = std::min(minY, static_cast<int>(y)); maxY = std::max(maxY, static_cast<int>(y));
                }
        FrameMetrics m;
        if (maxX < 0) return m;                              // empty frame

        // "Feet" = the lowest quarter of the body (legs). Their left/right edges -> the middle.
        const int bodyH = maxY - minY + 1;
        const int band = std::max(2, static_cast<int>(std::lround(bodyH * 0.25f)));
        int feetMin = static_cast<int>(w), feetMax = -1;
        for (int y = std::max(minY, maxY - band + 1); y <= maxY; ++y)
            for (int x = minX; x <= maxX; ++x)
                if (img.getPixel(sf::Vector2u(static_cast<unsigned>(x), static_cast<unsigned>(y))).a > kSolid) {
                    feetMin = std::min(feetMin, x); feetMax = std::max(feetMax, x);
                }
        m.valid = true;
        m.feetX = (static_cast<float>(feetMin) + static_cast<float>(feetMax) + 1.f) * 0.5f;
        m.bottom = static_cast<float>(maxY + 1);
        m.height = static_cast<float>(bodyH);
        m.left = static_cast<float>(minX);
        m.right = static_cast<float>(maxX + 1);
        return m;
    }

Animation::Animation(bool loop, float defaultFrameTime)
    : m_loop(loop), m_defaultFrameTime(defaultFrameTime) {}

bool Animation::loadFromFolder(const std::string& folder, AnchorMode mode, bool perFrameGround) {
    namespace fs = std::filesystem;
    m_frames.clear();
    m_durations.clear();
    m_hasAnchor = false;
    m_bodyHeight = 0.f;
    m_bottoms.clear();
    m_feetX.clear();
    m_left.clear();
    m_right.clear();
    m_perFrameGround = perFrameGround;
    m_anchorLast = false;
    if (!fs::is_directory(folder)) return false;

    std::vector<std::string> files;
    for (const auto& entry : fs::directory_iterator(folder)) {
        if (!entry.is_regular_file()) continue;
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (ext == ".png") files.push_back(entry.path().filename().string());
    }
    std::sort(files.begin(), files.end(), naturalLess);

    std::vector<FrameMetrics> metrics;
    for (const std::string& name : files) {
        sf::Image img;
        if (!img.loadFromFile(folder + "/" + name)) continue;
        sf::Texture tex;
        if (!tex.loadFromImage(img)) continue;
        metrics.push_back(measureFrame(img));
        m_frames.push_back(std::make_shared<sf::Texture>(std::move(tex)));
        m_durations.push_back(m_defaultFrameTime);
    }

    setAnchors(metrics, mode);
    reset();
    return !m_frames.empty();
}

void Animation::setAnchors(const std::vector<FrameMetrics>& metrics, AnchorMode mode) {
    // One anchor for the whole animation (see AnchorMode in Animation.h)
    std::vector<float> feet;
    float ground = 0.f, heightSum = 0.f;
    for (const FrameMetrics& m : metrics) {
        if (!m.valid) continue;
        feet.push_back(m.feetX);
        ground = std::max(ground, m.bottom);       // lowest point of any frame = the floor
        heightSum += m.height;
    }
    if (!feet.empty()) {
        float x = feet.front();
        if (mode == AnchorMode::Median) {
            std::vector<float> sorted = feet;
            std::sort(sorted.begin(), sorted.end());
            const std::size_t n = sorted.size();
            x = (n % 2) ? sorted[n / 2] : (sorted[n / 2 - 1] + sorted[n / 2]) * 0.5f;
        }
        m_anchor = sf::Vector2f(x, ground);
        for (const FrameMetrics& m : metrics) m_bottoms.push_back(m.valid ? m.bottom : ground);
        for (const FrameMetrics& m : metrics) m_feetX.push_back(m.valid ? m.feetX : feet.front());
        for (std::size_t i = 0; i < metrics.size(); ++i) {
            const FrameMetrics& m = metrics[i];
            m_left.push_back(m.valid ? m.left : m_feetX[i]);
            m_right.push_back(m.valid ? m.right : m_feetX[i]);
        }
        m_bodyHeight = heightSum / static_cast<float>(feet.size());
        m_hasAnchor = true;
    }
}

bool Animation::loadFromAtlas(const sf::Image& atlas, unsigned row, AnchorMode mode, bool perFrameGround,
                              const Animation* sharedRow) {
    constexpr unsigned tile = 320, rows = 4;
    const unsigned columns = atlas.getSize().x / tile;
    if (row >= rows || (columns != 10 && columns != 19) ||
        atlas.getSize().x != tile * columns || atlas.getSize().y != tile * rows)
        return false;

    m_frames.clear(); m_durations.clear(); m_bottoms.clear();
    m_feetX.clear(); m_left.clear(); m_right.clear();
    m_hasAnchor = false; m_bodyHeight = 0.f;
    m_perFrameGround = perFrameGround; m_anchorLast = false;

    if (sharedRow && sharedRow->m_frames.size() == columns) {
        m_frames = sharedRow->m_frames;
        m_bottoms = sharedRow->m_bottoms;
        m_feetX = sharedRow->m_feetX;
        m_left = sharedRow->m_left;
        m_right = sharedRow->m_right;
        m_bodyHeight = sharedRow->m_bodyHeight;
        m_durations.assign(columns, m_defaultFrameTime);
        m_anchor = sharedRow->m_anchor;
        m_hasAnchor = sharedRow->m_hasAnchor;
        reset();
        return true;
    }
    const std::uint8_t* pixels = atlas.getPixelsPtr();
    if (!pixels) return false;
    std::vector<std::uint8_t> tilePixels(static_cast<std::size_t>(tile) * tile * 4);
    std::vector<FrameMetrics> metrics;
    // Many poses hold an identical frame. Share the GPU texture for those
    // frames while keeping their individual playback durations.
    using CachedFrame = std::pair<std::shared_ptr<sf::Texture>, FrameMetrics>;
    std::unordered_map<std::string, CachedFrame> frameCache;
    for (unsigned col = 0; col < columns; ++col) {
        for (unsigned y = 0; y < tile; ++y) {
            const std::size_t source = ((static_cast<std::size_t>(row) * tile + y) * tile * columns + col * tile) * 4;
            const std::size_t dest = static_cast<std::size_t>(y) * tile * 4;
            std::copy_n(pixels + source, tile * 4, tilePixels.data() + dest);
        }
        std::string key(reinterpret_cast<const char*>(tilePixels.data()), tilePixels.size());
        const auto found = frameCache.find(key);
        if (found != frameCache.end()) {
            m_frames.push_back(found->second.first);
            metrics.push_back(found->second.second);
            m_durations.push_back(m_defaultFrameTime);
            continue;
        }
        sf::Image img(sf::Vector2u(tile, tile), tilePixels.data());
        sf::Texture tex;
        if (!tex.loadFromImage(img)) {
            m_frames.clear(); m_durations.clear();
            return false;
        }
        const FrameMetrics measured = measureFrame(img);
        auto texture = std::make_shared<sf::Texture>(std::move(tex));
        metrics.push_back(measured);
        m_frames.push_back(texture);
        frameCache.emplace(std::move(key), CachedFrame{texture, measured});
        m_durations.push_back(m_defaultFrameTime);
    }
    setAnchors(metrics, mode);
    reset();
    return !m_frames.empty();
}

void Animation::addAirTransitions(const Animation& jump) {
    if (m_frames.empty() || jump.m_frames.size() < 2 ||
        m_feetX.size() != m_frames.size() || jump.m_feetX.size() != jump.m_frames.size())
        return;

    const std::size_t split = (jump.m_frames.size() + 1) / 2;
    std::vector<std::shared_ptr<sf::Texture>> frames;
    std::vector<float> bottoms, feet, left, right, durations;
    const std::size_t total = jump.m_frames.size() + m_frames.size();
    frames.reserve(total);
    auto append = [&](const Animation& source, std::size_t i) {
        frames.push_back(source.m_frames[i]);
        bottoms.push_back(source.m_bottoms[i]);
        feet.push_back(source.m_feetX[i]);
        left.push_back(source.m_left[i]);
        right.push_back(source.m_right[i]);
        durations.push_back(m_defaultFrameTime);
    };
    for (std::size_t i = 0; i < split; ++i) append(jump, i);
    for (std::size_t i = 0; i < m_frames.size(); ++i) {
        frames.push_back(std::move(m_frames[i]));
        bottoms.push_back(m_bottoms[i]);
        feet.push_back(m_feetX[i]);
        left.push_back(m_left[i]);
        right.push_back(m_right[i]);
        durations.push_back(m_durations[i]);
    }
    for (std::size_t i = split; i < jump.m_frames.size(); ++i) append(jump, i);
    m_frames = std::move(frames);
    m_bottoms = std::move(bottoms); m_feetX = std::move(feet);
    m_left = std::move(left); m_right = std::move(right);
    m_durations = std::move(durations);
    m_anchor = sf::Vector2f(m_feetX.front(), *std::max_element(m_bottoms.begin(), m_bottoms.end()));
    m_hasAnchor = true; m_perFrameGround = true; m_anchorLast = false;
    reset();
}

bool Animation::loadFromGif(const std::string& file) {
    m_frames.clear();
    m_durations.clear();
    m_hasAnchor = false;
    m_bodyHeight = 0.f;

    std::ifstream in(file, std::ios::binary);
    if (!in) return false;
    std::vector<unsigned char> buffer((std::istreambuf_iterator<char>(in)),
                                      std::istreambuf_iterator<char>());

    int* delays = nullptr;
    int w = 0, h = 0, count = 0, comp = 0;
    unsigned char* data = stbi_load_gif_from_memory(buffer.data(), static_cast<int>(buffer.size()),
                                                    &delays, &w, &h, &count, &comp, 4);
    if (!data) return false;

    for (int i = 0; i < count; ++i) {
        sf::Image img(sf::Vector2u(static_cast<unsigned>(w), static_cast<unsigned>(h)),
                      data + static_cast<std::size_t>(i) * w * h * 4);
        sf::Texture tex;
        if (!tex.loadFromImage(img)) break;
        m_frames.push_back(std::make_shared<sf::Texture>(std::move(tex)));
        const float d = (delays && delays[i] > 0) ? delays[i] / 1000.f : m_defaultFrameTime;
        m_durations.push_back(std::max(d, 0.02f));
    }
    stbi_image_free(data);
    if (delays) stbi_image_free(delays);

    reset();
    return !m_frames.empty();
}

void Animation::reset() {
    m_timer = 0.f;
    m_current = 0;
    m_reverse = false;
    m_finished = false;
}

void Animation::setTotalDuration(float seconds) {
    if (m_frames.empty() || seconds <= 0.f) return;
    const float each = seconds / static_cast<float>(m_frames.size());
    std::fill(m_durations.begin(), m_durations.end(), each);
}

void Animation::setTotalDurationSlowTail(float seconds, float tailFraction, float slowdown) {
    if (m_frames.empty() || seconds <= 0.f) return;
    const std::size_t n = m_frames.size();
    std::size_t tail = static_cast<std::size_t>(std::lround(static_cast<float>(n) * tailFraction));
    tail = std::min(std::max<std::size_t>(tail, 2), n);
    std::vector<float> w(n, 1.f);
    for (std::size_t k = 1; k <= tail; ++k)       // last frame = full slowdown, ramping up towards it
        w[n - tail + k - 1] = 1.f + (std::max(slowdown, 1.f) - 1.f) * static_cast<float>(k) / static_cast<float>(tail);
    float sum = 0.f;
    for (float x : w) sum += x;
    for (std::size_t i = 0; i < n; ++i) m_durations[i] = seconds * w[i] / sum;
}

float Animation::frameProgress() const {
    if (m_frames.empty()) return 0.f;
    if (m_finished) return 1.f;
    const float within = m_durations[m_current] > 0.f ? std::min(1.f, m_timer / m_durations[m_current]) : 0.f;
    return (static_cast<float>(m_current) + within) / static_cast<float>(m_frames.size());
}

float Animation::totalDuration() const {
    float total = 0.f;
    for (float d : m_durations) total += d;
    return total;
}

void Animation::restart(bool reversed) {
    reset();
    m_reverse = reversed;
    m_anchorLast = reversed;
}

void Animation::setReversed(bool reversed) {
    if (reversed == m_reverse) return;
    m_reverse = reversed;
    if (!m_frames.empty()) m_current = m_frames.size() - 1 - m_current;   // keep the same picture on screen
}

void Animation::update(float dt) {
    if (m_frames.empty() || m_finished) return;
    m_timer += dt;
    while (m_timer >= m_durations[m_current]) {
        m_timer -= m_durations[m_current];
        if (m_current + 1 < m_frames.size()) ++m_current;
        else if (m_loop) m_current = 0;
        else { m_finished = true; break; }
    }
}

void Animation::setFrame(std::size_t index) {
    if (m_frames.empty()) return;
    index = std::min(index, m_frames.size() - 1);
    m_current = m_reverse ? m_frames.size() - 1 - index : index;
    m_timer = 0.f;
    m_finished = false;
}

std::size_t Animation::displayIndex() const {
    if (m_frames.empty()) return 0;
    return m_reverse ? m_frames.size() - 1 - m_current : m_current;
}

const sf::Texture* Animation::currentTexture() const {
    if (m_frames.empty()) return nullptr;
    return m_frames[displayIndex()].get();
}

const sf::Texture* Animation::textureAtTime(float seconds) const {
    if (m_frames.empty()) return nullptr;
    const float total = totalDuration();
    if (total <= 0.f) return m_frames[0].get();
    float t = std::fmod(seconds, total);
    for (std::size_t i = 0; i < m_frames.size(); ++i) {
        if (t < m_durations[i]) return m_frames[i].get();
        t -= m_durations[i];
    }
    return m_frames.back().get();
}

float Animation::footShiftX() const {
    if (!m_hasAnchor) return 0.f;
    const std::size_t i = displayIndex();
    if (i >= m_feetX.size()) return 0.f;
    const float ref = (m_anchorLast && !m_feetX.empty()) ? m_feetX.back() : m_anchor.x;
    return m_feetX[i] - ref;
}

float Animation::drawnLeft() const {
    const std::size_t i = displayIndex();
    return i < m_left.size() ? m_left[i] : 0.f;
}

float Animation::drawnRight() const {
    const std::size_t i = displayIndex();
    return i < m_right.size() ? m_right[i] : 0.f;
}

sf::Vector2f Animation::anchor() const {
    if (m_hasAnchor) {
        float y = m_anchor.y;
        if (m_perFrameGround) {
            const std::size_t i = displayIndex();
            if (i < m_bottoms.size()) y = m_bottoms[i];
        }
        const float x = (m_anchorLast && !m_feetX.empty()) ? m_feetX.back() : m_anchor.x;
        return sf::Vector2f(x, y);
    }
    const sf::Texture* t = currentTexture();      // unknown -> bottom centre of the picture
    if (!t) return sf::Vector2f(0.f, 0.f);
    return sf::Vector2f(static_cast<float>(t->getSize().x) / 2.f, static_cast<float>(t->getSize().y));
}
