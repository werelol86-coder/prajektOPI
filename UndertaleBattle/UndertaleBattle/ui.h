// Модуль 3: Интерфейс (экраны, отрисовка, клавиатура и консоль Windows)
//
// Сначала кадр собирается в Canvas (это обычный массив клеток), и только потом
// выводится в консоль. Поэтому всё, кроме класса Console, проверяется тестами.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "battle.h"

inline constexpr int ScreenW = 80;
inline constexpr int ScreenH = 29;
inline constexpr int MaxNameLength = 12;

enum class Color : std::uint8_t { Black, White, Gray, DarkRed, Red, Orange, Yellow, Green, Cyan, Blue };

struct Cell {
    char32_t ch = U' ';
    Color color = Color::White;

    bool operator==(const Cell&) const = default;
};

class Canvas {
public:
    void clear();
    // Всё, что выходит за экран, молча отбрасывается
    void put(int x, int y, char32_t ch, Color color = Color::White);
    void text(int x, int y, std::u32string_view value, Color color = Color::White);
    void centered(int y, std::u32string_view value, Color color = Color::White);
    void frame(int x, int y, int width, int height, Color color = Color::White);

    [[nodiscard]] const Cell& at(int x, int y) const;
    [[nodiscard]] std::u32string row(int y) const;
    // Есть ли такая надпись в какой-нибудь строке
    [[nodiscard]] bool contains(std::u32string_view value) const;

private:
    std::array<Cell, ScreenW * ScreenH> cells_{};
};

// Нажатия за один тик
struct Keys {
    Input game;
    bool enter = false;
    bool escape = false;
    bool backspace = false;
    std::u32string typed;  // введённые символы (для имён)
};

enum class Screen { MainMenu, PlayerName, BossName, Fighting, Quit };

// Переходы между экранами игры
struct App {
    Screen screen = Screen::MainMenu;
    int menuItem = 0;  // 0 - начать, 1 - сложность, 2 - выход
    Difficulty difficulty = Difficulty::Normal;
    std::u32string playerName;
    std::u32string bossName;
    std::uint32_t seed = 1;
    int ticks = 0;
    Battle battle;

    void update(const Keys& keys);
    void draw(Canvas& canvas) const;
};

void drawBattle(Canvas& canvas, const Battle& battle);

#ifdef _WIN32
// Настоящая консоль: при создании настраивается, при уничтожении восстанавливается
class Console {
public:
    Console();
    ~Console();
    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

    [[nodiscard]] bool ready() const { return ready_; }
    [[nodiscard]] Keys poll();
    void present(const Canvas& canvas);

private:
    void write(std::wstring_view value) const;

    void* input_ = nullptr;
    void* output_ = nullptr;
    unsigned long oldInputMode_ = 0;
    unsigned long oldOutputMode_ = 0;
    bool ready_ = false;
    bool modernTerminal_ = false;
    bool redraw_ = true;
    int width_ = 0;
    int height_ = 0;
    Canvas previous_;
    std::array<bool, 256> held_{};
};
#endif
