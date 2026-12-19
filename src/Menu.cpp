#include "Menu.h"
#include "Config.h"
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
    const sf::Color kP1(80, 150, 255);
    const sf::Color kP2(255, 100, 80);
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
    for (const std::string& name : m_characters) {
        Animation anim(true, 0.12f);
        const std::string real = std::string(Config::CHARACTERS_DIR) + "/" + name + "/idle";
        const std::string sample = std::string(Config::SAMPLES_DIR) + "/" + name + "/idle";
        if (anim.loadFromFolder(real) || anim.loadFromFolder(sample)) m_previews.emplace(name, std::move(anim));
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
                if (clicked) handleKey(point.x < Config::WIN_W / 2.f ? Key::Left : Key::Right);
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
        m_titleArtwork.draw(t);
        if (!m_titleArtwork.onMain())
            drawText(t, f, "[ BACK ]", 19, 80.f, 665.f, sf::Color(200, 200, 220));
        return;
    }
    // dark gradient background
    sf::RectangleShape top(sf::Vector2f(Config::WIN_W, Config::WIN_H * 0.5f));
    top.setFillColor(sf::Color(18, 18, 46));
    t.draw(top);
    sf::RectangleShape bottom(sf::Vector2f(Config::WIN_W, Config::WIN_H * 0.5f));
    bottom.setPosition(sf::Vector2f(0.f, Config::WIN_H * 0.5f));
    bottom.setFillColor(sf::Color(46, 22, 30));
    t.draw(bottom);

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
    const float cx = Config::WIN_W / 2.f;
    sf::RectangleShape header({Config::WIN_W, 5.f});
    header.setFillColor(kGold); t.draw(header);
    drawText(t, f, "SELECT YOUR FIGHTER", 48, cx, 23.f, kGold);
    drawText(t, f, m_setup.mode == PlayMode::Training ? "TRAINING  /  Choose a fighter and dummy" :
                    m_setup.mode == PlayMode::Arcade ? "ARCADE  /  Choose your fighter" :
                    "CHARACTER SELECT", 19, cx, 87.f, sf::Color(170, 180, 200));

    const int n = static_cast<int>(m_characters.size());
    const CardLayout layout(n);
    const float cardW = layout.width;
    const float cardH = 380.f;
    const float top = 140.f;

    for (int i = 0; i < n; ++i) {
        const float x = layout.x(i);
        sf::RectangleShape card(sf::Vector2f(cardW, cardH));
        card.setPosition(sf::Vector2f(x, top));
        card.setFillColor(sf::Color(24, 29, 49));
        card.setOutlineColor(sf::Color(80, 80, 110));
        card.setOutlineThickness(2.f);
        t.draw(card);
        sf::RectangleShape namePlate({cardW, 66.f});
        namePlate.setPosition({x, top + cardH - 66.f});
        namePlate.setFillColor(sf::Color(15, 20, 35)); t.draw(namePlate);

        auto it = m_previews.find(m_characters[i]);
        if (it != m_previews.end()) {
            if (const sf::Texture* tex = it->second.currentTexture()) {
                sf::Sprite s(*tex);
                s.setOrigin(it->second.anchor());
                const float body = it->second.bodyHeight() > 0.f ? it->second.bodyHeight() : static_cast<float>(tex->getSize().y);
                const float sc = 230.f / body;
                s.setScale(sf::Vector2f(sc, sc));
                s.setPosition(sf::Vector2f(x + cardW / 2.f, top + cardH - 80.f));
                t.draw(s);
            }
        }
        drawText(t, f, m_characters[i], 30, x + cardW / 2.f, top + cardH - 62.f, sf::Color::White);
    }

    // cursors (P1 drawn outside, P2 drawn inside, so they never hide each other)
    auto cursor = [&](int player, sf::Color col, float grow, const char* label) {
        const int i = m_cursor[player];
        const float x = layout.x(i);
        sf::RectangleShape r(sf::Vector2f(cardW + grow * 2.f, cardH + grow * 2.f));
        r.setPosition(sf::Vector2f(x - grow, top - grow));
        r.setFillColor(sf::Color::Transparent);
        r.setOutlineColor(m_locked[player] ? col : sf::Color(col.r, col.g, col.b, static_cast<std::uint8_t>(150 + 105 * std::sin(m_time * 8.f))));
        r.setOutlineThickness(m_locked[player] ? 7.f : 4.f);
        t.draw(r);
        const float ly = player == 0 ? top - 38.f : top + cardH + 12.f;
        drawText(t, f, std::string(label) + (m_locked[player] ? "  READY" : ""), 24, x + cardW / 2.f, ly, col);
    };
    cursor(0, kP1, 6.f, "P1");
    if (m_setup.mode != PlayMode::Arcade)
        cursor(1, kP2, 12.f, m_setup.mode == PlayMode::Training ? "DUMMY" : m_setup.vsCpu ? "CPU" : "P2");

    const std::string hint = m_setup.vsCpu
        ? (m_locked[0] ? "Choose your OPPONENT:  A / D or LEFT / RIGHT      ENTER or F: lock in      ESC: back"
                       : "A / D or LEFT / RIGHT: choose your fighter      ENTER or F: lock in      ESC: back")
        : "P1:  A / D + F          P2:  LEFT / RIGHT + COMMA          ESC: back";
    drawText(t, f, hint, 18, cx + 35.f, Config::WIN_H - 40.f, sf::Color(170, 170, 190));
    drawText(t, f, "[ BACK ]", 19, 80.f, 665.f, sf::Color(200, 200, 220));
}

void Menu::drawOptions(sf::RenderTarget& t, const sf::Font& f) const {
    const float cx = Config::WIN_W / 2.f;
    drawText(t, f, "MATCH OPTIONS", 56, cx, 40.f, kGold);
    drawText(t, f, m_setup.p1 + "   VS   " + m_setup.p2 + (m_setup.vsCpu ? "  (CPU)" : ""), 30, cx, 130.f, sf::Color(200, 200, 220));

    const std::string time = m_setup.roundTime <= 0.f ? "INFINITE" : std::to_string(static_cast<int>(m_setup.roundTime)) + " SEC";
    const std::string rows[2] = {
        "HEALTH BARS:   <   " + std::to_string(m_setup.roundsToWin) + "   >",
        "ROUND TIME:   <   " + time + "   >"
    };
    for (int i = 0; i < 2; ++i) {
        const bool sel = (i == m_optCursor);
        drawText(t, f, rows[i], sel ? 52 : 44, cx, 260.f + i * 110.f, sel ? kGold : sf::Color(200, 200, 210));
    }
    drawText(t, f, "Each fighter has this many health bars: a round lost = one bar gone. 0 bars = match over.",
             20, cx, 500.f, sf::Color(170, 170, 190));
    drawText(t, f, "[ CONTINUE ]", 32, cx, 565.f, kGold);
    drawText(t, f, "[ BACK ]", 19, 80.f, 665.f, sf::Color(200, 200, 220));
    drawText(t, f, "UP / DOWN: choose row      LEFT / RIGHT: change      ENTER or F: next      ESC: back",
             20, cx, Config::WIN_H - 40.f, sf::Color(170, 170, 190));
}

void Menu::drawStageSelect(sf::RenderTarget& t, const sf::Font& f) const {
    const float cx = Config::WIN_W / 2.f;
    drawText(t, f, "SELECT STAGE", 56, cx, 40.f, kGold);

    const std::string name = (m_stageCursor == 0) ? "RANDOM" : m_stages[m_stageCursor - 1];
    const sf::Texture* preview = nullptr;
    if (auto it = m_stagePreviews.find(name); it != m_stagePreviews.end()) preview = &it->second;
    if (preview && preview->getSize().x && preview->getSize().y) {
        const auto size = preview->getSize();
        sf::Sprite sprite(*preview);
        const int cropHeight = std::min(static_cast<int>(size.y), static_cast<int>(size.x * 260.f / 600.f));
        sprite.setTextureRect(sf::IntRect({0, static_cast<int>(size.y) - cropHeight},
                                         {static_cast<int>(size.x), cropHeight}));
        const float scale = 600.f / static_cast<float>(size.x);
        sprite.setScale({scale, scale});
        sprite.setPosition({cx - 300.f, 130.f});
        t.draw(sprite);
    } else {
        sf::RectangleShape panel({600.f, 260.f});
        panel.setPosition({cx - 300.f, 130.f});
        panel.setFillColor(sf::Color(24, 29, 49));
        panel.setOutlineColor(sf::Color(80, 80, 110)); panel.setOutlineThickness(2.f); t.draw(panel);
        drawText(t, f, m_stageCursor == 0 ? "RANDOM STAGE" : "CLASSIC STAGE", 30, cx, 235.f, kGold);
    }
    drawText(t, f, "<     " + name + "     >", 40, cx, 420.f, sf::Color::White);
    drawText(t, f, std::to_string(m_stageCursor + 1) + " / " + std::to_string(m_stages.size() + 1),
             19, cx, 480.f, sf::Color(170, 170, 190));
    drawText(t, f, "[ FIGHT ]", 36, cx, 555.f, kGold);
    drawText(t, f, "[ BACK ]", 19, 80.f, 665.f, sf::Color(200, 200, 220));
    drawText(t, f, "LEFT / RIGHT or A / D: choose      ENTER or F: fight      ESC: back",
             20, cx, Config::WIN_H - 40.f, sf::Color(170, 170, 190));
}
