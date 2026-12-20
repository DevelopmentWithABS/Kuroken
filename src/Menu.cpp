#include "Menu.h"
#include "Config.h"
#include "FighterStyles.h"
#include "FighterAtlases.h"
#include "SoundManager.h"
#include "Text.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <random>

using Key = sf::Keyboard::Key;

namespace {
    const char* kTitleItems[] = {"1 PLAYER  -  EASY", "1 PLAYER  -  NORMAL", "1 PLAYER  -  HARD", "2 PLAYERS", "QUIT"};
    constexpr int kTitleCount = 5;

    bool isLeft(Key k)    { return k == Key::A || k == Key::Left; }
    bool isRight(Key k)   { return k == Key::D || k == Key::Right; }
    bool isUp(Key k)      { return k == Key::W || k == Key::Up; }
    bool isDown(Key k)    { return k == Key::S || k == Key::Down; }
    bool isConfirm(Key k) { return k == Key::Enter || k == Key::Space || k == Key::F || k == Key::Comma; }
    bool isBack(Key k)    { return k == Key::Escape || k == Key::Backspace; }

    const sf::Color kGold(255, 205, 40);
    const sf::Color kP1(255, 193, 76);
    const sf::Color kP2(255, 94, 105);
    const sf::Color kMuted(207, 191, 181);
    const sf::Color kEdge(128, 73, 47);
    const sf::Color kPanel(17, 12, 17, 238);

    void panel(sf::RenderTarget& t, float x, float y, float w, float h,
               sf::Color fill, sf::Color edge, float border = 1.f) {
        sf::RectangleShape r({w, h});
        r.setPosition({x, y});
        r.setFillColor(fill);
        r.setOutlineColor(edge);
        r.setOutlineThickness(border);
        t.draw(r);
    }
    void heading(sf::RenderTarget& t, const sf::Font& f, const std::string& title,
                 const std::string& caption) {
        panel(t, 0.f, 0.f, Config::WIN_W, 3.f, kGold, kGold, 0.f);
        panel(t, 0.f, 645.f, Config::WIN_W, 75.f, sf::Color(16, 9, 14, 245), kEdge, 0.f);
        panel(t, 0.f, 645.f, Config::WIN_W, 1.f, kEdge, kEdge, 0.f);
        drawText(t, f, title, 44, Config::WIN_W / 2.f, 15.f, kGold);
        drawText(t, f, caption, 17, Config::WIN_W / 2.f, 76.f, kMuted);
    }
    void actionButton(sf::RenderTarget& t, const sf::Font& f, const std::string& text) {
        panel(t, 505.f, 555.f, 270.f, 61.f, sf::Color(88, 17, 23), kGold, 2.f);
        drawText(t, f, text, 27, Config::WIN_W / 2.f, 564.f, kGold);
    }
    void drawCover(sf::RenderTarget& t, const sf::Texture& texture,
                   float x, float y, float w, float h) {
        const auto size = texture.getSize();
        if (!size.x || !size.y) return;
        const float ratio = w / h;
        int cw = static_cast<int>(size.x), ch = static_cast<int>(size.y);
        if (static_cast<float>(cw) / ch > ratio) cw = std::max(1, static_cast<int>(ch * ratio));
        else ch = std::max(1, static_cast<int>(cw / ratio));
        sf::Sprite sprite(texture);
        sprite.setTextureRect(sf::IntRect({(static_cast<int>(size.x) - cw) / 2,
                                          (static_cast<int>(size.y) - ch) / 2}, {cw, ch}));
        sprite.setScale({w / cw, h / ch});
        sprite.setPosition({x, y});
        t.draw(sprite);
    }

}

void Menu::playSound(const char* name) const { if (m_sound) m_sound->play(name); }

void Menu::open(const std::vector<std::string>& characters, const std::vector<std::string>& stages,
                const std::vector<std::string>& stagePaths) {
    namespace fs = std::filesystem;
    m_characters = characters;
    m_stages = stages;
    m_previews.clear();
    m_stagePreviews.clear();
    for (std::size_t i = 0; i < stagePaths.size() && i < stages.size(); ++i) {
        const auto ext = fs::path(stagePaths[i]).extension().string();
        // SFML loads the first GIF frame for the menu. Decode the animation only when the stage is played.
        if (ext != ".gif" && ext != ".png" && ext != ".jpg" && ext != ".jpeg" && ext != ".bmp") continue;
        sf::Texture texture;
        if (texture.loadFromFile(stagePaths[i])) {
            texture.setSmooth(true);
            m_stagePreviews.emplace(stages[i], std::move(texture));
        }
    }
    m_titleArtwork.load();
    if (m_submenuBackdrop.loadFromFile("assets/menu/submenu.png")) m_submenuBackdrop.setSmooth(true);
    for (const std::string& name : m_characters) {
        Animation anim(true, 0.12f);
        const std::string real = std::string(Config::CHARACTERS_DIR) + "/" + name + "/idle";
        const std::string sample = std::string(Config::SAMPLES_DIR) + "/" + name + "/idle";
        bool loaded = false;
        if (customFighterStyle(name)) {
            sf::Image atlas;
            const std::string folder = std::string(Config::CHARACTERS_DIR) + "/" + name;
            if (atlas.loadFromFile(fighterAtlasPath(folder, "locomotion"))) {
                loaded = anim.loadFromAtlas(atlas, 0);
                if (loaded && atlas.getSize().x == 320u * 19u) anim.setTotalDuration(1.2f);
            }
        }
        if (loaded || anim.loadFromFolder(real) || anim.loadFromFolder(sample))
            m_previews.emplace(name, std::move(anim));
    }
    goToTitle();
}

bool Menu::onMainTitle() const {
    return m_screen == Screen::Title && (!m_titleArtwork.ready() || m_titleArtwork.onMain());
}

void Menu::startMode(PlayMode mode) {
    m_setup.mode = mode;
    m_setup.vsCpu = true;
    m_setup.cpuLevel = 2;
    m_setup.roundTime = mode == PlayMode::Training ? 0.f : Config::ROUND_TIME;
    m_setup.roundsToWin = Config::ROUNDS_TO_WIN;
    toCharSelect();
}

void Menu::goToTitle() {
    m_screen = Screen::Title;
    m_titleArtwork.reset();
    m_quit = false;
    m_locked[0] = m_locked[1] = false;
    m_setup = MatchSetup{};
}

void Menu::toCharSelect() {
    m_screen = Screen::CharSelect;
    m_locked[0] = m_locked[1] = false;
    auto find = [&](const char* n, int fallback) {
        auto it = std::find(m_characters.begin(), m_characters.end(), n);
        return it == m_characters.end() ? fallback : static_cast<int>(it - m_characters.begin());
    };
    const int count = static_cast<int>(m_characters.size());
    m_cursor[0] = find(Config::DEFAULT_P1, 0);
    m_cursor[1] = find(Config::DEFAULT_P2, count > 1 ? 1 : 0);
    m_p2Manual = false;
    if (m_setup.vsCpu) m_cursor[1] = defaultOpponent(m_cursor[0]);
}

// 1-player game: the opponent chosen automatically. RYO -> IORI, IORI -> RYO (any other fighter -> IORI,
// or RYO if he is IORI himself). Only used until the player picks the opponent by hand.
int Menu::defaultOpponent(int p1Index) const {
    const int count = static_cast<int>(m_characters.size());
    auto find = [&](const char* n) {
        auto it = std::find(m_characters.begin(), m_characters.end(), n);
        return it == m_characters.end() ? -1 : static_cast<int>(it - m_characters.begin());
    };
    const int a = find(Config::DEFAULT_P1), b = find(Config::DEFAULT_P2);
    if (p1Index == a && b >= 0) return b;
    if (p1Index == b && a >= 0) return a;
    if (b >= 0 && b != p1Index) return b;
    if (a >= 0 && a != p1Index) return a;
    return count > 1 ? (p1Index + 1) % count : p1Index;
}

void Menu::applyTitleResult(TitleArtwork::Result result) {
    m_setup.mode = PlayMode::Standard;
    using R = TitleArtwork::Result;
    switch (result) {
        case R::None: return;
        case R::Exit: m_quit = true; return;
        case R::Easy:   m_setup.vsCpu = true; m_setup.cpuLevel = 1; break;
        case R::Normal: m_setup.vsCpu = true; m_setup.cpuLevel = 2; break;
        case R::Hard:   m_setup.vsCpu = true; m_setup.cpuLevel = 3; break;
        case R::Versus: m_setup.vsCpu = false; m_setup.cpuLevel = 2; break;
    }
    toCharSelect();
}

namespace {
    struct CardLayout {
        float width, left, gap;
        explicit CardLayout(int n) : gap(18.f) {
            width = n > 0 ? std::min(240.f, (Config::WIN_W - 100.f - (n - 1) * gap) / n) : 0.f;
            left = (Config::WIN_W - (n * width + std::max(0, n - 1) * gap)) / 2.f;
        }
        float x(int i) const { return left + i * (width + gap); }
    };
}

void Menu::finishSelection() {
    if (m_locked[0] && m_setup.mode == PlayMode::Arcade && !m_characters.empty()) {
        m_cursor[1] = 0;
        if (m_cursor[1] == m_cursor[0] && m_characters.size() > 1) m_cursor[1] = 1;
        m_locked[1] = true;
    }
    if (!m_locked[0] || !m_locked[1] || m_characters.empty()) return;
    m_setup.p1 = m_characters[m_cursor[0]];
    m_setup.p2 = m_characters[m_cursor[1]];
    m_screen = m_setup.mode == PlayMode::Training ? Screen::StageSelect : Screen::Options;
    m_optCursor = 0;
    m_stageCursor = 0;
}

bool Menu::handleMouse(sf::Vector2f point, bool clicked) {
    if (clicked && point.x >= 15.f && point.x <= 145.f && point.y >= 650.f &&
        (m_screen != Screen::Title || !onMainTitle())) {
        handleKey(Key::Escape);
        return false;
    }
    if (m_screen == Screen::Title) {
        if (!m_titleArtwork.ready()) {
            const int row = static_cast<int>((point.y - 320.f) / 62.f);
            if (point.y >= 320.f && point.x >= 350.f && point.x <= 930.f && row >= 0 && row < kTitleCount) {
                m_titleCursor = row;
                if (clicked) handleKey(Key::Enter);
            }
            return false;
        }
        if (clicked && !m_titleArtwork.onMain() && point.x <= 145.f && point.y >= 650.f) {
            handleKey(Key::Escape); return false;
        }
        bool changed = false;
        if (!m_titleArtwork.hover(point, changed)) return false;
        if (changed) playSound("menu_move");
        if (clicked) { playSound("menu_select"); applyTitleResult(m_titleArtwork.confirm()); }
        return false;
    }
    if (m_screen == Screen::CharSelect) {
        const int n = static_cast<int>(m_characters.size());
        const CardLayout layout(n);
        if (point.y < 140.f || point.y > 520.f) return false;
        for (int i = 0; i < n; ++i) {
            if (point.x < layout.x(i) || point.x > layout.x(i) + layout.width) continue;
            const int player = m_locked[0] ? 1 : 0;
            if (m_cursor[player] != i) { m_cursor[player] = i; playSound("menu_move"); }
            if (clicked) {
                m_locked[player] = true;
                if (player == 0 && m_setup.vsCpu && !m_p2Manual) m_cursor[1] = defaultOpponent(i);
                playSound("menu_select"); finishSelection();
            }
            break;
        }
        return false;
    }
    if (m_screen == Screen::Options) {
        if (point.x > 300.f && point.x < 980.f) {
            int row = point.y >= 245.f && point.y < 330.f ? 0 :
                      point.y >= 355.f && point.y < 440.f ? 1 : -1;
            if (row >= 0) {
                if (m_optCursor != row) playSound("menu_move");
                m_optCursor = row;
                if (clicked && point.x >= 690.f)
                    handleKey(point.x < 825.f ? Key::Left : Key::Right);
            }
        }
        if (clicked && point.y >= 555.f && point.y <= 620.f && point.x >= 490.f && point.x <= 790.f)
            return handleKey(Key::Enter);
        if (clicked && point.y >= 655.f && point.x < 160.f) handleKey(Key::Escape);
        return false;
    }
    if (m_screen == Screen::StageSelect && clicked) {
        if (point.y >= 540.f && point.y <= 625.f && point.x >= 490.f && point.x <= 790.f)
            return handleKey(Key::Enter);
        if (point.y >= 410.f && point.y <= 520.f) {
            if (point.x < Config::WIN_W / 2.f - 100.f) handleKey(Key::Left);
            if (point.x > Config::WIN_W / 2.f + 100.f) handleKey(Key::Right);
        }
        if (point.y >= 655.f && point.x < 160.f) handleKey(Key::Escape);
    }
    return false;
}

bool Menu::handleKey(Key key) {
    const int count = static_cast<int>(m_characters.size());
    if (m_screen == Screen::CharSelect && count == 0) return false;

    if (m_screen == Screen::Title) {
        if (m_titleArtwork.ready()) {
            if (isBack(key)) { playSound("menu_move"); applyTitleResult(m_titleArtwork.back()); }
            else if (isUp(key)) { if (m_titleArtwork.move(-1)) playSound("menu_move"); }
            else if (isDown(key)) { if (m_titleArtwork.move(1)) playSound("menu_move"); }
            else if (isConfirm(key)) { playSound("menu_select"); applyTitleResult(m_titleArtwork.confirm()); }
            return false;
        }
        if (isBack(key)) { m_quit = true; return false; }
        if (isUp(key))   { m_titleCursor = (m_titleCursor + kTitleCount - 1) % kTitleCount; playSound("menu_move"); }
        if (isDown(key)) { m_titleCursor = (m_titleCursor + 1) % kTitleCount; playSound("menu_move"); }
        if (isConfirm(key)) {
            playSound("menu_select");
            if (m_titleCursor == 4) { m_quit = true; return false; }
            m_setup.vsCpu = (m_titleCursor < 3);
            m_setup.cpuLevel = m_titleCursor + 1;
            toCharSelect();
        }
        return false;
    }

    if (m_screen == Screen::CharSelect) {
        if (isBack(key)) {
            playSound("menu_move");
            if (m_locked[1])      m_locked[1] = false;
            else if (m_locked[0]) m_locked[0] = false;
            else                  goToTitle();
            return false;
        }
        // Player 1: A / D + F.  In a 1-player game the arrow keys and Enter work for P1 too.
        // Player 2: Left / Right + comma (2-player game only).
        const bool vs = m_setup.vsCpu;
        const bool p1Left  = key == Key::A || (vs && key == Key::Left);
        const bool p1Right = key == Key::D || (vs && key == Key::Right);
        const bool p1Lock  = key == Key::F || (vs && (key == Key::Enter || key == Key::Space));
        const bool p2Left  = !vs && key == Key::Left;
        const bool p2Right = !vs && key == Key::Right;
        const bool p2Lock  = !vs && key == Key::Comma;

        if (!m_locked[0]) {
            bool moved = false;
            if (p1Left)  { m_cursor[0] = (m_cursor[0] + count - 1) % count; playSound("menu_move"); moved = true; }
            if (p1Right) { m_cursor[0] = (m_cursor[0] + 1) % count;         playSound("menu_move"); moved = true; }
            if (moved && vs && !m_p2Manual) m_cursor[1] = defaultOpponent(m_cursor[0]);   // opponent follows
            if (p1Lock)  { m_locked[0] = true; playSound("menu_select"); }
        } else if (vs && !m_locked[1]) {
            // 1 player: after locking in, the same keys choose the opponent (the automatic one is already selected)
            if (p1Left)  { m_cursor[1] = (m_cursor[1] + count - 1) % count; m_p2Manual = true; playSound("menu_move"); }
            if (p1Right) { m_cursor[1] = (m_cursor[1] + 1) % count;         m_p2Manual = true; playSound("menu_move"); }
            if (p1Lock)  { m_locked[1] = true; playSound("menu_select"); }
        }
        // 2 players: P2 has his own cursor, completely independent of P1 (the same fighter may be taken twice)
        if (!vs && !m_locked[1]) {
            if (p2Left)  { m_cursor[1] = (m_cursor[1] + count - 1) % count; playSound("menu_move"); }
            if (p2Right) { m_cursor[1] = (m_cursor[1] + 1) % count;         playSound("menu_move"); }
            if (p2Lock)  { m_locked[1] = true; playSound("menu_select"); }
        }

        finishSelection();
        return false;
    }

    if (m_screen == Screen::Options) {
        if (isBack(key)) {
            playSound("menu_move");
            m_screen = Screen::CharSelect;
            m_locked[0] = m_locked[1] = false;
            return false;
        }
        if (isUp(key) || isDown(key)) { m_optCursor = 1 - m_optCursor; playSound("menu_move"); }
        if (isLeft(key) || isRight(key)) {
            const int dir = isRight(key) ? 1 : -1;
            if (m_optCursor == 0) {                                   // health bars 1..5
                m_setup.roundsToWin = (m_setup.roundsToWin - 1 + dir + 5) % 5 + 1;
            } else {                                                  // 60 s -> 120 s -> infinite
                const float times[3] = {60.f, 120.f, 0.f};
                int idx = 0;
                for (int i = 0; i < 3; ++i) if (times[i] == m_setup.roundTime) idx = i;
                m_setup.roundTime = times[(idx + dir + 3) % 3];
            }
            playSound("menu_move");
        }
        if (isConfirm(key)) {
            playSound("menu_select");
            m_screen = Screen::StageSelect;
            m_stageCursor = 0;
        }
        return false;
    }

    // Stage select
    const int items = static_cast<int>(m_stages.size()) + 1;      // RANDOM + every stage
    if (isBack(key)) {
        playSound("menu_move");
        if (m_setup.mode == PlayMode::Training) {
            m_screen = Screen::CharSelect;
            m_locked[0] = m_locked[1] = false;
        } else m_screen = Screen::Options;
        return false;
    }
    if (isLeft(key))  { m_stageCursor = (m_stageCursor + items - 1) % items; playSound("menu_move"); }
    if (isRight(key)) { m_stageCursor = (m_stageCursor + 1) % items;         playSound("menu_move"); }
    if (isConfirm(key)) {
        playSound("menu_select");
        m_setup.stage = m_stageCursor - 1;                         // -1 = random
        if (m_setup.stage >= 0 && m_stages.empty()) m_setup.stage = -1;
        return true;
    }
    return false;
}

void Menu::update(float dt) {
    m_time += dt;
    if (m_screen == Screen::Title) m_titleArtwork.update(dt);
    for (auto& [name, anim] : m_previews) anim.update(dt);
}

void Menu::draw(sf::RenderTarget& t, const sf::Font& f) const {
    if (m_screen == Screen::Title && m_titleArtwork.ready()) {
        m_titleArtwork.draw(t, f);
        if (!m_titleArtwork.onMain())
            drawText(t, f, "[ BACK ]", 19, 80.f, 665.f, sf::Color(200, 200, 220));
        return;
    }
    if (m_submenuBackdrop.getSize().x && m_submenuBackdrop.getSize().y) {
        sf::Sprite bg(m_submenuBackdrop);
        bg.setScale({Config::WIN_W / m_submenuBackdrop.getSize().x,
                     Config::WIN_H / m_submenuBackdrop.getSize().y});
        t.draw(bg);
    } else {
        panel(t, 0.f, 0.f, Config::WIN_W, Config::WIN_H, sf::Color(19, 10, 15), kEdge, 0.f);
    }

    switch (m_screen) {
        case Screen::Title:       drawTitle(t, f); break;
        case Screen::CharSelect:  drawCharSelect(t, f); break;
        case Screen::Options:     drawOptions(t, f); break;
        case Screen::StageSelect: drawStageSelect(t, f); break;
    }
}

void Menu::drawTitle(sf::RenderTarget& t, const sf::Font& f) const {
    const float cx = Config::WIN_W / 2.f;
    drawText(t, f, "KUROKEN", 120, cx, 90.f, kGold);
    drawText(t, f, "2D FIGHTING GAME", 28, cx, 230.f, sf::Color(200, 200, 220));
    for (int i = 0; i < kTitleCount; ++i) {
        const bool sel = (i == m_titleCursor);
        const std::string label = sel ? std::string("> ") + kTitleItems[i] + " <" : kTitleItems[i];
        drawText(t, f, label, sel ? 46 : 38, cx, 320.f + i * 62.f, sel ? kGold : sf::Color(200, 200, 210));
    }
    drawText(t, f, "W / S or UP / DOWN: choose      ENTER or F: select      ESC: quit",
             20, cx, Config::WIN_H - 40.f, sf::Color(170, 170, 190));
}

void Menu::drawCharSelect(sf::RenderTarget& t, const sf::Font& f) const {
    const std::string caption = m_setup.mode == PlayMode::Training ? "TRAINING  /  FIGHTER ROSTER" :
                                m_setup.mode == PlayMode::Arcade ? "ARCADE  /  FIGHTER ROSTER" : "FIGHTER ROSTER";
    heading(t, f, "SELECT YOUR FIGHTER", caption);
    const int n = static_cast<int>(m_characters.size());
    const CardLayout layout(n);
    const float top = 150.f, cardH = 350.f, cardW = layout.width;
    for (int i = 0; i < n; ++i) {
        const float x = layout.x(i);
        const FighterStyle* style = customFighterStyle(m_characters[i]);
        const sf::Color accent = style ? sf::Color(style->red, style->green, style->blue) : kEdge;
        panel(t, x, top, cardW, cardH, kPanel, kEdge, 1.f);
        panel(t, x + 5.f, top + 5.f, cardW - 10.f, 3.f, accent, accent, 0.f);
        panel(t, x + 1.f, top + cardH - 61.f, cardW - 2.f, 60.f,
              sf::Color(42, 15, 22), kEdge, 0.f);
        auto it = m_previews.find(m_characters[i]);
        if (it != m_previews.end()) {
            if (const sf::Texture* tex = it->second.currentTexture()) {
                sf::Sprite sprite(*tex);
                const sf::Vector2f anchor = it->second.anchor();
                sprite.setOrigin(anchor);
                const float body = std::max(1.f, it->second.bodyHeight());
                const float extent = std::max(std::abs(it->second.drawnLeft() - anchor.x),
                                              std::abs(it->second.drawnRight() - anchor.x));
                const float scale = std::min(225.f / body, (cardW - 20.f) / std::max(1.f, 2.f * extent));
                sprite.setScale({scale, scale});
                sprite.setPosition({x + cardW / 2.f, top + cardH - 70.f});
                t.draw(sprite);
            }
        }
        drawText(t, f, m_characters[i], n > 6 ? 21 : 26, x + cardW / 2.f, top + cardH - 56.f, sf::Color::White);
        if (n <= 6)
            drawText(t, f, style ? style->title : "Classic", 15, x + cardW / 2.f,
                     top + cardH - 25.f, style ? accent : kMuted);
    }
    auto cursor = [&](int player, sf::Color col, float grow, const char* label) {
        if (n == 0 || m_cursor[player] < 0 || m_cursor[player] >= n) return;
        const float x = layout.x(m_cursor[player]);
        panel(t, x - grow, top - grow, cardW + grow * 2.f, cardH + grow * 2.f,
              sf::Color::Transparent, col, m_locked[player] ? 4.f : 2.f);
        drawText(t, f, std::string(label) + (m_locked[player] ? "  READY" : ""), 19,
                 x + cardW / 2.f, player == 0 ? 116.f : 515.f, col);
    };
    cursor(0, kP1, 4.f, "P1");
    if (m_setup.mode != PlayMode::Arcade)
        cursor(1, kP2, 8.f, m_setup.mode == PlayMode::Training ? "DUMMY" : m_setup.vsCpu ? "CPU" : "P2");
    const int active = m_locked[0] && m_setup.mode != PlayMode::Arcade ? 1 : 0;
    if (n && m_cursor[active] >= 0 && m_cursor[active] < n) {
        if (const auto* style = customFighterStyle(m_characters[m_cursor[active]])) {
            panel(t, 230.f, 551.f, 820.f, 62.f, kPanel, kEdge, 1.f);
            const std::string detail = std::string(style->combo) + "     /     POWER  " + style->power;
            drawText(t, f, detail, 21, Config::WIN_W / 2.f, 566.f,
                     sf::Color(style->red, style->green, style->blue));
        }
    }
    const std::string hint = m_setup.vsCpu
        ? (m_locked[0] ? "Choose opponent  /  A D or LEFT RIGHT  /  ENTER or F: lock" :
                         "A D or LEFT RIGHT: choose  /  ENTER or F: lock")
        : "P1  A D + F     /     P2  LEFT RIGHT + COMMA";
    drawText(t, f, hint, 18, Config::WIN_W / 2.f + 45.f, 665.f, kMuted);
    drawText(t, f, "[ BACK ]", 19, 80.f, 665.f, kGold);
}

void Menu::drawOptions(sf::RenderTarget& t, const sf::Font& f) const {
    const float cx = Config::WIN_W / 2.f;
    heading(t, f, "MATCH OPTIONS", "SET THE RULES");
    panel(t, 300.f, 125.f, 680.f, 73.f, kPanel, kEdge);
    drawText(t, f, m_setup.p1 + "   VS   " + m_setup.p2 + (m_setup.vsCpu ? "  (CPU)" : ""),
             27, cx, 140.f, sf::Color::White);
    const std::string time = m_setup.roundTime <= 0.f ? "INFINITE" :
                             std::to_string(static_cast<int>(m_setup.roundTime)) + " SEC";
    const std::string labels[2] = {"HEALTH BARS", "ROUND TIME"};
    const std::string values[2] = {std::to_string(m_setup.roundsToWin), time};
    for (int i = 0; i < 2; ++i) {
        const bool selected = i == m_optCursor;
        const float y = 245.f + i * 110.f;
        panel(t, 300.f, y, 680.f, 80.f, kPanel, selected ? kGold : kEdge, selected ? 2.f : 1.f);
        panel(t, 300.f, y + 1.f, 5.f, 78.f, selected ? kGold : kEdge, kEdge, 0.f);
        drawText(t, f, labels[i], 25, 330.f, y + 20.f, selected ? kGold : kMuted, Align::Left);
        drawText(t, f, "<   " + values[i] + "   >", 27, 825.f, y + 19.f,
                 selected ? kGold : sf::Color::White);
    }
    drawText(t, f, "A lost round removes one health bar. The match ends at zero.",
             19, cx, 490.f, kMuted);
    actionButton(t, f, "CONTINUE");
    drawText(t, f, "[ BACK ]", 19, 80.f, 665.f, kGold);
    drawText(t, f, "UP / DOWN: choose  /  LEFT / RIGHT: change  /  ENTER or F: next",
             18, cx + 45.f, 665.f, kMuted);
}

void Menu::drawStageSelect(sf::RenderTarget& t, const sf::Font& f) const {
    const float cx = Config::WIN_W / 2.f;
    heading(t, f, "SELECT STAGE", "ARENA SELECTION");
    constexpr float x = 340.f, y = 125.f, w = 600.f, h = 300.f;
    panel(t, x, y, w, h, kPanel, kEdge, 2.f);
    if (m_stageCursor == 0) {
        std::vector<const sf::Texture*> previews;
        for (const auto& stage : m_stages) {
            auto it = m_stagePreviews.find(stage);
            if (it != m_stagePreviews.end()) previews.push_back(&it->second);
        }
        if (!previews.empty()) {
            for (int tile = 0; tile < 4; ++tile) {
                const float tx = x + (tile % 2) * (w / 2.f);
                const float ty = y + (tile / 2) * (h / 2.f);
                drawCover(t, *previews[static_cast<std::size_t>(tile) % previews.size()],
                          tx + 2.f, ty + 2.f, w / 2.f - 4.f, h / 2.f - 4.f);
            }
        }
        sf::CircleShape rim(47.f, 64);
        rim.setPosition({cx - 47.f, y + h / 2.f - 47.f});
        rim.setFillColor(kGold); t.draw(rim);
        sf::CircleShape seal(43.f, 64);
        seal.setPosition({cx - 43.f, y + h / 2.f - 43.f});
        seal.setFillColor(sf::Color(43, 11, 18)); t.draw(seal);
        drawText(t, f, "?", 65, cx, y + h / 2.f - 46.f, kGold);
    } else if (m_stageCursor <= static_cast<int>(m_stages.size())) {
        auto it = m_stagePreviews.find(m_stages[m_stageCursor - 1]);
        if (it != m_stagePreviews.end()) drawCover(t, it->second, x + 3.f, y + 3.f, w - 6.f, h - 6.f);
        else drawText(t, f, "PREVIEW UNAVAILABLE", 22, cx, y + 130.f, kMuted);
    }
    panel(t, x, y, w, h, sf::Color::Transparent, kGold, 2.f);
    const std::string name = m_stageCursor == 0 ? "RANDOM" : m_stages[m_stageCursor - 1];
    drawText(t, f, "<     " + name + "     >", 35, cx, 435.f, sf::Color::White);
    drawText(t, f, std::to_string(m_stageCursor + 1) + " / " + std::to_string(m_stages.size() + 1),
             18, cx, 486.f, kMuted);
    actionButton(t, f, "FIGHT");
    drawText(t, f, "[ BACK ]", 19, 80.f, 665.f, kGold);
    drawText(t, f, "LEFT / RIGHT or A / D: choose  /  ENTER or F: fight",
             18, cx + 45.f, 665.f, kMuted);
}
