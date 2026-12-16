#include "render.h"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <thread>

int main() {
    Terminal terminal;
    if (!terminal.enable()) {
        std::cerr << "Run the game in a terminal.\n";
        return 1;
    }

    using Clock = std::chrono::steady_clock;
    using Milliseconds = std::chrono::milliseconds;
    std::srand(std::time(nullptr));

    Game game;
    game.start();
    game.draw();

    auto last = Clock::now();
    auto lastDraw = last;
    while (true) {
        const auto now = Clock::now();
        const int elapsed = static_cast<int>(
            std::chrono::duration_cast<Milliseconds>(now - last).count());
        last = now;
        const int key = readKey();
        if (key == 'q' || key == 'Q') break;
        if (game.update(key, elapsed, now - lastDraw >= Milliseconds(200))) {
            game.draw();
            lastDraw = Clock::now();
        }
        std::this_thread::sleep_for(Milliseconds(10));
    }
    return 0;
}
