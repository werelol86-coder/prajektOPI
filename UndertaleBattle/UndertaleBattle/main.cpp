// Точка входа: крутит главный цикл игры с постоянной частотой кадров
#include <chrono>
#include <iostream>
#include <random>
#include <thread>

#include "ui.h"

int main() {
    Console console;
    if (!console.ready()) {
        std::cerr << "Нужна консоль Windows 10 или новее.\n";
        return 1;
    }

    App app;
    app.seed = std::random_device{}();
    Canvas canvas;

    using Clock = std::chrono::steady_clock;
    constexpr auto Frame = std::chrono::microseconds{1'000'000 / TickRate};
    auto next = Clock::now();

    while (app.screen != Screen::Quit) {
        app.update(console.poll());
        app.draw(canvas);
        console.present(canvas);

        next += Frame;
        if (Clock::now() > next + 5 * Frame) next = Clock::now();  // не догонять после паузы
        std::this_thread::sleep_until(next);
    }
    return 0;
}
