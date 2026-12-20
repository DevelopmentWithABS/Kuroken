#pragma once
#include <SFML/Graphics.hpp>
#include <memory>
#include <string>
#include <vector>

// Plays a list of frames.
//   loadFromFolder: every .png in the folder, in number order (1.png, 2.png, ... 10.png)
//   loadFromGif:    used for GIF backgrounds
class Animation {
public:
    Animation(bool loop = true, float defaultFrameTime = 0.1f);

    // Where the fighter "stands" inside the frames (the anchor).
    //   Median     = middle between the feet, median over all frames (idle / walk / run: no jitter)
    //   FirstFrame = middle between the feet of the first frame (jump / ko / win: the picture
    //                starts exactly where the fighter was standing, baked-in movement plays after it)
    enum class AnchorMode { Median, FirstFrame };

    // perFrameGround: every frame stands on its OWN lowest pixel instead of one common floor line.
    // Used for the jump: the pictures already contain an upward arc, and this removes it so that
    // the drawing follows the physics (and the hurtbox) exactly.
    bool loadFromFolder(const std::string& folder, AnchorMode mode = AnchorMode::Median,
                        bool perFrameGround = false);
    // Load one row of a 10- or 19-column, 4-row fighter atlas.
    bool loadFromAtlas(const sf::Image& atlas, unsigned row, AnchorMode mode = AnchorMode::Median,
                       bool perFrameGround = false, const Animation* sharedRow = nullptr);
    bool loadFromGif(const std::string& file);
    // Add the jump's rise and landing poses around an airborne attack.
    void addAirTransitions(const Animation& jump);

    void reset();
    // Start from the first frame, or (reversed = true) play the SAME frames backwards: last frame -> first frame.
    // Reversed play measures the picture's travelling from the LAST frame (that is where the fighter starts).
    void restart(bool reversed);
    void update(float dt);
    void setTotalDuration(float seconds);   // stretch/shrink all frames to fit this time
    // Same as setTotalDuration, but the last `tailFraction` of the frames get slower and slower:
    // frame time grows from 1x up to `slowdown`x on the very last frame (the pose is held at the end).
    void setTotalDurationSlowTail(float seconds, float tailFraction, float slowdown);
    // How far through the picture SEQUENCE we are (0..1, counted in frames, not in seconds).
    float frameProgress() const;
    float totalDuration() const;
    void setReversed(bool reversed);        // play the frames backwards (walking backwards)

    bool empty() const { return m_frames.empty(); }
    bool finished() const { return m_finished; }
    std::size_t frameCount() const { return m_frames.size(); }
    std::size_t frameIndex() const { return displayIndex(); }   // the frame being shown (0-based)
    void setFrame(std::size_t index);                            // show this frame now (play position restarts inside it)
    const sf::Texture* currentTexture() const;
    // Looping lookup by time: for things that keep their own clock (fireballs).
    const sf::Texture* textureAtTime(float seconds) const;

    // Anchor in texture pixels: x = middle between the feet, y = the ground line (lowest drawn pixel).
    // Use it as the sprite origin so every move stands on the same spot.
    sf::Vector2f anchor() const;
    // Average height of the drawn body in pixels (transparent padding is NOT counted).
    // 0 if unknown (e.g. GIF) - then use the texture height.
    float bodyHeight() const { return m_bodyHeight; }
    // How far (texture pixels, + = right in the picture) the feet of the frame being shown have moved
    // away from the anchor. Only means something for FirstFrame animations (the picture moves inside
    // the canvas); 0 if unknown.
    float footShiftX() const;
    // Left / right edge of the drawn pixels of the frame being shown (texture pixels, no transparent
    // padding). Used to keep a travelling picture (knocked down, lunging ...) on the screen.
    float drawnLeft() const;
    float drawnRight() const;

private:
    struct FrameMetrics {
        bool valid = false;
        float feetX = 0.f, bottom = 0.f, height = 0.f, left = 0.f, right = 0.f;
    };
    static FrameMetrics measureFrame(const sf::Image& img);
    void setAnchors(const std::vector<FrameMetrics>& metrics, AnchorMode mode);
    std::size_t displayIndex() const;
    std::vector<std::shared_ptr<sf::Texture>> m_frames;
    std::vector<float> m_bottoms;       // lowest drawn pixel of every frame (for perFrameGround)
    std::vector<float> m_feetX;         // middle between the feet of every frame (for footShiftX)
    std::vector<float> m_left, m_right; // drawn left / right edge of every frame
    bool m_perFrameGround = false;
    std::vector<float> m_durations;     // seconds per frame
    bool m_loop;
    bool m_reverse = false;
    bool m_anchorLast = false;          // anchor x = feet of the LAST frame (reversed sequences)
    float m_defaultFrameTime;
    float m_timer = 0.f;
    std::size_t m_current = 0;
    bool m_finished = false;
    sf::Vector2f m_anchor{0.f, 0.f};
    bool m_hasAnchor = false;
    float m_bodyHeight = 0.f;
};
