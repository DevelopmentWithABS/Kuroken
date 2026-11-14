#pragma once
#include <SFML/Graphics.hpp>
#include <string>
#include <vector>
#include "Animation.h"

// A stage background. Three kinds are understood:
//   * a still picture   (png / jpg / bmp)
//   * an animated GIF
//   * a FOLDER of layer pictures (parallax): 1_sky.png, 2_far.png, 3_mid.png, 4_ground.png ...
//       - the layers are drawn in file-name order, the first one at the back
//       - back layers scroll slower than the camera, the last (front) layer moves 1:1 with the fighters
//       - optional: "name@30.png" sets the layer's speed by hand (30 = 30% of the camera speed)
//
// A background is never stretched. It is scaled evenly to the window height, which makes it wider than the
// window; that extra width is the stage the camera scrolls over (see Game::updateCamera).
class Background {
public:
    bool load(const std::string& path);   // file or folder
    void update(float dt);
    // draws in WORLD coordinates (the camera view must be set); camX = left edge of the screen
    void draw(sf::RenderTarget& target, float camX) const;

    float worldWidth() const { return m_worldW; }   // width of the whole stage in pixels

private:
    struct Layer {
        sf::Texture texture;
        float factor = 1.f;     // 1 = moves with the fighters, 0.1 = almost standing still
        float scale = 1.f;
        float offsetY = 0.f;
    };

    bool loadLayers(const std::string& folder);
    const sf::Texture* texture() const;

    Animation m_anim{true, 0.1f};
    sf::Texture m_still;
    bool m_animated = false;
    bool m_layered = false;
    std::vector<Layer> m_layers;
    float m_scale = 1.f;      // one scale for x and y -> no distortion
    float m_worldW = 0.f;
    float m_offsetY = 0.f;    // bottom of the picture sits on the bottom of the window
};
