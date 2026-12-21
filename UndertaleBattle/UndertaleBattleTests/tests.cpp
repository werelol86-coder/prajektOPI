// Автотесты проекта UndertaleBattle.
// Проверяют модули "Бой", "Сюжет" и "Интерфейс" (кроме самой консоли Windows),
// а также их совместную работу.
#include <algorithm>
#include <cmath>
#include <iostream>
#include <source_location>
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "battle.h"
#include "story.h"
#include "ui.h"

namespace {

// ---------------------------------------------------------------
// Мини-система тестов
// ---------------------------------------------------------------

int passedCount = 0;
int failedCount = 0;
bool caseOk = true;

enum class Kind { Positive, Negative };

// Если условие не выполнено, тест-кейс считается проваленным (выводится номер строки)
void expect(bool condition, const std::source_location at = std::source_location::current()) {
    if (!condition) {
        caseOk = false;
        std::cout << "      не выполнено условие в строке " << at.line() << "\n";
    }
}

template <class Test>
void run(const char* id, Kind, const char* action, const char* /*expected*/, Test test) {
    caseOk = true;
    test();
    ++(caseOk ? passedCount : failedCount);
    std::cout << (caseOk ? "[УСПЕШНО] " : "[ОШИБКА ] ") << id << "  " << action << "\n";
}

// ---------------------------------------------------------------
// Вспомогательные функции
// ---------------------------------------------------------------

// Бой без случайных атак: на арене только то, что добавил сам тест
Battle calm(AttackKind kind = AttackKind::None) {
    Battle b;
    b.start(1);
    b.startAttack(kind);
    b.attackLength = 100000;
    return b;
}

void tick(Battle& b, const Input& input = {}, int times = 1) {
    for (int i = 0; i < times; ++i) b.update(input);
}

Input move(int x, int y) { return {.moveX = x, .moveY = y}; }
const Input Confirm{.confirm = true};
const Input Cancel{.cancel = true};
const Input Left{.left = true};
const Input Right{.right = true};
const Input Down{.down = true};

// Бой, в котором босс уже устал и открыто меню
Battle tired(int bossHp = BossMaxHp) {
    Battle b;
    b.start(1);
    b.bossHp = bossHp;
    b.attack = AttackKind::None;
    b.attackLength = 1;
    tick(b);
    return b;
}

// Ударить, остановив маркер в нужном месте шкалы
void strike(Battle& b, float position) {
    b.menuIndex = 0;
    tick(b, Confirm);
    tick(b, {}, 2);
    b.fightPos = position;
    tick(b, Confirm);
}

Bullet at(float x, float y, BulletKind kind = BulletKind::Plain) {
    return {.pos = {x, y}, .kind = kind};
}

Keys press(const Input& input) {
    Keys keys;
    keys.game = input;
    return keys;
}

Keys type(std::u32string text) {
    Keys keys;
    keys.typed = std::move(text);
    return keys;
}

const Keys Enter = [] {
    Keys keys;
    keys.enter = true;
    keys.game.confirm = true;
    return keys;
}();

const Keys Escape = [] {
    Keys keys;
    keys.escape = true;
    return keys;
}();

// Пройти меню и ввод имён
App startedApp(std::u32string player = U"Марат", std::u32string boss = U"Санс") {
    App app;
    app.update(Enter);
    app.update(type(std::move(player)));
    app.update(Enter);
    app.update(type(std::move(boss)));
    app.update(Enter);
    return app;
}

int countCells(const Canvas& canvas, int row, Color color) {
    int count = 0;
    for (int x = 0; x < ScreenW; ++x) {
        const Cell& cell = canvas.at(x, row);
        if (cell.ch == U'█' && cell.color == color) ++count;
    }
    return count;
}

std::u32string faceOnScreen(const Battle& b) {
    Canvas canvas;
    drawBattle(canvas, b);
    std::u32string face;
    for (int y = 0; y < 7; ++y) face += canvas.row(y).substr(32, 13);
    return face;
}

bool heartInside(const Battle& b) {
    return b.heart.x >= 0 && b.heart.x <= static_cast<float>(b.box.w - 1) && b.heart.y >= 0
           && b.heart.y <= static_cast<float>(b.box.h - 1);
}

// Довести бой до меню уставшего босса, не давая игроку погибнуть
void surviveAttack(App& app) {
    for (int i = 0; i < AttackMaxTicks + 5 && app.battle.state == State::Attack; ++i) {
        app.battle.hp = PlayerMaxHp;
        app.update({});
    }
}

// ---------------------------------------------------------------
// Модуль "Бой"
// ---------------------------------------------------------------

void battleTests() {
    using enum Kind;
    std::cout << "=== Модуль БОЙ ===\n";

    run("B-01", Positive, "Начать новый бой", "HP 20, у босса 8, идёт атака первой фазы, пуль нет", [] {
        Battle b;
        b.start(1);
        expect(b.hp == PlayerMaxHp && b.bossHp == BossMaxHp);
        expect(b.state == State::Attack && b.phase == Phase::Cheer && b.attack == AttackKind::Drops);
        expect(b.bullets.empty() && b.lasers.empty() && b.invuln == 0);
    });

    run("B-02", Positive, "Удерживать по очереди все четыре направления", "Сердце движется в нужную сторону", [] {
        Battle b = calm();
        Vec was = b.heart;
        tick(b, move(1, 0));
        expect(b.heart.x > was.x && b.heart.y == was.y);
        was = b.heart;
        tick(b, move(-1, 0));
        expect(b.heart.x < was.x);
        was = b.heart;
        tick(b, move(0, 1));
        expect(b.heart.y > was.y && b.heart.x == was.x);
        was = b.heart;
        tick(b, move(0, -1));
        expect(b.heart.y < was.y);
    });

    run("B-03", Negative, "Долго держать каждое направление", "Сердце не выходит за рамку", [] {
        Battle b = calm();
        for (const Input& input : {move(-1, -1), move(1, -1), move(1, 1), move(-1, 1)}) {
            tick(b, input, 300);
            expect(heartInside(b));
        }
        expect(b.heart.x == 0 && b.heart.y == static_cast<float>(b.box.h - 1));
    });

    run("B-04", Negative, "Нажимать Z и X во время атаки", "Сердце стоит, атака продолжается", [] {
        Battle b = calm();
        const Vec was = b.heart;
        tick(b, Confirm);
        tick(b, Cancel);
        expect(b.heart.x == was.x && b.heart.y == was.y && b.state == State::Attack);
    });

    run("B-05", Positive, "Пуля попадает в сердце (обычная сложность)", "HP -3, включается неуязвимость", [] {
        Battle b = calm();
        b.bullets.push_back(at(b.heart.x, b.heart.y));
        tick(b);
        expect(b.hp == PlayerMaxHp - 3 && b.invuln == InvulnTicks);
    });

    run("B-06", Positive, "Пуля попадает в сердце (лёгкая сложность)", "HP -2", [] {
        Battle b = calm();
        b.difficulty = Difficulty::Easy;
        b.bullets.push_back(at(b.heart.x, b.heart.y));
        tick(b);
        expect(b.hp == PlayerMaxHp - 2);
    });

    run("B-07", Negative, "Пуля остаётся на сердце дольше секунды", "Второй урон только после неуязвимости", [] {
        Battle b = calm();
        b.bullets.push_back(at(b.heart.x, b.heart.y));
        tick(b, {}, InvulnTicks);
        expect(b.hp == PlayerMaxHp - 3);
        tick(b);
        expect(b.hp == PlayerMaxHp - 6);
    });

    run("B-08", Negative, "Пуля пролетает в соседней строке", "Урона нет", [] {
        Battle b = calm();
        b.bullets.push_back({.pos = {b.heart.x - 5, b.heart.y + 1}, .vel = {0.5f, 0}});
        tick(b, {}, 30);
        expect(b.hp == PlayerMaxHp);
    });

    run("B-09", Negative, "Пуля улетает далеко за рамку", "Пуля удаляется", [] {
        Battle b = calm();
        b.bullets.push_back({.pos = {1, 1}, .vel = {0, -1}});
        tick(b, {}, 20);
        expect(b.bullets.empty());
    });

    run("B-10", Positive, "Голубая полоса: стоять, затем двигаться", "Неподвижному урона нет, в движении есть", [] {
        Battle b = calm();
        b.bullets.push_back({.pos = {b.heart.x, 0}, .kind = BulletKind::Blue, .tall = true});
        tick(b, {}, 5);
        expect(b.hp == PlayerMaxHp);
        tick(b, move(0, 1));
        expect(b.hp < PlayerMaxHp);
    });

    run("B-11", Positive, "Оранжевая полоса: двигаться, затем стоять", "В движении урона нет, неподвижному есть", [] {
        Battle b = calm();
        b.bullets.push_back({.pos = {b.heart.x, 0}, .kind = BulletKind::Orange, .tall = true});
        tick(b, move(0, 1), 5);
        expect(b.hp == PlayerMaxHp);
        tick(b);
        expect(b.hp < PlayerMaxHp);
    });

    run("B-12", Positive, "Лазер наведён на строку сердца", "Во время предупреждения урона нет, при выстреле есть", [] {
        Battle b = calm();
        b.lasers.push_back({.line = static_cast<int>(b.heart.y), .warning = 10, .firing = 5});
        tick(b, {}, 10);
        expect(b.hp == PlayerMaxHp);
        tick(b);
        expect(b.hp < PlayerMaxHp);
        tick(b, {}, 10);
        expect(b.lasers.empty());
    });

    run("B-13", Negative, "Вертикальный лазер в стороне от сердца", "Урона нет", [] {
        Battle b = calm();
        b.lasers.push_back({.vertical = true, .line = 0, .thickness = 3, .warning = 2, .firing = 5});
        tick(b, {}, 20);
        expect(b.hp == PlayerMaxHp);
    });

    run("B-14", Positive, "Синяя душа: прыжок", "Сердце взлетает минимум на 3 клетки и возвращается на пол", [] {
        Battle b = calm(AttackKind::BlueSoul);
        b.attackLength = 100000;
        const float floor = static_cast<float>(b.box.h - 1);
        float top = floor;
        for (int i = 0; i < 20; ++i) {
            b.bullets.clear();
            tick(b, move(0, -1));
            top = std::min(top, b.heart.y);
        }
        for (int i = 0; i < 40; ++i) {
            b.bullets.clear();
            tick(b);
        }
        expect(top <= floor - 3 && b.heart.y == floor && b.grounded);
    });

    run("B-15", Negative, "Синяя душа: сразу отпустить прыжок", "Прыжок заметно ниже полного", [] {
        Battle b = calm(AttackKind::BlueSoul);
        float top = b.heart.y;
        tick(b, move(0, -1), 2);
        for (int i = 0; i < 30; ++i) {
            b.bullets.clear();
            tick(b);
            top = std::min(top, b.heart.y);
        }
        expect(top > static_cast<float>(b.box.h - 1) - 2);
    });

    run("B-16", Positive, "Атака заканчивается", "Открывается меню, пули и лазеры исчезают", [] {
        Battle b = calm();
        b.bullets.push_back(at(1, 1));
        b.lasers.push_back({.warning = 50, .firing = 5});
        b.attackLength = 1;
        b.stateTicks = 0;
        tick(b);
        expect(b.state == State::Menu && b.bullets.empty() && b.lasers.empty());
    });

    run("B-17", Positive, "Запустить 200 атак", "Каждая длится от 10 до 15 секунд", [] {
        Battle b;
        b.start(7);
        for (int i = 0; i < 200; ++i) {
            b.startAttack(AttackKind::Drops);
            expect(b.attackLength >= AttackMinTicks && b.attackLength <= AttackMaxTicks);
        }
    });

    run("B-18", Negative, "Проверить границы зон шкалы удара", "Края 0, центр 2, остальное 1", [] {
        expect(fightDamage(0) == 0 && fightDamage(4) == 0 && fightDamage(43) == 0 && fightDamage(47) == 0);
        expect(fightDamage(5) == 1 && fightDamage(19) == 1 && fightDamage(28) == 1 && fightDamage(42) == 1);
        expect(fightDamage(20) == 2 && fightDamage(27) == 2);
        expect(fightDamage(-10) == 0 && fightDamage(1000) == 0);
    });

    run("B-19", Positive, "Ударить в центр, подтвердить сообщение", "У босса -2 HP, начинается новая атака", [] {
        Battle b = tired();
        strike(b, 24);
        expect(b.bossHp == 6 && b.state == State::Message);
        tick(b, Confirm);
        expect(b.state == State::Attack);
    });

    run("B-20", Negative, "Выбрать FIGHT и не нажимать Z", "Промах: HP босса не меняется, ход закончен", [] {
        Battle b = tired();
        tick(b, Confirm);
        tick(b, {}, 60);
        expect(b.bossHp == BossMaxHp && b.state == State::Message && b.afterMessage == State::Attack);
    });

    run("B-21", Positive, "Поговорить через ACT, затем открыть ACT ещё раз", "Разговор бесплатный, но один за окно", [] {
        Battle b = tired();
        tick(b, Right);
        tick(b, Confirm);
        expect(b.state == State::ActMenu);
        tick(b, Confirm);
        expect(b.state == State::Message);
        tick(b, Confirm);
        expect(b.state == State::Menu);
        b.menuIndex = 1;
        tick(b, Confirm);
        expect(b.state == State::Message && b.afterMessage == State::Menu);
        tick(b, Confirm);
        strike(b, 10);
        expect(b.bossHp == BossMaxHp - 1);
    });

    run("B-22", Negative, "Открыть ACT и MERCY и нажать X", "Возврат в меню без траты хода", [] {
        Battle b = tired();
        for (const int button : {1, 2}) {
            b.menuIndex = button;
            tick(b, Confirm);
            tick(b, Cancel);
            expect(b.state == State::Menu && !b.acted);
        }
    });

    run("B-23", Negative, "Пощадить босса, когда у него 3 HP", "Пощады нет, ход закончен", [] {
        Battle b = tired(3);
        b.menuIndex = 2;
        tick(b, Confirm);
        tick(b, Confirm);
        expect(b.state == State::Message && b.afterMessage == State::Attack && b.bossHp == 3);
    });

    run("B-24", Positive, "Пощадить босса, когда у него 2 HP", "Мирная концовка", [] {
        Battle b = tired(2);
        b.menuIndex = 2;
        tick(b, Confirm);
        tick(b, Confirm);
        expect(b.state == State::Spared && b.speech == sparedPhrase());
    });

    run("B-25", Positive, "MERCY, \"Пропустить ход\"", "Начинается следующая атака", [] {
        Battle b = tired();
        b.menuIndex = 2;
        tick(b, Confirm);
        tick(b, Down);
        tick(b, Confirm);
        expect(b.state == State::Attack && b.bossHp == BossMaxHp);
    });

    run("B-26", Positive, "Ударить босса с 1 HP", "Концовка \"добил\", HP босса не уходит ниже 0", [] {
        Battle b = tired(1);
        strike(b, 24);
        expect(b.state == State::Killed && b.bossHp == 0);
    });

    run("B-27", Negative, "Попадание при 1 HP игрока", "HP 0 (не меньше), состояние поражения", [] {
        Battle b = calm();
        b.hp = 1;
        b.bullets.push_back(at(b.heart.x, b.heart.y));
        tick(b);
        expect(b.hp == 0 && b.state == State::Dead);
    });

    run("B-28", Negative, "Жать Z сразу после поражения, затем через 2 секунды",
        "Сначала ничего, потом бой заново с теми же именами", [] {
        Battle b = calm();
        b.playerName = U"Марат";
        b.difficulty = Difficulty::Easy;
        b.bossHp = 3;
        b.hp = 1;
        b.bullets.push_back(at(b.heart.x, b.heart.y));
        tick(b);
        tick(b, Confirm);
        expect(b.state == State::Dead);
        tick(b, {}, DeathTicks);
        tick(b, Confirm);
        expect(b.state == State::Attack && b.hp == PlayerMaxHp && b.bossHp == BossMaxHp);
        expect(b.playerName == U"Марат" && b.difficulty == Difficulty::Easy);
    });

    run("B-29", Positive, "Проверить очередь атак каждой фазы", "У фаз разные атаки, очередь идёт по кругу", [] {
        expect(attackFor(Phase::Cheer, 0) == AttackKind::Drops && attackFor(Phase::Cheer, 3) == AttackKind::Drops);
        expect(attackFor(Phase::Doubt, 1) == AttackKind::BlueSoul && attackFor(Phase::Doubt, 3) == AttackKind::ColorBars);
        expect(attackFor(Phase::Plea, 1) == AttackKind::Spiral && attackFor(Phase::Plea, 2) == AttackKind::Lasers);
    });

    run("B-30", Positive, "Перевести босса с 6 на 4 HP", "Следующая атака и реплика - первые из фазы 2", [] {
        Battle b = tired(6);
        strike(b, 24);
        tick(b, Confirm);
        expect(b.phase == Phase::Doubt && b.attack == AttackKind::Waves);
        expect(b.speech == bossPhrase(Phase::Doubt, 0, b.playerName));
    });

    run("B-31", Negative, "Каждая атака со случайным управлением", "Что-то появляется, сердце в рамке, HP в пределах", [] {
        std::mt19937 random{5};
        std::uniform_int_distribution<int> direction{-1, 1};
        for (int kind = 1; kind <= static_cast<int>(AttackKind::Finale); ++kind) {
            Battle b = calm(static_cast<AttackKind>(kind));
            bool spawned = false;
            for (int i = 0; i < AttackMaxTicks; ++i) {
                b.hp = PlayerMaxHp;
                tick(b, move(direction(random), direction(random)));
                spawned = spawned || !b.bullets.empty() || !b.lasers.empty();
                expect(heartInside(b) && b.hp >= 0 && b.bullets.size() < 200);
            }
            expect(spawned);
        }
    });

    run("B-32", Positive, "Создать 100 стен", "В каждой проход в 3 клетки в стороне от сердца", [] {
        Battle b = calm(AttackKind::Walls);
        for (int i = 0; i < 100; ++i) {
            b.bullets.clear();
            b.heart.y = static_cast<float>(i % b.box.h);
            b.stateTicks = TickRate / 2 - 1;  // следующий тик создаёт стену
            tick(b);
            expect(b.bullets.size() == static_cast<std::size_t>(b.box.h - 3));
            // Строка сердца перекрыта, но до прохода не дальше 4 клеток
            const auto blocked = [&](float y) {
                return std::ranges::any_of(b.bullets, [&](const Bullet& p) { return p.pos.y == y; });
            };
            expect(blocked(b.heart.y));
            bool reachable = false;
            for (int y = 0; y < b.box.h; ++y) {
                const float row = static_cast<float>(y);
                reachable = reachable || (!blocked(row) && std::abs(row - b.heart.y) <= 4);
            }
            expect(reachable);
        }
    });
}

// ---------------------------------------------------------------
// Модуль "Сюжет"
// ---------------------------------------------------------------

void storyTests() {
    using enum Kind;
    std::cout << "\n=== Модуль СЮЖЕТ ===\n";

    run("S-01", Positive, "Определить фазу по HP босса", "8-6 первая, 5-3 вторая, 2-1 третья", [] {
        expect(phaseFor(8) == Phase::Cheer && phaseFor(6) == Phase::Cheer);
        expect(phaseFor(5) == Phase::Doubt && phaseFor(3) == Phase::Doubt);
        expect(phaseFor(2) == Phase::Plea && phaseFor(1) == Phase::Plea);
    });

    run("S-02", Positive, "Взять первую реплику каждой фазы", "Это три заданные фразы смайлика", [] {
        expect(bossPhrase(Phase::Cheer, 0, U"") == U"Держись! Ты отлично уклоняешься!");
        expect(bossPhrase(Phase::Doubt, 0, U"") == U"Почему ты всё ещё здесь?.. Хватит бить меня.");
        expect(bossPhrase(Phase::Plea, 0, U"") == U"СТОЙ. Я НЕ ХОЧУ ИСЧЕЗАТЬ.");
    });

    run("S-03", Negative, "Запросить реплику с номером 6, 600 и -1", "Реплики идут по кругу, ошибки нет", [] {
        const auto first = bossPhrase(Phase::Cheer, 0, U"");
        expect(bossPhrase(Phase::Cheer, PhraseCount, U"") == first);
        expect(bossPhrase(Phase::Cheer, 600, U"") == first);
        expect(bossPhrase(Phase::Cheer, -1, U"") == first);
    });

    run("S-04", Positive, "Реплика с именем игрока", "Имя подставлено дважды заглавными", [] {
        expect(bossPhrase(Phase::Plea, 3, U"Алёна") == U"АЛЁНА. АЛЁНА. НЕ УХОДИ.");
    });

    run("S-05", Negative, "Перевести в заглавные смешанную строку", "Цифры и знаки не меняются", [] {
        expect(toUpper(U"ab яё 12!?") == U"AB ЯЁ 12!?");
        expect(toUpper(U"").empty());
    });

    run("S-06", Positive, "Получить все ответы ACT во всех фазах", "Тексты есть и различаются по фазам", [] {
        for (int i = 0; i < ActCount; ++i) {
            const Act act = static_cast<Act>(i);
            expect(!actTitle(act).empty() && !actResponse(act, Phase::Cheer).empty());
            expect(actResponse(act, Phase::Cheer) != actResponse(act, Phase::Doubt));
            expect(actResponse(act, Phase::Doubt) != actResponse(act, Phase::Plea));
        }
    });
}

// ---------------------------------------------------------------
// Модуль "Интерфейс"
// ---------------------------------------------------------------

void uiTests() {
    using enum Kind;
    std::cout << "\n=== Модуль ИНТЕРФЕЙС ===\n";

    run("U-01", Negative, "Писать за пределами экрана", "Лишнее отбрасывается, ошибки нет", [] {
        Canvas canvas;
        canvas.put(-1, 0, U'x');
        canvas.put(0, ScreenH, U'x');
        canvas.text(ScreenW - 2, 0, U"abcdef");
        expect(!canvas.contains(U"x") && canvas.contains(U"ab") && !canvas.contains(U"abc"));
    });

    run("U-02", Positive, "Открыть главное меню", "Есть пункты НАЧАТЬ, СЛОЖНОСТЬ, ВЫХОД; результатов нет", [] {
        App app;
        Canvas canvas;
        app.draw(canvas);
        expect(canvas.contains(U"НАЧАТЬ") && canvas.contains(U"СЛОЖНОСТЬ: ОБЫЧНАЯ") && canvas.contains(U"ВЫХОД"));
        expect(!canvas.contains(U"РЕЗУЛЬТАТЫ"));
    });

    run("U-03", Positive, "Выбрать пункт сложности и нажать дважды", "Обычная - лёгкая - обычная", [] {
        App app;
        app.update(press(Down));
        app.update(Enter);
        expect(app.difficulty == Difficulty::Easy);
        app.update(Enter);
        expect(app.difficulty == Difficulty::Normal && app.screen == Screen::MainMenu);
    });

    run("U-04", Positive, "Нажать вверх и подтвердить", "Курсор переходит на ВЫХОД, игра закрывается", [] {
        App app;
        app.update(press({.up = true}));
        app.update(Enter);
        expect(app.screen == Screen::Quit);
    });

    run("U-05", Positive, "Ввести оба имени, исправив букву", "Бой начинается с этими именами", [] {
        App app;
        app.update(Enter);
        app.update(type(U"Маратт"));
        Keys erase;
        erase.backspace = true;
        app.update(erase);
        app.update(Enter);
        app.update(type(U"Санс"));
        app.update(Enter);
        expect(app.screen == Screen::Fighting);
        expect(app.battle.playerName == U"Марат" && app.battle.bossName == U"Санс");
    });

    run("U-06", Negative, "Оставить оба имени пустыми", "Подставляются \"Игрок\" и \"Смайлик\"", [] {
        const App app = startedApp(U"", U"");
        expect(app.battle.playerName == U"Игрок" && app.battle.bossName == U"Смайлик");
    });

    run("U-07", Negative, "Ввести пробел первым и очень длинное имя", "Пробел пропущен, имя обрезано до 12", [] {
        const App app = startedApp(U" " + std::u32string(500, U'Ж'), U"Б");
        expect(app.battle.playerName == std::u32string(MaxNameLength, U'Ж'));
    });

    run("U-08", Negative, "Нажимать Esc при вводе имён и в бою", "Возврат на шаг назад, из боя - в меню", [] {
        App app;
        app.update(Enter);
        app.update(Enter);
        app.update(Escape);
        expect(app.screen == Screen::PlayerName);
        app.update(Escape);
        expect(app.screen == Screen::MainMenu);
        App fighting = startedApp();
        fighting.update(Escape);
        expect(fighting.screen == Screen::MainMenu);
    });

    run("U-09", Positive, "Нарисовать бой при HP 13 и HP босса 5", "Полоски: 13 из 20 и 15 из 24 клеток, решёток нет", [] {
        App app = startedApp();
        app.battle.hp = 13;
        app.battle.bossHp = 5;
        Canvas canvas;
        app.draw(canvas);
        expect(countCells(canvas, 23, Color::Yellow) == 13 && countCells(canvas, 23, Color::DarkRed) == 7);
        expect(countCells(canvas, 8, Color::Yellow) == 15 && countCells(canvas, 8, Color::DarkRed) == 9);
        expect(canvas.contains(U"13/20") && canvas.contains(U"5/8") && !canvas.contains(U"#"));
    });

    run("U-10", Positive, "Сравнить маску в разных фазах и у уставшего босса", "Все лица разные, есть zzZ", [] {
        Battle b = calm();
        const auto cheer = faceOnScreen(b);
        b.bossHp = 4;
        const auto doubt = faceOnScreen(b);
        b.bossHp = 1;
        const auto plea = faceOnScreen(b);
        expect(cheer != doubt && doubt != plea && cheer != plea);
        Battle sleepy = tired();
        Canvas canvas;
        drawBattle(canvas, sleepy);
        expect(faceOnScreen(sleepy) != cheer && canvas.contains(U"zzZ"));
    });

    run("U-11", Negative, "Жать Z в самом начале концовки", "Концовку нельзя пролистать случайно", [] {
        for (const State ending : {State::Killed, State::Spared}) {
            App app = startedApp();
            app.battle.state = ending;
            app.battle.stateTicks = 0;
            app.update(Enter);
            expect(app.screen == Screen::Fighting);
            app.battle.stateTicks = 8 * TickRate;
            app.update(Enter);
            expect(app.screen == Screen::MainMenu);
        }
    });

    run("U-12", Negative, "Нарисовать каждое состояние боя в разные моменты", "Ничего не падает", [] {
        App app = startedApp(std::u32string(12, U'W'), std::u32string(12, U'W'));
        Canvas canvas;
        for (int state = 0; state <= static_cast<int>(State::Spared); ++state) {
            app.battle.state = static_cast<State>(state);
            for (const int ticks : {0, 1, 20, 59, 70, 150, 300, 100000}) {
                app.battle.stateTicks = ticks;
                app.draw(canvas);
            }
        }
        expect(true);
    });
}

// ---------------------------------------------------------------
// Интеграция: все модули вместе
// ---------------------------------------------------------------

void integrationTests() {
    using enum Kind;
    std::cout << "\n=== ИНТЕГРАЦИЯ ===\n";

    run("I-01", Positive, "Пройти игру, всегда ударяя в центр", "4 удара, концовка \"добил\", выход в меню", [] {
        App app = startedApp();
        int hits = 0;
        while (app.battle.state != State::Killed && hits < 10) {
            surviveAttack(app);
            strike(app.battle, 24);
            ++hits;
            if (app.battle.state == State::Message) app.update(press(Confirm));
        }
        expect(hits == 4 && app.battle.state == State::Killed);
        for (int i = 0; i < 8 * TickRate; ++i) app.update({});
        app.update(press(Confirm));
        expect(app.screen == Screen::MainMenu);
    });

    run("I-02", Positive, "Бить по краю до 2 HP и пощадить", "Пройдены все три фазы, мирная концовка", [] {
        App app = startedApp();
        bool seenDoubt = false;
        while (app.battle.bossHp > 2) {
            surviveAttack(app);
            strike(app.battle, 10);
            app.update(press(Confirm));
            seenDoubt = seenDoubt || app.battle.phase == Phase::Doubt;
        }
        surviveAttack(app);
        expect(seenDoubt && app.battle.phase == Phase::Plea);
        app.update(press(Right));
        app.update(press(Right));
        app.update(press(Confirm));
        app.update(press(Confirm));
        expect(app.battle.state == State::Spared && app.battle.bossHp == 2);
    });

    run("I-03", Negative, "Не двигаться до поражения и начать заново", "Поражение, затем полный бой сначала", [] {
        App app = startedApp();
        for (int i = 0; i < 20000 && app.battle.state != State::Dead; ++i) {
            app.update(press(app.battle.state == State::Attack ? Input{} : Confirm));
            if (app.battle.state == State::Menu) app.battle.menuIndex = 2;
        }
        expect(app.battle.state == State::Dead && app.battle.hp == 0);
        for (int i = 0; i <= DeathTicks; ++i) app.update({});
        app.update(press(Confirm));
        expect(app.battle.state == State::Attack && app.battle.hp == PlayerMaxHp);
    });

    run("I-04", Positive, "Выйти из боя и начать новый", "HP, фаза и пули сброшены", [] {
        App app = startedApp();
        app.battle.hp = 4;
        app.battle.bossHp = 2;
        app.update(Escape);
        for (int i = 0; i < 3; ++i) app.update(Enter);
        expect(app.screen == Screen::Fighting && app.battle.hp == PlayerMaxHp);
        expect(app.battle.bossHp == BossMaxHp && app.battle.phase == Phase::Cheer && app.battle.bullets.empty());
    });
}

}  // namespace

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    battleTests();
    storyTests();
    uiTests();
    integrationTests();

    std::cout << "\nИТОГО: успешно " << passedCount << ", ошибок " << failedCount << ", всего "
              << passedCount + failedCount << "\n";
#ifdef _WIN32
    std::cout << "Нажмите Enter...\n";
    std::cin.get();
#endif
    return failedCount == 0 ? 0 : 1;
}
