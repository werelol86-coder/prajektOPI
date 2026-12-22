// Модуль 1: Бой (правила, ходы и атаки; без вывода на экран и чтения клавиатуры)
//
// Время измеряется в тиках: TickRate тиков в секунду. Всё управление приходит
// через структуру Input, поэтому бой можно целиком проверить автотестами.
#pragma once
#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "story.h"

inline constexpr int TickRate = 30;
inline constexpr int PlayerMaxHp = 20;
inline constexpr int BossMaxHp = 8;
inline constexpr int InvulnTicks = TickRate;          // 1 секунда после попадания
inline constexpr int AttackMinTicks = 10 * TickRate;  // атака длится 10-15 секунд
inline constexpr int AttackMaxTicks = 15 * TickRate;
inline constexpr int DeathTicks = 2 * TickRate;       // сколько раскалывается сердце

// Шкала удара FIGHT
inline constexpr int FightWidth = 48;
inline constexpr int FightMissEdge = 5;                // по краям шкалы - промах
inline constexpr int FightCenterFirst = 20;            // центр: урон 2
inline constexpr int FightCenterLast = 27;
inline constexpr float FightSpeed = 1.2f;

enum class Difficulty { Easy, Normal };

enum class State {
    Attack,     // босс атакует, игрок уклоняется
    Menu,       // босс устал: FIGHT / ACT / MERCY
    ActMenu,
    MercyMenu,
    Fight,      // бежит маркер удара
    Message,    // текст на экране, ждём подтверждения
    Dead,
    Killed,     // концовка: босс добит
    Spared,     // концовка: босс пощажён
};

enum class AttackKind {
    None,  // ничего не появляется (для тестов)
    // Фаза 1
    Drops, SideShots, Walls,
    // Фаза 2
    Waves, Diagonals, BlueSoul, ColorBars,
    // Фаза 3
    Downpour, Spiral, Lasers, Finale,
};

enum class BulletKind {
    Plain,   // ранит всегда
    Blue,    // ранит, только если двигаться
    Orange,  // ранит, только если стоять
};

struct Vec {
    float x = 0;
    float y = 0;
};

// Размер внутренней части рамки боя в символах
struct Box {
    int w = 40;
    int h = 10;
};

struct Bullet {
    Vec pos{};
    Vec vel{};
    BulletKind kind = BulletKind::Plain;
    bool tall = false;    // полоса во всю высоту рамки
    float waveAmp = 0;    // размах волны по вертикали
    float waveBase = 0;   // средняя высота волны
    int age = 0;
};

struct Laser {
    bool vertical = false;
    int line = 0;       // верхняя строка или левый столбец луча
    int thickness = 1;
    int warning = 0;    // тиков до выстрела
    int firing = 0;     // тиков луч будет гореть после предупреждения
};

struct Input {
    int moveX = 0;          // удерживаемое направление: -1, 0, 1
    int moveY = 0;
    bool left = false;      // однократные нажатия для меню
    bool right = false;
    bool up = false;
    bool down = false;
    bool confirm = false;
    bool cancel = false;
};

struct Battle {
    // Настройки боя
    std::u32string playerName = U"Игрок";
    std::u32string bossName = U"Смайлик";
    Difficulty difficulty = Difficulty::Normal;

    State state = State::Attack;
    int stateTicks = 0;  // сколько тиков длится текущее состояние

    int hp = PlayerMaxHp;
    int bossHp = BossMaxHp;
    int invuln = 0;

    Box box;
    Vec heart;
    bool blueSoul = false;
    float fallSpeed = 0;
    bool grounded = true;

    AttackKind attack = AttackKind::None;
    int attackLength = AttackMaxTicks;
    int attackNumber = 0;  // номер атаки внутри фазы
    Phase phase = Phase::Cheer;
    std::vector<Bullet> bullets;
    std::vector<Laser> lasers;

    int menuIndex = 0;  // выбранная кнопка: FIGHT, ACT, MERCY
    int subIndex = 0;   // выбранная строка в ACT или MERCY
    bool acted = false;  // бесплатный разговор в этом окне уже использован
    float fightPos = 0;

    std::u32string speech;    // облачко босса
    std::u32string message;   // текст в рамке
    State afterMessage = State::Menu;

    std::mt19937 rng{1};

    // Начать бой заново (имена и сложность сохраняются)
    void start(std::uint32_t seed);

    // Один тик игры
    void update(const Input& input);

    // Начать конкретную атаку
    void startAttack(AttackKind kind);

    [[nodiscard]] bool canSpare() const { return bossHp <= 2; }
    [[nodiscard]] int bulletDamage() const { return difficulty == Difficulty::Easy ? 2 : 3; }
};

// Урон по боссу при остановке маркера в этом месте шкалы: 0, 1 или 2
[[nodiscard]] int fightDamage(float markerPos);

// Какая атака идёт под этим номером в данной фазе
[[nodiscard]] AttackKind attackFor(Phase phase, int number);
