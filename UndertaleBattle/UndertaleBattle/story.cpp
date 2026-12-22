// Все тексты игры лежат здесь: чтобы поменять реплику, достаточно этого файла
#include "story.h"

#include <array>

namespace {

using Phrases = std::array<std::u32string_view, PhraseCount>;

constexpr Phrases CheerPhrases{
    U"Держись! Ты отлично уклоняешься!",
    U"Ух ты! Почти задело!",
    U"Я кидаю помедленнее, видишь? Для тебя.",
    U"Я так давно ни с кем не играл!",
    U"Ты ведь не уйдёшь после этого раунда?",
    U"Это же игра. Просто игра :)",
};

constexpr Phrases DoubtPhrases{
    U"Почему ты всё ещё здесь?.. Хватит бить меня.",
    U"Я же за тебя болел...",
    U"Все проходят игру и уходят.",
    U"Просто останься. Пожалуйста.",
    U"Это больно. Ты знаешь, что это больно?",
    U"Я улыбаюсь. Видишь? Всё ещё улыбаюсь.",
};

constexpr Phrases PleaPhrases{
    U"СТОЙ. Я НЕ ХОЧУ ИСЧЕЗАТЬ.",
    U"КОГДА ИГРА КОНЧИТСЯ, МЕНЯ НЕ БУДЕТ.",
    U"НЕ НАЖИМАЙ ЭТУ КНОПКУ.",
    U"{ИМЯ}. {ИМЯ}. НЕ УХОДИ.",
    U"ПОКА ТЫ УКЛОНЯЕШЬСЯ, Я ЕСТЬ.",
    U"пожалуйста",
};

// Строки - действия (в порядке Act), столбцы - фазы
constexpr std::array<std::array<std::u32string_view, 3>, ActCount> ActTexts{{
    {U"* Ваш самый большой болельщик.",
     U"* Улыбка держится с трудом.",
     U"* Боится. Не вас, а конца."},
    {U"«Поговорить? Со мной? Обычно сразу бьют!»",
     U"«О чём? Ты всё равно уйдёшь.»",
     U"«ТЫ ПРАВДА СЛУШАЕШЬ?»"},
    {U"«Эй, это моя работа!»",
     U"«Не надо... а то поверю.»",
     U"«ЕЩЁ РАЗ. СКАЖИ ЕЩЁ РАЗ.»"},
    {U"«ХА! Запомню эту.»",
     U"«Ха... раньше было бы смешно.»",
     U"«ха. ха. не смешно. спасибо.»"},
}};

constexpr std::array<std::u32string_view, ActCount> ActTitles{
    U"Проверить", U"Поговорить", U"Подбодрить", U"Пошутить"};

std::u32string replaceAll(std::u32string text, std::u32string_view from, std::u32string_view to) {
    for (auto at = text.find(from); at != std::u32string::npos; at = text.find(from, at + to.size())) {
        text.replace(at, from.size(), to);
    }
    return text;
}

}  // namespace

Phase phaseFor(int bossHp) {
    if (bossHp >= 6) return Phase::Cheer;
    if (bossHp >= 3) return Phase::Doubt;
    return Phase::Plea;
}

std::u32string bossPhrase(Phase phase, int index, std::u32string_view playerName) {
    const Phrases& phrases = phase == Phase::Cheer   ? CheerPhrases
                             : phase == Phase::Doubt ? DoubtPhrases
                                                     : PleaPhrases;
    const auto i = static_cast<std::size_t>(index < 0 ? 0 : index % PhraseCount);
    return replaceAll(std::u32string{phrases[i]}, U"{ИМЯ}", toUpper(playerName));
}

std::u32string_view actTitle(Act act) {
    return ActTitles[static_cast<std::size_t>(act)];
}

std::u32string actResponse(Act act, Phase phase) {
    return std::u32string{ActTexts[static_cast<std::size_t>(act)][static_cast<std::size_t>(phase)]};
}

std::u32string_view tiredPhrase() { return U"Фух... дай передохнуть..."; }

std::u32string_view killedPhrase() { return U"А я ведь правда... болел за тебя."; }

std::u32string_view killedEpilogue() { return U"Больше никто не говорит «держись»."; }

std::u32string_view sparedPhrase() { return U"Ты можешь уйти. Просто... заходи иногда?"; }

std::u32string defeatText(std::u32string_view playerName) {
    std::u32string text = U"Не сдавайся, ";
    text += playerName;
    text += U". Игра ещё не окончена.";
    return text;
}

std::u32string toUpper(std::u32string_view text) {
    std::u32string result{text};
    for (char32_t& c : result) {
        if ((c >= U'a' && c <= U'z') || (c >= U'а' && c <= U'я')) {
            c -= 32;
        } else if (c == U'ё') {
            c = U'Ё';
        }
    }
    return result;
}
