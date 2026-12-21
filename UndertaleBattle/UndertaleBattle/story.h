// Модуль 2: Сюжет (фазы босса, реплики, разговоры и концовки)
#pragma once
#include <string>
#include <string_view>

// Фаза босса зависит только от его здоровья
enum class Phase {
    Cheer,  // 8-6 HP: болельщик
    Doubt,  // 5-3 HP: обида
    Plea,   // 2-1 HP: страх исчезнуть
};

// Действия из меню ACT
enum class Act { Check, Talk, Encourage, Joke };

inline constexpr int PhraseCount = 6;  // реплик в каждой фазе
inline constexpr int ActCount = 4;

[[nodiscard]] Phase phaseFor(int bossHp);

// Реплика босса во время атаки. Номер идёт по кругу, вместо {ИМЯ} подставляется имя игрока
[[nodiscard]] std::u32string bossPhrase(Phase phase, int index, std::u32string_view playerName);

[[nodiscard]] std::u32string_view actTitle(Act act);

// Что появляется на экране после выбора действия ACT
[[nodiscard]] std::u32string actResponse(Act act, Phase phase);

// Реплика уставшего босса
[[nodiscard]] std::u32string_view tiredPhrase();

// Последние слова босса и текст после них
[[nodiscard]] std::u32string_view killedPhrase();
[[nodiscard]] std::u32string_view killedEpilogue();
[[nodiscard]] std::u32string_view sparedPhrase();

[[nodiscard]] std::u32string defeatText(std::u32string_view playerName);

// Заглавные буквы для латиницы и кириллицы
[[nodiscard]] std::u32string toUpper(std::u32string_view text);
