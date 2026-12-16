#pragma once

#include "game.h"
#include "terminal.h"

#include <algorithm>
#include <cstddef>
#include <iostream>

inline void Game::draw() const {
    clearScreen();
    char display[H][W];
    for (int row = 0; row < H; ++row) std::copy(board[row], board[row] + W, display[row]);
    if (activePiece) {
        int distance = 0;
        if (!effects.active(Blind) || ghostMs > 0) {
            while (canMove(0, distance + 1, rotation)) ++distance;
        }
        for (int i = 0; i < 4; ++i) {
            for (int j = 0; j < 4; ++j) {
                if (blocks()[b][i][j] == ' ') continue;
                const int index = rotationIndex(i, j, rotation);
                const int col = x + index % 4;
                const int row = y + index / 4;
                display[row + distance][col] = '.';
            }
        }
        for (int i = 0; i < 4; ++i) {
            for (int j = 0; j < 4; ++j) {
                if (blocks()[b][i][j] == ' ') continue;
                const int index = rotationIndex(i, j, rotation);
                display[y + index / 4][x + index % 4] = blocks()[b][i][j];
            }
        }
    }

    constexpr int leaderboardSize = 10;
    long long topScores[leaderboardSize];
    int rankedCount = 0;
    if (gameOver) {
        rankedCount = static_cast<int>(
            std::partial_sort_copy(progress.scoreHistory.begin(), progress.scoreHistory.end(),
                              topScores, topScores + leaderboardSize,
                              [](long long a, long long b) { return a > b; }) - topScores);
    }

    for (int row = 0; row < H; ++row) {
        std::cout.write(display[row], rightWall + 1);
        if (gameOver && row >= 4 && row < 5 + leaderboardSize) {
            const int rankIndex = row - 5;
            if (row == 4) std::cout << "   Bảng xếp hạng (Top " << leaderboardSize << ')';
            else if (rankIndex < rankedCount) {
                std::cout << "   " << rankIndex + 1 << ". " << topScores[rankIndex] << " điểm";
            }
            std::cout << '\n';
            continue;
        }
        if (row == 0) std::cout << "   Score " << score << " | Best " << progress.highScore;
        if (row == 1 && previousBest > 0 && score <= previousBest) {
            std::cout << "   " << previousBest - score + 1 << " points to beat your record";
        }
        if (row == 2) {
            std::cout << "   Level " << level << " | Lines " << naturalRows;
            if (!offer.empty()) {
                std::cout << " | Đang chọn thẻ";
            } else {
                std::cout << " | Tiến độ nhận thẻ: " << naturalRows % GameConfig::rowsPerOffer
                     << '/' << GameConfig::rowsPerOffer << " hàng";
            }
        }
        if (row == 3) std::cout << "   Lifetime lines " << progress.lifetimeRows;
        if (row == 4) std::cout << "   Next: " << (effects.active(DoubleScore) ? "hidden" : "");
        if (row >= 5 && row <= 8 && !effects.active(DoubleScore)) {
            std::cout << "   ";
            std::cout.write(blocks()[nextB][row - 5], 4);
        }
        if (row == 10) {
            std::cout << "   Hold: " << (held < 0 ? '-' : pieceLabel(held));
            if (holdUsed && !effects.active(UnlimitedHold)) std::cout << " (used)";
        }
        if (row == 12) std::cout << "   a/d Move   w Rotate   x Drop";
        if (row == 13) std::cout << "   Space Hard drop   c Hold";
        if (row == 14) std::cout << "   p Pause   q Quit";
        if (row == 16 && paused) std::cout << "   *** PAUSED ***";
        if (row == 16 && gameOver) std::cout << "   *** GAME OVER ***";
        if (row == 17 && gameOver) std::cout << "   r: play again   q: quit";
        std::cout << '\n';
    }
    if (!offer.empty()) {
        const char* tiers[] = {"Thường", "Hiếm", "Sử thi", "Dự phòng"};
        std::cout << "Chọn thẻ (1-3) | 0 Bỏ qua";
        if (!rerollUsed) std::cout << " | r Rút lại";
        std::cout << '\n';
        for (std::size_t i = 0; i < offer.size(); ++i) {
            std::cout << i + 1 << ". ";
            if (offer[i] == Skip) {
                std::cout << "Bỏ qua\n";
                continue;
            }
            const auto& info = cardInfo(offer[i]);
            std::cout << '[' << tiers[info.tier] << "] " << info.name << " (";
            if (info.seconds == 0) std::cout << "Tức thì";
            else if (info.seconds < 0) std::cout << "Cả ván";
            else std::cout << info.seconds << " giây";
            std::cout << ") - " << info.effect << '\n';
        }
    }
    for (int i = Greed; i <= Steady; ++i) {
        const int remaining = effects.timeLeft(static_cast<Card>(i));
        if (remaining == 0) continue;
        std::cout << "  " << cardInfo(static_cast<Card>(i)).name << " (";
        if (remaining < 0) std::cout << "Cả ván";
        else std::cout << (remaining + 999) / 1000 << " giây";
        std::cout << ')';
    }
    std::cout << '\n';
    if (messageMs > 0) std::cout << message << '\n';
    std::cout << std::flush;
}
