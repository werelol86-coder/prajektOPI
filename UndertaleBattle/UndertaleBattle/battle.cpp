#include "battle.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace {

constexpr float HeartSpeedX = 0.7f;   // клетки за тик (по горизонтали клетка вдвое уже)
constexpr float HeartSpeedY = 0.35f;
constexpr float JumpSpeed = 0.55f;
constexpr float Gravity = 0.035f;
constexpr int SubSteps = 2;           // движение проверяется по полтика, чтобы пуля не перескочила сердце
constexpr int AttackDelay = TickRate / 2;

int randomInt(Battle& b, int first, int last) {
    return std::uniform_int_distribution<int>{first, last}(b.rng);
}

float randomFloat(Battle& b, float first, float last) {
    return std::uniform_real_distribution<float>{first, last}(b.rng);
}

void enter(Battle& b, State state) {
    b.state = state;
    b.stateTicks = 0;
}

void showMessage(Battle& b, std::u32string text, State next) {
    b.message = std::move(text);
    b.afterMessage = next;
    enter(b, State::Message);
}

Box boxFor(AttackKind kind) {
    switch (kind) {
        case AttackKind::Walls:    return {50, 10};
        case AttackKind::BlueSoul: return {50, 8};
        case AttackKind::Spiral:
        case AttackKind::Lasers:
        case AttackKind::Finale:   return {44, 11};
        default:                   return {40, 10};
    }
}

// Следующая атака по очереди. При смене фазы очередь начинается сначала
void startNextAttack(Battle& b) {
    const Phase phase = phaseFor(b.bossHp);
    if (phase != b.phase) {
        b.phase = phase;
        b.attackNumber = 0;
    }
    b.startAttack(attackFor(phase, b.attackNumber));
    b.speech = bossPhrase(phase, b.attackNumber, b.playerName);
    ++b.attackNumber;
}

void openMenu(Battle& b) {
    b.bullets.clear();
    b.lasers.clear();
    b.blueSoul = false;
    b.invuln = 0;
    b.acted = false;
    b.menuIndex = 0;
    b.subIndex = 0;
    b.box = {50, 7};
    b.speech = tiredPhrase();
    b.message = U"* " + b.bossName + (b.canSpare() ? U" больше не может." : U" устал. -.- zzZ");
    enter(b, State::Menu);
}

// Появление пуль

void addBullet(Battle& b, Vec pos, Vec vel, BulletKind kind = BulletKind::Plain) {
    b.bullets.push_back({.pos = pos, .vel = vel, .kind = kind});
}

// Одна пуля сверху; aimed - точно над сердцем
void addDrop(Battle& b, float speed, bool aimed) {
    const float x = aimed ? std::round(b.heart.x) : static_cast<float>(randomInt(b, 0, b.box.w - 1));
    addBullet(b, {x, -1}, {0, speed});
}

// Стена с проходом. Проход всегда в стороне от сердца, но так, чтобы до него можно было успеть
void addWall(Battle& b) {
    constexpr int Gap = 3;
    const int last = b.box.h - Gap;
    const int here = std::clamp(static_cast<int>(std::lround(b.heart.y)) - Gap / 2, 0, last);
    int shift = randomInt(b, 2, 3) * (randomInt(b, 0, 1) == 0 ? -1 : 1);
    if (here + shift < 0 || here + shift > last) shift = -shift;
    const int gapTop = here + shift;
    for (int y = 0; y < b.box.h; ++y) {
        if (y < gapTop || y >= gapTop + Gap) {
            addBullet(b, {static_cast<float>(b.box.w), static_cast<float>(y)}, {-0.35f, 0});
        }
    }
}

void addLaser(Battle& b) {
    const bool vertical = randomInt(b, 0, 1) == 1;
    const int thickness = vertical ? 3 : 1;
    const int limit = (vertical ? b.box.w : b.box.h) - thickness;
    const float aim = vertical ? b.heart.x : b.heart.y;
    const int line = std::clamp(static_cast<int>(std::lround(aim)) - thickness / 2, 0, limit);
    b.lasers.push_back({.vertical = vertical, .line = line, .thickness = thickness,
                        .warning = 24, .firing = 10});
}

void spawn(Battle& b) {
    const int t = b.stateTicks - AttackDelay;
    if (t < 0) return;

    const float w = static_cast<float>(b.box.w);
    const float h = static_cast<float>(b.box.h);
    const bool fromLeft = randomInt(b, 0, 1) == 0;

    switch (b.attack) {
        case AttackKind::None:
            break;

        case AttackKind::Drops:
            if (t % 18 == 0) addDrop(b, 0.22f, t % 36 == 0);
            break;

        case AttackKind::SideShots:
            if (t % 20 == 0) {
                const float y = t % 40 == 0 ? std::round(b.heart.y)
                                            : static_cast<float>(randomInt(b, 0, b.box.h - 1));
                addBullet(b, {fromLeft ? -1 : w, y}, {fromLeft ? 0.4f : -0.4f, 0});
            }
            break;

        case AttackKind::Walls:
            if (t % 75 == 0) addWall(b);
            break;

        case AttackKind::Waves:
            if (t % 11 == 0) {
                const float base = randomFloat(b, 2, h - 3);
                b.bullets.push_back({.pos = {fromLeft ? -1 : w, base},
                                     .vel = {fromLeft ? 0.45f : -0.45f, 0},
                                     .waveAmp = 2,
                                     .waveBase = base});
            }
            break;

        case AttackKind::Diagonals:
            if (t % 7 == 0) {
                const float vx = fromLeft ? 0.35f : -0.35f;
                float x = static_cast<float>(randomInt(b, 0, b.box.w - 1));
                if (t % 21 == 0) x = b.heart.x - vx / 0.22f * (b.heart.y + 1);  // прицельный
                addBullet(b, {x, -1}, {vx, 0.22f});
            }
            break;

        case AttackKind::BlueSoul:
            // Препятствия на полу, через них нужно перепрыгивать
            if (t % 40 == 0) {
                const int height = randomInt(b, 1, 2);
                for (int i = 1; i <= height; ++i) {
                    addBullet(b, {w, h - static_cast<float>(i)}, {-0.45f, 0});
                }
            }
            break;

        case AttackKind::ColorBars:
            if (t % 42 == 0) {
                const auto kind = randomInt(b, 0, 1) == 0 ? BulletKind::Blue : BulletKind::Orange;
                b.bullets.push_back({.pos = {w, 0}, .vel = {-0.6f, 0}, .kind = kind, .tall = true});
            }
            break;

        case AttackKind::Downpour:
            if (t % 3 == 0) addDrop(b, randomFloat(b, 0.24f, 0.36f), t % 24 == 0);
            break;

        case AttackKind::Spiral:
            // Две спиральные ветви из центра рамки
            if (t % 4 == 0) {
                const float angle = static_cast<float>(t) * 0.075f;
                for (const float shift : {0.0f, std::numbers::pi_v<float>}) {
                    addBullet(b, {(w - 1) / 2, (h - 1) / 2},
                              {std::cos(angle + shift) * 0.34f, std::sin(angle + shift) * 0.17f});
                }
            }
            break;

        case AttackKind::Lasers:
            if (t % 30 == 0) addLaser(b);
            break;

        case AttackKind::Finale:
            if (t % 45 == 0) addLaser(b);
            if (t % 7 == 0) addDrop(b, randomFloat(b, 0.2f, 0.3f), false);
            break;
    }
}

// Движение и попадания

void moveHeart(Battle& b, const Input& input) {
    const float maxX = static_cast<float>(b.box.w - 1);
    const float floor = static_cast<float>(b.box.h - 1);

    b.heart.x = std::clamp(b.heart.x + static_cast<float>(input.moveX) * HeartSpeedX / SubSteps, 0.0f, maxX);

    if (!b.blueSoul) {
        b.heart.y = std::clamp(b.heart.y + static_cast<float>(input.moveY) * HeartSpeedY / SubSteps, 0.0f, floor);
        return;
    }

    // Синяя душа: гравитация и прыжок. Отпустили "вверх" - прыжок обрывается
    if (b.grounded && input.moveY < 0) {
        b.fallSpeed = -JumpSpeed;
        b.grounded = false;
    }
    if (!b.grounded) {
        if (input.moveY >= 0 && b.fallSpeed < -0.1f) b.fallSpeed = -0.1f;
        b.fallSpeed += Gravity / SubSteps;
        b.heart.y = std::max(0.0f, b.heart.y + b.fallSpeed / SubSteps);
        if (b.heart.y >= floor) {
            b.heart.y = floor;
            b.fallSpeed = 0;
            b.grounded = true;
        }
    }
}

void moveBullet(Bullet& p) {
    p.pos.x += p.vel.x / SubSteps;
    p.pos.y += p.vel.y / SubSteps;
}

bool touches(const Bullet& p, Vec heart) {
    const bool sameColumn = std::abs(p.pos.x - heart.x) < 0.7f;
    return sameColumn && (p.tall || std::abs(p.pos.y - heart.y) < 0.6f);
}

bool insideLaser(const Laser& laser, Vec heart) {
    const long at = std::lround(laser.vertical ? heart.x : heart.y);
    return at >= laser.line && at < laser.line + laser.thickness;
}

void damage(Battle& b) {
    if (b.invuln > 0) return;
    b.hp = std::max(0, b.hp - b.bulletDamage());
    b.invuln = InvulnTicks;
}

void updateAttack(Battle& b, const Input& input) {
    if (b.invuln > 0) --b.invuln;

    spawn(b);

    for (int step = 0; step < SubSteps; ++step) {
        const Vec before = b.heart;
        moveHeart(b, input);
        const bool moving = before.x != b.heart.x || before.y != b.heart.y;

        for (Bullet& p : b.bullets) {
            moveBullet(p);
            if (p.waveAmp > 0) {
                p.pos.y = p.waveBase + p.waveAmp * std::sin(p.pos.x * 0.3f);
            }
            if (!touches(p, b.heart)) continue;

            const bool hurts = p.kind == BulletKind::Plain
                               || (p.kind == BulletKind::Blue && moving)
                               || (p.kind == BulletKind::Orange && !moving);
            if (hurts) damage(b);
        }
    }

    for (Laser& laser : b.lasers) {
        if (laser.warning > 0) {
            --laser.warning;
        } else {
            --laser.firing;
            if (insideLaser(laser, b.heart)) damage(b);
        }
    }

    for (Bullet& p : b.bullets) ++p.age;

    const float right = static_cast<float>(b.box.w) + 1;
    const float bottom = static_cast<float>(b.box.h) + 1;
    std::erase_if(b.bullets, [&](const Bullet& p) {
        return p.pos.x < -right || p.pos.x > 2 * right || p.pos.y < -2 || p.pos.y > bottom;
    });
    std::erase_if(b.lasers, [](const Laser& l) { return l.warning == 0 && l.firing <= 0; });

    if (b.hp <= 0) {
        b.bullets.clear();
        b.lasers.clear();
        enter(b, State::Dead);
    } else if (b.stateTicks >= b.attackLength) {
        openMenu(b);
    }
}

// Ход игрока

int step(int index, int delta, int count) {
    return (index + delta + count) % count;
}

void updateMenu(Battle& b, const Input& input) {
    if (input.left) b.menuIndex = step(b.menuIndex, -1, 3);
    if (input.right) b.menuIndex = step(b.menuIndex, 1, 3);
    if (!input.confirm) return;

    b.subIndex = 0;
    if (b.menuIndex == 0) {
        b.fightPos = 0;
        enter(b, State::Fight);
    } else if (b.menuIndex == 1) {
        if (b.acted) {
            showMessage(b, U"* Вы уже поговорили. Теперь FIGHT или MERCY.", State::Menu);
        } else {
            enter(b, State::ActMenu);
        }
    } else {
        enter(b, State::MercyMenu);
    }
}

void updateActMenu(Battle& b, const Input& input) {
    if (input.cancel) {
        enter(b, State::Menu);
        return;
    }
    // Четыре действия расположены в два столбца
    if (input.left || input.right) b.subIndex ^= 1;
    if (input.up || input.down) b.subIndex ^= 2;
    if (input.confirm) {
        b.acted = true;
        showMessage(b, actResponse(static_cast<Act>(b.subIndex), b.phase), State::Menu);
    }
}

void updateMercyMenu(Battle& b, const Input& input) {
    if (input.cancel) {
        enter(b, State::Menu);
        return;
    }
    if (input.up || input.down) b.subIndex ^= 1;
    if (!input.confirm) return;

    if (b.subIndex == 1) {
        startNextAttack(b);
    } else if (b.canSpare()) {
        b.speech = sparedPhrase();
        enter(b, State::Spared);
    } else {
        showMessage(b, U"* " + b.bossName + U" ещё не готов остановиться.", State::Attack);
    }
}

void finishFight(Battle& b, int hit) {
    b.bossHp = std::max(0, b.bossHp - hit);
    if (b.bossHp == 0) {
        b.speech = killedPhrase();
        enter(b, State::Killed);
        return;
    }
    b.speech.clear();
    showMessage(b,
                hit == 2   ? U"* Точно в цель! -2"
                : hit == 1 ? U"* Попадание! -1"
                           : U"* Промах.",
                State::Attack);
}

void updateFight(Battle& b, const Input& input) {
    if (input.confirm && b.stateTicks > 1) {
        finishFight(b, fightDamage(b.fightPos));
        return;
    }
    b.fightPos += FightSpeed;
    if (b.fightPos >= FightWidth) finishFight(b, 0);
}

}  // namespace

int fightDamage(float markerPos) {
    const int at = static_cast<int>(markerPos);
    if (at < FightMissEdge || at >= FightWidth - FightMissEdge) return 0;
    if (at >= FightCenterFirst && at <= FightCenterLast) return 2;
    return 1;
}

AttackKind attackFor(Phase phase, int number) {
    using enum AttackKind;
    static constexpr std::array Cheer{Drops, Walls, SideShots};
    static constexpr std::array Doubt{Waves, BlueSoul, Diagonals, ColorBars};
    static constexpr std::array Plea{Downpour, Spiral, Lasers, Finale};

    const auto n = static_cast<std::size_t>(number);
    switch (phase) {
        case Phase::Cheer: return Cheer[n % Cheer.size()];
        case Phase::Doubt: return Doubt[n % Doubt.size()];
        case Phase::Plea:  return Plea[n % Plea.size()];
    }
    return None;
}

void Battle::start(std::uint32_t seed) {
    rng.seed(seed);
    hp = PlayerMaxHp;
    bossHp = BossMaxHp;
    phase = Phase::Cheer;
    attackNumber = 0;
    message.clear();
    startNextAttack(*this);
}

void Battle::startAttack(AttackKind kind) {
    attack = kind;
    box = boxFor(kind);
    blueSoul = kind == AttackKind::BlueSoul;
    heart = {static_cast<float>(box.w / 2), static_cast<float>(box.h / 2)};
    if (blueSoul) {
        heart = {8, static_cast<float>(box.h - 1)};
    } else if (kind == AttackKind::Spiral) {
        heart.y = static_cast<float>(box.h - 1);  // подальше от центра спирали
    }
    fallSpeed = 0;
    grounded = true;
    invuln = 0;
    bullets.clear();
    lasers.clear();
    attackLength = randomInt(*this, AttackMinTicks, AttackMaxTicks);
    enter(*this, State::Attack);
}

void Battle::update(const Input& input) {
    ++stateTicks;
    switch (state) {
        case State::Attack:    updateAttack(*this, input); break;
        case State::Menu:      updateMenu(*this, input); break;
        case State::ActMenu:   updateActMenu(*this, input); break;
        case State::MercyMenu: updateMercyMenu(*this, input); break;
        case State::Fight:     updateFight(*this, input); break;
        case State::Message:
            if (input.confirm) {
                if (afterMessage == State::Attack) {
                    startNextAttack(*this);
                } else {
                    message = U"* " + bossName + (canSpare() ? U" больше не может." : U" ждёт.");
                    enter(*this, afterMessage);
                }
            }
            break;
        case State::Dead:
            // После анимации бой начинается заново
            if (input.confirm && stateTicks > DeathTicks) start(static_cast<std::uint32_t>(rng()));
            break;
        case State::Killed:
        case State::Spared:
            break;  // из концовки выходит интерфейс
    }
}
