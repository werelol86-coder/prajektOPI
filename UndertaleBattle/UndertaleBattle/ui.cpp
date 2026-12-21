#include "ui.h"

#include <algorithm>
#include <cmath>
#include <vector>

// Canvas

void Canvas::clear() { cells_.fill(Cell{}); }

void Canvas::put(int x, int y, char32_t ch, Color color) {
    if (x < 0 || x >= ScreenW || y < 0 || y >= ScreenH) return;
    cells_[static_cast<std::size_t>(y * ScreenW + x)] = {ch, color};
}

void Canvas::text(int x, int y, std::u32string_view value, Color color) {
    for (const char32_t ch : value) put(x++, y, ch, color);
}

void Canvas::centered(int y, std::u32string_view value, Color color) {
    text((ScreenW - static_cast<int>(value.size())) / 2, y, value, color);
}

void Canvas::frame(int x, int y, int width, int height, Color color) {
    for (int i = 1; i < width - 1; ++i) {
        put(x + i, y, U'?', color);
        put(x + i, y + height - 1, U'?', color);
    }
    for (int i = 1; i < height - 1; ++i) {
        put(x, y + i, U'?', color);
        put(x + width - 1, y + i, U'?', color);
    }
    put(x, y, U'?', color);
    put(x + width - 1, y, U'?', color);
    put(x, y + height - 1, U'?', color);
    put(x + width - 1, y + height - 1, U'?', color);
}

const Cell& Canvas::at(int x, int y) const {
    return cells_.at(static_cast<std::size_t>(y * ScreenW + x));
}

std::u32string Canvas::row(int y) const {
    std::u32string result;
    for (int x = 0; x < ScreenW; ++x) result += at(x, y).ch;
    return result;
}

bool Canvas::contains(std::u32string_view value) const {
    for (int y = 0; y < ScreenH; ++y) {
        if (row(y).find(value) != std::u32string::npos) return true;
    }
    return false;
}

namespace {

// Маска босса

constexpr int FaceHeight = 7;
using Face = std::array<std::u32string_view, FaceHeight>;

constexpr Face CheerFace{
    U" ??????????? ",
    U"??         ??",
    U"?   ^   ^   ?",
    U"?           ?",
    U"?  ?_____?  ?",
    U"??         ??",
    U" ??????????? ",
};
constexpr Face CheerTired{
    U" ??????????? ",
    U"??         ??",
    U"?   ?   ?   ?",
    U"?           ?",
    U"?     o     ?",
    U"??         ??",
    U" ??????????? ",
};
constexpr Face DoubtFace{
    U" ??????????? ",
    U"??   ?     ??",
    U"?   ^?  •   ?",
    U"?    ?      ?",
    U"?  ???????  ?",
    U"??      ?  ??",
    U" ??????????? ",
};
constexpr Face DoubtTired{
    U" ??????????? ",
    U"??   ?     ??",
    U"?   ??  ?   ?",
    U"?    ?      ?",
    U"?     o?    ?",
    U"??      ?  ??",
    U" ??????????? ",
};
constexpr Face PleaFace{
    U" ??????????? ",
    U"??  ??    ???",
    U"?  ???  ?   ?",
    U"? ??       ??",
    U"?  ??????  ??",
    U"???     ?  ??",
    U" ??????????? ",
};
constexpr Face PleaTired{
    U" ??????????? ",
    U"??  ??    ???",
    U"?  ???  ?   ?",
    U"? ??       ??",
    U"?  ?  o     ?",
    U"???     ?  ??",
    U" ??????????? ",
};

constexpr int FaceX = 32;
constexpr int BoxTop = 9;

const Face& faceFor(Phase phase, bool tired) {
    switch (phase) {
        case Phase::Cheer: return tired ? CheerTired : CheerFace;
        case Phase::Doubt: return tired ? DoubtTired : DoubtFace;
        case Phase::Plea:  break;
    }
    return tired ? PleaTired : PleaFace;
}

// crumble - сколько процентов маски уже рассыпалось
void drawFace(Canvas& canvas, const Face& face, Color color, int crumble = 0) {
    for (int y = 0; y < FaceHeight; ++y) {
        for (int x = 0; x < static_cast<int>(face[y].size()); ++x) {
            const int noise = (x * 37 + y * 71) % 100;
            if (noise >= crumble && face[y][x] != U' ') canvas.put(FaceX + x, y, face[y][x], color);
        }
    }
}

// Общие элементы

std::u32string number(int value) {
    const std::string digits = std::to_string(value);
    return {digits.begin(), digits.end()};
}

std::vector<std::u32string> wrap(std::u32string_view value, std::size_t width) {
    std::vector<std::u32string> lines{U""};
    while (!value.empty()) {
        const auto space = value.find(U' ');
        const std::u32string_view word = value.substr(0, space);
        value.remove_prefix(space == std::u32string_view::npos ? value.size() : space + 1);

        std::u32string& line = lines.back();
        if (!line.empty() && line.size() + 1 + word.size() > width) {
            lines.emplace_back(word);
        } else {
            if (!line.empty()) line += U' ';
            line += word;
        }
    }
    return lines;
}

// Текст, который "печатается" по буквам: letters - сколько букв уже видно
void typed(Canvas& canvas, int x, int y, std::u32string_view value, int width, int letters,
           Color color = Color::White) {
    for (const std::u32string& line : wrap(value, static_cast<std::size_t>(width))) {
        if (letters <= 0) break;
        canvas.text(x, y++, std::u32string_view{line}.substr(0, static_cast<std::size_t>(letters)), color);
        letters -= static_cast<int>(line.size()) + 1;
    }
}

// Жёлтая полоса на красном фоне, как в Undertale
void hpBar(Canvas& canvas, int x, int y, int value, int max, int width) {
    const int filled = (value * width + max - 1) / max;
    for (int i = 0; i < width; ++i) {
        canvas.put(x + i, y, U'?', i < filled ? Color::Yellow : Color::DarkRed);
    }
}

void drawSpeech(Canvas& canvas, const Battle& b) {
    if (b.speech.empty()) return;
    constexpr int X = 49;
    constexpr int Width = 30;
    const int height = static_cast<int>(wrap(b.speech, Width - 4).size()) + 2;
    canvas.frame(X, 1, Width, height);
    canvas.put(X, 2, U'<');
    typed(canvas, X + 2, 2, b.speech, Width - 4, b.stateTicks * 2);
}

// Рамка боя

struct Area {
    int x;  // левый верхний угол внутренней части
    int y;
};

Area drawBox(Canvas& canvas, Box box) {
    const int left = (ScreenW - box.w - 2) / 2;
    canvas.frame(left, BoxTop, box.w + 2, box.h + 2);
    return {left + 1, BoxTop + 1};
}

void putInside(Canvas& canvas, Area area, Box box, int x, int y, char32_t ch, Color color) {
    if (x >= 0 && x < box.w && y >= 0 && y < box.h) canvas.put(area.x + x, area.y + y, ch, color);
}

void drawArena(Canvas& canvas, const Battle& b, Area area) {
    for (const Laser& laser : b.lasers) {
        const bool warning = laser.warning > 0;
        const Color blink = (laser.warning / 3) % 2 == 0 ? Color::DarkRed : Color::Red;  // предупреждение мигает
        const int length = laser.vertical ? b.box.h : b.box.w;
        for (int i = 0; i < length; ++i) {
            for (int t = 0; t < laser.thickness; ++t) {
                const int x = laser.vertical ? laser.line + t : i;
                const int y = laser.vertical ? i : laser.line + t;
                putInside(canvas, area, b.box, x, y, warning ? U'·' : U'?', warning ? blink : Color::White);
            }
        }
    }

    const bool solid = b.attack == AttackKind::Walls || b.attack == AttackKind::BlueSoul;
    for (const Bullet& p : b.bullets) {
        const int x = static_cast<int>(std::lround(p.pos.x));
        const Color color = p.kind == BulletKind::Blue     ? Color::Cyan
                            : p.kind == BulletKind::Orange ? Color::Orange
                                                           : Color::White;
        if (p.tall) {
            for (int y = 0; y < b.box.h; ++y) putInside(canvas, area, b.box, x, y, U'?', color);
        } else {
            const int y = static_cast<int>(std::lround(p.pos.y));
            putInside(canvas, area, b.box, x, y, solid ? U'?' : U'?', color);
        }
    }

    // Сердце: красное, у синей души синее, после урона мигает
    const bool dim = b.invuln > 0 && (b.invuln / 3) % 2 == 0;
    const Color color = dim ? Color::Gray : b.blueSoul ? Color::Blue : Color::Red;
    putInside(canvas, area, b.box, static_cast<int>(std::lround(b.heart.x)),
              static_cast<int>(std::lround(b.heart.y)), U'?', color);
}

void drawActMenu(Canvas& canvas, const Battle& b, Area area) {
    for (int i = 0; i < ActCount; ++i) {
        const int x = area.x + 6 + (i % 2) * 22;
        const int y = area.y + 1 + (i / 2) * 2;
        canvas.text(x, y, actTitle(static_cast<Act>(i)), i == b.subIndex ? Color::Yellow : Color::White);
        if (i == b.subIndex) canvas.put(x - 2, y, U'?', Color::Red);
    }
    canvas.text(area.x + 2, area.y + b.box.h - 1, U"X - назад", Color::Gray);
}

void drawMercyMenu(Canvas& canvas, const Battle& b, Area area) {
    canvas.text(area.x + 6, area.y + 1, U"Пощадить", b.canSpare() ? Color::Yellow : Color::White);
    canvas.text(area.x + 6, area.y + 3, U"Пропустить ход");
    canvas.put(area.x + 4, area.y + 1 + b.subIndex * 2, U'?', Color::Red);
    canvas.text(area.x + 2, area.y + b.box.h - 1, U"X - назад", Color::Gray);
}

void drawFightBar(Canvas& canvas, const Battle& b, Area area) {
    canvas.text(area.x + 2, area.y, U"Жмите Z в зелёной зоне!");
    const int marker = static_cast<int>(b.fightPos);
    for (int i = 0; i < FightWidth; ++i) {
        const bool miss = i < FightMissEdge || i >= FightWidth - FightMissEdge;
        const bool center = i >= FightCenterFirst && i <= FightCenterLast;
        for (int y = 2; y <= 4; ++y) {
            canvas.put(area.x + 1 + i, area.y + y, miss ? U'?' : center ? U'?' : U'?',
                       miss ? Color::Gray : center ? Color::Green : Color::Yellow);
        }
    }
    for (int y = 1; y <= 5; ++y) canvas.put(area.x + 1 + marker, area.y + y, U'?');
}

void drawButtons(Canvas& canvas, const Battle& b) {
    constexpr std::array<std::u32string_view, 3> Titles{U"FIGHT", U"ACT", U"MERCY"};
    const bool active = b.state == State::Menu || b.state == State::ActMenu
                        || b.state == State::MercyMenu || b.state == State::Fight;
    for (int i = 0; i < 3; ++i) {
        const int x = 14 + i * 19;
        const bool selected = active && i == b.menuIndex;
        const Color color = selected ? Color::Yellow : Color::Orange;
        canvas.frame(x, 25, 14, 3, color);
        canvas.text(x + 5, 26, Titles[static_cast<std::size_t>(i)], color);
        if (selected && b.state == State::Menu) canvas.put(x + 2, 26, U'?', Color::Red);
    }
}

void drawStatus(Canvas& canvas, const Battle& b) {
    canvas.text(14, 23, b.playerName);
    canvas.text(28, 23, U"LV 1");
    canvas.text(35, 23, U"HP");
    hpBar(canvas, 38, 23, b.hp, PlayerMaxHp, PlayerMaxHp);
    canvas.text(40 + PlayerMaxHp, 23, number(b.hp) + U"/" + number(PlayerMaxHp));
}

void drawBossStatus(Canvas& canvas, const Battle& b) {
    constexpr int BarWidth = 24;
    canvas.text(27 - static_cast<int>(b.bossName.size()), 8, b.bossName,
                b.canSpare() ? Color::Yellow : Color::White);
    hpBar(canvas, 28, 8, b.bossHp, BossMaxHp, BarWidth);
    canvas.text(29 + BarWidth, 8, number(b.bossHp) + U"/" + number(BossMaxHp));
}

// Поражение и концовки

void drawDeath(Canvas& canvas, const Battle& b) {
    const int t = b.stateTicks;
    if (t < TickRate / 2) {
        canvas.put(40, 12, U'?', Color::Red);
    } else if (t < TickRate) {
        canvas.text(39, 12, U"? ?", Color::DarkRed);  // раскололось
    } else if (t < DeathTicks) {
        const int spread = (t - TickRate) / 2;
        const int fall = spread * spread / 16;
        for (const int side : {-1, 1}) {
            canvas.put(40 + side * (spread + 1), 12 + fall - 1, U'?', Color::Red);
            canvas.put(40 + side * (spread / 2 + 1), 12 + fall + 2, U'?', Color::Red);
        }
    } else {
        const std::u32string text = defeatText(b.playerName);
        typed(canvas, (ScreenW - static_cast<int>(text.size())) / 2, 12, text, ScreenW, (t - DeathTicks) * 2);
        canvas.centered(20, U"Z - попробовать снова      Esc - в меню", Color::Gray);
    }
}

void drawKilled(Canvas& canvas, const Battle& b) {
    const int t = b.stateTicks;
    const int crumble = std::max(0, t - 3 * TickRate);  // 3 секунды на последние слова
    if (crumble < 100) {
        drawFace(canvas, PleaFace, Color::Gray, crumble);
        typed(canvas, (ScreenW - static_cast<int>(b.speech.size())) / 2, 9, b.speech, ScreenW, t);
        return;
    }
    const Area area = drawBox(canvas, {40, 8});
    canvas.put(area.x + 20, area.y + 4, U'?', Color::Red);
    canvas.centered(21, killedEpilogue(), Color::Gray);
    canvas.centered(26, U"Z - в меню", Color::Gray);
}

void drawSpared(Canvas& canvas, const Battle& b) {
    // Трещины затягиваются: сначала разбитая маска, потом целая
    const int t = b.stateTicks;
    const Face& face = t < TickRate ? PleaTired : t < 2 * TickRate ? DoubtTired : CheerFace;
    drawFace(canvas, face, t < 2 * TickRate ? Color::White : Color::Yellow);
    typed(canvas, (ScreenW - static_cast<int>(b.speech.size())) / 2, 10, b.speech, ScreenW, t);
    if (t > 3 * TickRate) {
        canvas.centered(14, U":)", Color::Yellow);
        canvas.centered(26, U"Z - в меню", Color::Gray);
    }
}

// Меню и ввод имён

void drawMainMenu(Canvas& canvas, const App& app) {
    canvas.centered(3, U"U   N   D   E   R   .   .   .");
    constexpr std::array<std::u32string_view, 5> Smile{
        U"      ?? ",
        U"  ??    ?",
        U"        ?",
        U"  ??    ?",
        U"      ?? ",
    };
    for (int y = 0; y < static_cast<int>(Smile.size()); ++y) {
        canvas.text(35, 7 + y, Smile[static_cast<std::size_t>(y)], Color::Yellow);
    }

    const std::array<std::u32string, 3> items{
        U"НАЧАТЬ",
        app.difficulty == Difficulty::Easy ? U"СЛОЖНОСТЬ: ЛЁГКАЯ" : U"СЛОЖНОСТЬ: ОБЫЧНАЯ",
        U"ВЫХОД",
    };
    for (int i = 0; i < 3; ++i) {
        const int y = 16 + i * 2;
        canvas.text(31, y, items[static_cast<std::size_t>(i)], i == app.menuItem ? Color::Yellow : Color::White);
        if (i == app.menuItem) canvas.put(29, y, U'?', Color::Red);
    }
    canvas.centered(26, U"стрелки / WASD - выбор      Z / Enter - принять", Color::Gray);
}

void drawNameEntry(Canvas& canvas, std::u32string_view title, std::u32string_view name,
                   std::u32string_view fallback, int ticks) {
    canvas.centered(8, title);
    canvas.frame(30, 11, 20, 3);
    if (name.empty()) {
        canvas.text(32, 12, fallback, Color::Gray);
    } else {
        canvas.text(32, 12, name, Color::Yellow);
    }
    if ((ticks / (TickRate / 2)) % 2 == 0) canvas.put(32 + static_cast<int>(name.size()), 12, U'_');
    canvas.centered(17, U"Enter - дальше      Esc - назад", Color::Gray);
}

// true, когда ввод имени закончен
bool editName(std::u32string& name, const Keys& keys) {
    if (keys.backspace && !name.empty()) name.pop_back();
    for (const char32_t ch : keys.typed) {
        const bool leadingSpace = ch == U' ' && name.empty();
        if (ch >= U' ' && !leadingSpace && name.size() < MaxNameLength) name += ch;
    }
    return keys.enter;
}

}  // namespace

void drawBattle(Canvas& canvas, const Battle& b) {
    canvas.clear();
    if (b.state == State::Dead) return drawDeath(canvas, b);
    if (b.state == State::Killed) return drawKilled(canvas, b);
    if (b.state == State::Spared) return drawSpared(canvas, b);

    const bool attacking = b.state == State::Attack;
    // После FIGHT и пропуска хода босс уже проснулся, после разговора - ещё нет
    const bool tired = !attacking && !(b.state == State::Message && b.afterMessage == State::Attack);
    drawFace(canvas, faceFor(phaseFor(b.bossHp), tired),
             phaseFor(b.bossHp) == Phase::Plea ? Color::Red : Color::White);
    if (tired) canvas.text(FaceX + 14, 0, U"zzZ", Color::Cyan);
    if (attacking || b.state == State::Menu) drawSpeech(canvas, b);
    drawBossStatus(canvas, b);

    const Area area = drawBox(canvas, b.box);
    switch (b.state) {
        case State::Attack:
            drawArena(canvas, b, area);
            if (b.attack == AttackKind::BlueSoul) {
                canvas.centered(22, U"СИНЯЯ ДУША: вверх - прыжок", Color::Blue);
            } else if (b.attack == AttackKind::ColorBars) {
                canvas.centered(22, U"ГОЛУБОЕ - замри!  ОРАНЖЕВОЕ - двигайся!", Color::Cyan);
            }
            break;
        case State::Menu:
        case State::Message:
            typed(canvas, area.x + 2, area.y + 1, b.message, b.box.w - 4, b.stateTicks * 2);
            if (b.state == State::Message) canvas.text(area.x + b.box.w - 4, area.y + b.box.h - 1, U"Z ?", Color::Gray);
            break;
        case State::ActMenu:   drawActMenu(canvas, b, area); break;
        case State::MercyMenu: drawMercyMenu(canvas, b, area); break;
        case State::Fight:     drawFightBar(canvas, b, area); break;
        default: break;
    }

    drawStatus(canvas, b);
    drawButtons(canvas, b);
    canvas.centered(28, U"WASD/стрелки - движение   Z - выбор   X - назад   Esc - меню", Color::Gray);
}

void App::update(const Keys& keys) {
    ++ticks;
    switch (screen) {
        case Screen::MainMenu:
            if (keys.game.up) menuItem = (menuItem + 2) % 3;
            if (keys.game.down) menuItem = (menuItem + 1) % 3;
            if (keys.game.confirm) {
                if (menuItem == 0) {
                    screen = Screen::PlayerName;
                } else if (menuItem == 1) {
                    difficulty = difficulty == Difficulty::Easy ? Difficulty::Normal : Difficulty::Easy;
                } else {
                    screen = Screen::Quit;
                }
            }
            break;

        case Screen::PlayerName:
            if (keys.escape) {
                screen = Screen::MainMenu;
            } else if (editName(playerName, keys)) {
                screen = Screen::BossName;
            }
            break;

        case Screen::BossName:
            if (keys.escape) {
                screen = Screen::PlayerName;
            } else if (editName(bossName, keys)) {
                battle.playerName = playerName.empty() ? U"Игрок" : playerName;
                battle.bossName = bossName.empty() ? U"Смайлик" : bossName;
                battle.difficulty = difficulty;
                battle.start(seed + static_cast<std::uint32_t>(ticks));
                screen = Screen::Fighting;
            }
            break;

        case Screen::Fighting: {
            // Концовку нельзя пролистать случайным нажатием
            const bool endingSeen = (battle.state == State::Killed && battle.stateTicks > 7 * TickRate)
                                    || (battle.state == State::Spared && battle.stateTicks > 3 * TickRate);
            if (keys.escape || (endingSeen && keys.game.confirm)) {
                screen = Screen::MainMenu;
            } else {
                battle.update(keys.game);
            }
            break;
        }

        case Screen::Quit:
            break;
    }
}

void App::draw(Canvas& canvas) const {
    canvas.clear();
    switch (screen) {
        case Screen::MainMenu:   drawMainMenu(canvas, *this); break;
        case Screen::PlayerName: drawNameEntry(canvas, U"Как вас зовут?", playerName, U"Игрок", ticks); break;
        case Screen::BossName:   drawNameEntry(canvas, U"Как зовут босса?", bossName, U"Смайлик", ticks); break;
        case Screen::Fighting:   drawBattle(canvas, battle); break;
        case Screen::Quit:       break;
    }
}

// ---------------------------------------------------------------
// Консоль Windows
// ---------------------------------------------------------------
#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace {

std::wstring_view ansiColor(Color color) {
    switch (color) {
        case Color::Black:   return L"\x1b[38;2;0;0;0m";
        case Color::White:   return L"\x1b[38;2;240;240;240m";
        case Color::Gray:    return L"\x1b[38;2;128;128;128m";
        case Color::DarkRed: return L"\x1b[38;2;150;20;20m";
        case Color::Red:     return L"\x1b[38;2;255;40;40m";
        case Color::Orange:  return L"\x1b[38;2;255;150;30m";
        case Color::Yellow:  return L"\x1b[38;2;255;230;40m";
        case Color::Green:   return L"\x1b[38;2;60;220;80m";
        case Color::Cyan:    return L"\x1b[38;2;60;210;255m";
        case Color::Blue:    return L"\x1b[38;2;50;90;255m";
    }
    return L"\x1b[0m";
}

// В старой консоли со шрифтом Consolas части символов нет - подменяем похожими
wchar_t simpler(char32_t ch) {
    switch (ch) {
        case U'?': return L'?';
        case U'?': return L'?';
        case U'?': return L'?';
        case U'?': return L'?';
        case U'?': return L'/';
        case U'?': return L'\\';
        case U'?': return L'?';
        case U'?': return L'?';
        default:   return static_cast<wchar_t>(ch);
    }
}

}  // namespace

Console::Console() {
    input_ = GetStdHandle(STD_INPUT_HANDLE);
    output_ = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!GetConsoleMode(input_, &oldInputMode_) || !GetConsoleMode(output_, &oldOutputMode_)) return;
    if (!SetConsoleMode(output_, ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) return;
    // Без выделения мышью (иначе щелчок останавливает игру), Ctrl+C читаем сами
    SetConsoleMode(input_, ENABLE_EXTENDED_FLAGS | ENABLE_WINDOW_INPUT);
    modernTerminal_ = GetEnvironmentVariableW(L"WT_SESSION", nullptr, 0) > 0;
    SetConsoleTitleW(L"UNDER...");
    write(L"\x1b[?1049h\x1b[?25l\x1b[2J");  // отдельный экран без курсора
    ready_ = true;
}

Console::~Console() {
    if (!ready_) return;
    write(L"\x1b[0m\x1b[?25h\x1b[?1049l");
    SetConsoleMode(input_, oldInputMode_);
    SetConsoleMode(output_, oldOutputMode_);
}

void Console::write(std::wstring_view value) const {
    DWORD written = 0;
    WriteConsoleW(output_, value.data(), static_cast<DWORD>(value.size()), &written, nullptr);
}

Keys Console::poll() {
    Keys keys;
    std::array<bool, 256> tapped{};

    DWORD waiting = 0;
    while (GetNumberOfConsoleInputEvents(input_, &waiting) && waiting > 0) {
        INPUT_RECORD record{};
        DWORD count = 0;
        if (!ReadConsoleInputW(input_, &record, 1, &count) || count == 0) break;

        if (record.EventType == FOCUS_EVENT && !record.Event.FocusEvent.bSetFocus) {
            held_.fill(false);  // окно потеряло фокус - отпускаем все клавиши
        }
        if (record.EventType != KEY_EVENT) continue;

        const KEY_EVENT_RECORD& key = record.Event.KeyEvent;
        const auto code = static_cast<std::size_t>(key.wVirtualKeyCode & 0xFF);
        if (!key.bKeyDown) {
            held_[code] = false;
            continue;
        }

        // Коды клавиш не зависят от раскладки: WASD работает и на русской
        const bool first = !held_[code];
        held_[code] = true;
        tapped[code] = true;

        const wchar_t ch = key.uChar.UnicodeChar;
        if (ch >= L' ' && !(ch >= 0xD800 && ch <= 0xDFFF)) keys.typed += static_cast<char32_t>(ch);

        if (code == VK_UP || code == 'W') keys.game.up = true;
        if (code == VK_DOWN || code == 'S') keys.game.down = true;
        if (code == VK_LEFT || code == 'A') keys.game.left = true;
        if (code == VK_RIGHT || code == 'D') keys.game.right = true;
        if (code == VK_BACK) keys.backspace = true;
        if (first && (code == 'Z' || code == VK_RETURN || code == VK_SPACE)) keys.game.confirm = true;
        if (first && (code == 'X' || code == VK_BACK)) keys.game.cancel = true;
        if (first && code == VK_RETURN) keys.enter = true;
        const bool ctrlC = code == 'C' && (key.dwControlKeyState & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED));
        if (first && (code == VK_ESCAPE || ctrlC)) keys.escape = true;
    }

    const auto down = [&](int code) { return held_[static_cast<std::size_t>(code)] || tapped[static_cast<std::size_t>(code)]; };
    keys.game.moveX = (down(VK_RIGHT) || down('D') ? 1 : 0) - (down(VK_LEFT) || down('A') ? 1 : 0);
    keys.game.moveY = (down(VK_DOWN) || down('S') ? 1 : 0) - (down(VK_UP) || down('W') ? 1 : 0);
    return keys;
}

void Console::present(const Canvas& canvas) {
    CONSOLE_SCREEN_BUFFER_INFO info{};
    GetConsoleScreenBufferInfo(output_, &info);
    const int width = info.srWindow.Right - info.srWindow.Left + 1;
    const int height = info.srWindow.Bottom - info.srWindow.Top + 1;
    if (width != width_ || height != height_) {
        width_ = width;
        height_ = height;
        redraw_ = true;
        write(L"\x1b[0m\x1b[2J");
    }
    if (width < ScreenW || height < ScreenH) {
        write(L"\x1b[H\x1b[0mУвеличьте окно: нужно 80x29");
        redraw_ = true;
        return;
    }

    // Выводим только изменившиеся строки, чтобы экран не мерцал
    const int left = (width - ScreenW) / 2;
    const int top = (height - ScreenH) / 2;
    std::wstring out;
    for (int y = 0; y < ScreenH; ++y) {
        bool changed = redraw_;
        for (int x = 0; x < ScreenW && !changed; ++x) changed = canvas.at(x, y) != previous_.at(x, y);
        if (!changed) continue;

        out += L"\x1b[" + std::to_wstring(top + y + 1) + L';' + std::to_wstring(left + 1) + L'H';
        Color color = canvas.at(0, y).color;
        out += ansiColor(color);
        for (int x = 0; x < ScreenW; ++x) {
            const Cell& cell = canvas.at(x, y);
            if (cell.color != color) {
                color = cell.color;
                out += ansiColor(color);
            }
            out += modernTerminal_ ? static_cast<wchar_t>(cell.ch) : simpler(cell.ch);
        }
    }
    if (!out.empty()) write(out);
    previous_ = canvas;
    redraw_ = false;
}

#endif
