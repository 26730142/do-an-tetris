#pragma once

#include "cards.h"
#include "config.h"
#include "progress.h"

#include <algorithm>
#include <cstdlib>
#include <random>
#include <string>
#include <utility>
#include <vector>

class Game {
public:
    void start();
    bool update(int key, int elapsed, bool refreshDue);
    void draw() const;

private:
    static constexpr int H = 20;
    static constexpr int W = 15;
    static constexpr int firstRow = 1;
    static constexpr int bottomRow = H - 2;
    static const char (&blocks())[7][4][4];

    static char pieceLabel(int piece);
    static int rotationIndex(int row, int column, int turns);
    bool canMove(int dx, int dy, int turns) const;
    bool tryRotate();
    void block2Board();
    int drawFromBag();
    void notify(const std::string& text);
    void discover(Synergy synergy);
    void achieve(unsigned bit, const char* name);
    void addScore(int points);
    void initBoard();
    void placePiece(int piece);
    void spawnBlock();
    bool holdPiece();
    void newGame();
    void deleteRow(int row);
    int clearFullRows();
    void clearGreedRow();
    void addGarbage(int count);
    void lockPiece();
    void checkSynergies(Card picked);
    void pickCard(Card card);
    int fallInterval() const;

    char board[H][W] = {};

    int x = 0, y = 0, b = 0, rotation = 0;
    EffectManager effects;
    std::mt19937 cardRng{std::random_device{}()};
    std::vector<Card> offer;
    int pendingOffers = 0;
    int rightWall = W - 1;
    int nextB = 0; // khối sẽ xuất hiện sau khối hiện tại
    bool fromHold = false;
    bool paused = false; // đang tạm dừng (phím p)
    bool gameOver = false; // khối mới không còn chỗ xuất hiện
    int bag[GameConfig::pieceTypes];
    int bagIndex = GameConfig::pieceTypes;
    int held = -1;
    bool holdUsed = false;
    bool rerollUsed = false;
    int ghostMs = 0;
    int messageMs = 0;
    int greedMs = 0;
    int naturalRows = 0;
    int level = 1;
    long long score = 0;
    long long previousBest = 0;
    bool activePiece = false;
    std::string message;

    int fallMs = 0;
    Progress progress;
};

inline const char (&Game::blocks())[7][4][4] {
    static const char catalog[7][4][4] = {
            {{' ',' ',' ',' '}, {'I','I','I','I'}, {' ',' ',' ',' '}, {' ',' ',' ',' '}},
            {{' ',' ',' ',' '}, {' ','O','O',' '}, {' ','O','O',' '}, {' ',' ',' ',' '}},
            {{' ',' ',' ',' '}, {' ','T',' ',' '}, {'T','T','T',' '}, {' ',' ',' ',' '}},
            {{' ',' ',' ',' '}, {' ','S','S',' '}, {'S','S',' ',' '}, {' ',' ',' ',' '}},
            {{' ',' ',' ',' '}, {'Z','Z',' ',' '}, {' ','Z','Z',' '}, {' ',' ',' ',' '}},
            {{' ',' ',' ',' '}, {'J',' ',' ',' '}, {'J','J','J',' '}, {' ',' ',' ',' '}},
            {{' ',' ',' ',' '}, {' ',' ','L',' '}, {'L','L','L',' '}, {' ',' ',' ',' '}}
    };
    return catalog;
}

static_assert(GameConfig::rowsPerOffer > 0, "rowsPerOffer must be positive");

inline char Game::pieceLabel(int piece) {
    for (const auto& row : blocks()[piece]) {
        for (char cell : row) {
            if (cell != ' ') return cell;
        }
    }
    return '?';
}

inline int Game::rotationIndex(int row, int column, int turns) {
    for (int turn = 0; turn < turns; ++turn) {
        int nextRow = column;
        column = 3 - row;
        row = nextRow;
    }
    return row * 4 + column;
}

inline bool Game::canMove(int dx, int dy, int turns) const {
    for (int i = 0; i < 4; i++ )
        for (int j = 0; j < 4; j++ )
            if (blocks()[b][i][j] != ' ') {
                int index = rotationIndex(i, j, turns);
                int xt = x + index % 4 + dx;
                int yt = y + index / 4 + dy;
                if (xt < 1 || xt >= rightWall || yt < 1 || yt >= H - 1) return false;
                if (board[yt][xt] != ' ') return false;
            }
    return true;
}

inline bool Game::tryRotate() {
    const int nextRotation = (rotation + 1) % 4;
    const int horizontalKicks[] = {0, -1, 1, -2, 2};
    for (int kick : horizontalKicks) {
        if (canMove(kick, 0, nextRotation)) {
            x += kick;
            rotation = nextRotation;
            return true;
        }
    }
    if (effects.active(Reverse)) {
        const int lift = effects.active(UnlimitedHold) && fromHold ? 2 : 1;
        for (int rise = 1; rise <= lift; ++rise) {
            if (canMove(0, -rise, nextRotation)) {
                y -= rise;
                rotation = nextRotation;
                return true;
            }
        }
    }
    return false;
}

inline void Game::block2Board() {
    for (int i = 0; i < 4; i++ )
        for (int j = 0; j < 4; j++ )
            if (blocks()[b][i][j] != ' ') {
                int index = rotationIndex(i, j, rotation);
                board[y + index / 4][x + index % 4] = blocks()[b][i][j];
            }
}

// Xáo mỗi loại khối được bật một lần trong túi.
inline int Game::drawFromBag() {
    static_assert(GameConfig::pieceTypes > 0 &&
                  GameConfig::pieceTypes <= sizeof(blocks()) / sizeof(blocks()[0]),
                  "pieceTypes must be between 1 and the catalog size");
    if (bagIndex == GameConfig::pieceTypes) {
        for (int i = 0; i < GameConfig::pieceTypes; ++i) bag[i] = i;
        for (int i = GameConfig::pieceTypes - 1; i > 0; --i) {
            std::swap(bag[i], bag[std::rand() % (i + 1)]);
        }
        bagIndex = 0;
    }
    return bag[bagIndex++];
}

inline void Game::notify(const std::string& text) {
    if (messageMs > 0) message += " | " + text;
    else message = text;
    messageMs = 3500;
}

inline void Game::discover(Synergy synergy) {
    static const char* const synergyNames[] = {
        "Con sot vang", "May ui", "Truc giac", "Thien dinh", "Tay da nang", "All in"
    };
    const unsigned bit = 1u << synergy;
    if (progress.discoveries & bit) return;
    progress.discoveries |= bit;
    notify(std::string("Synergy: ") + synergyNames[synergy]);
    if (progress.discoveries == (1u << SynergyCount) - 1) {
        notify("Achievement: Discover all 6 synergies");
    }
    progress.save();
}

inline void Game::achieve(unsigned bit, const char* name) {
    if (progress.achievements & bit) return;
    progress.achievements |= bit;
    notify(std::string("Achievement: ") + name);
    progress.save();
}

inline void Game::addScore(int points) {
    score += points;
    if (score > progress.highScore) {
        progress.highScore = score;
        progress.save();
    }
}

inline void Game::initBoard() {
    for (int row = 0; row < H; ++row) {
        for (int col = 0; col < W; ++col) {
            board[row][col] = row == 0 || row == H - 1 || col == 0 || col >= rightWall
                ? '#' : ' ';
        }
    }
}

inline void Game::placePiece(int piece) {
    x = (rightWall + 1 - 4) / 2;
    y = firstRow;
    b = piece;
    rotation = 0;
    activePiece = canMove(0, 0, rotation);
    gameOver = !activePiece;
}

inline void Game::spawnBlock() {
    placePiece(nextB);
    nextB = drawFromBag();
    holdUsed = false;
    fromHold = false;
}

inline bool Game::holdPiece() {
    if (holdUsed && !effects.active(UnlimitedHold)) return false;
    const int oldPiece = b;
    if (held == -1) spawnBlock();
    else placePiece(held);
    held = oldPiece;
    holdUsed = true;
    fromHold = true;
    if (effects.active(UnlimitedHold) && effects.active(Blind)) ghostMs = 1000;
    return true;
}

inline void Game::newGame() {
    effects = EffectManager{};
    offer.clear();
    pendingOffers = 0;
    rightWall = W - 1;
    held = -1;
    rerollUsed = false;
    ghostMs = messageMs = greedMs = naturalRows = 0;
    level = 1;
    score = 0;
    previousBest = progress.highScore;
    paused = false;
    initBoard();
    nextB = drawFromBag();
    spawnBlock();
}

inline void Game::deleteRow(int row) {
    for (int target = row; target > firstRow; --target) {
        std::copy(board[target - 1] + 1, board[target - 1] + rightWall, board[target] + 1);
    }
    std::fill(board[firstRow] + 1, board[firstRow] + rightWall, ' ');
}

inline int Game::clearFullRows() {
    int cleared = 0;
    for (int row = bottomRow; row >= firstRow;) {
        if (std::find(board[row] + 1, board[row] + rightWall, ' ') == board[row] + rightWall) {
            deleteRow(row);
            ++cleared;
        } else {
            --row;
        }
    }
    return cleared;
}

inline void Game::clearGreedRow() {
    for (int row = bottomRow; row >= firstRow; --row) {
        if (std::any_of(board[row] + 1, board[row] + rightWall, [](char cell) { return cell != ' '; })) {
            deleteRow(row);
            return;
        }
    }
}

inline void Game::addGarbage(int count) {
    std::uniform_int_distribution<int> hole(1, rightWall - 1);
    for (int i = 0; i < count; ++i) {
        if (std::any_of(board[firstRow] + 1, board[firstRow] + rightWall,
                   [](char cell) { return cell != ' '; })) gameOver = true;
        for (int row = firstRow; row < bottomRow; ++row) {
            std::copy(board[row + 1] + 1, board[row + 1] + rightWall, board[row] + 1);
        }
        std::fill(board[bottomRow] + 1, board[bottomRow] + rightWall, '+');
        board[bottomRow][hole(cardRng)] = ' ';
    }
}

inline void Game::lockPiece() {
    block2Board();
    activePiece = false;
    const int cleared = clearFullRows();
    if (cleared > 0) {
        const int before = naturalRows / GameConfig::rowsPerOffer;
        const int base[] = {0, 100, 300, 500, 800};
        addScore(base[cleared] * level * effects.scorePercent() / 100);
        if (effects.active(Greed)) {
            clearGreedRow();
            if (cleared >= 3 && effects.active(DoubleScore)) addScore(200);
        }
        if (cleared == 4 && effects.active(Blind)) achieve(1u, "Tetris while blind");
        naturalRows += cleared;
        progress.lifetimeRows += cleared;
        pendingOffers = naturalRows / GameConfig::rowsPerOffer - before;
        level += pendingOffers;
        progress.save();
        if (pendingOffers > 0) {
            offer = effects.offer(level, cardRng);
            return;
        }
    }
    spawnBlock();
}

inline void Game::checkSynergies(Card picked) {
    if (effects.active(Greed) && effects.active(DoubleScore)) discover(GoldRush);
    if (picked == Cleanup && effects.active(Greed)) discover(Bulldozer);
    if (effects.active(UnlimitedHold) && effects.active(Blind)) discover(Intuition);
    if (effects.active(Breathe) && effects.active(Blind)) discover(Meditation);
    if (effects.active(Reverse) && effects.active(UnlimitedHold)) discover(Versatile);
    if (picked == Gamble && effects.active(DoubleScore)) discover(AllIn);
}

inline void Game::pickCard(Card card) {
    offer.clear();
    if (card != Skip) {
        effects.pick(card);
        checkSynergies(card);
        switch (card) {
            case UnlimitedHold:
                --rightWall;
                for (int row = firstRow; row <= bottomRow; ++row) board[row][rightWall] = '#';
                break;
            case Cleanup: {
                const bool bulldozer = effects.active(Greed);
                for (int i = 0; i < (bulldozer ? 4 : 3); ++i) deleteRow(bottomRow);
                addGarbage(bulldozer ? 1 : 2);
                break;
            }
            case Gamble:
                addScore(effects.active(DoubleScore) ? 1000 : 500);
                --level;
                break;
            case Rest:
                addScore(100);
                break;
            default:
                break;
        }
    }
    if (gameOver) {
        pendingOffers = 0;
        return;
    }
    if (--pendingOffers > 0) offer = effects.offer(level, cardRng);
    else spawnBlock();
}

inline int Game::fallInterval() const {
    const int base = std::max(80, 500 - (level - 1) * 45);
    return base * 100 / effects.speedPercent();
}

inline void Game::start() {
    progress.load();
    newGame();
}

inline bool Game::update(int key, int elapsed, bool refreshDue) {
    bool redraw = false;
    const bool wasGameOver = gameOver;

    if (gameOver) {
        if (key == 'r' || key == 'R') {
            newGame();
            fallMs = 0;
            redraw = true;
        }
    } else if (!offer.empty()) {
        if (key >= '1' && key <= '3') {
            pickCard(offer[key - '1']);
            redraw = true;
        } else if (key == '0') {
            pickCard(Skip);
            redraw = true;
        } else if ((key == 'r' || key == 'R') && !rerollUsed) {
            rerollUsed = true;
            offer = effects.offer(level, cardRng);
            redraw = true;
        }
    } else if (key == 'p' || key == 'P') {
        paused = !paused;
        fallMs = 0;
        redraw = true;
    } else if (!paused) {
        redraw = effects.tick(elapsed);
        ghostMs = std::max(0, ghostMs - elapsed);
        messageMs = std::max(0, messageMs - elapsed);
        if (level < 5) greedMs = 0;
        else if (effects.active(Greed) && !(progress.achievements & 2u)) {
            greedMs += elapsed;
            if (greedMs >= 60000) {
                achieve(2u, "Giữ thẻ Tham lam trong 60 giây từ cấp 5 trở lên");
            }
        }
        fallMs += elapsed;
        const bool fall = fallMs >= fallInterval();
        int dx = 0;
        if (key == 'a' || key == 'A') dx = -1;
        if (key == 'd' || key == 'D') dx = 1;
        if (effects.active(Reverse)) dx = -dx;
        const bool lower = key == 'x' || key == 'X';
        const bool rotateKey = key == 'w' || key == 'W';
        if ((key == 'c' || key == 'C') && holdPiece()) redraw = true;
        if (activePiece && (fall || dx || lower || rotateKey || key == ' ')) {
            if (rotateKey) tryRotate();
            if (dx && canMove(dx, 0, rotation)) x += dx;
            if (key == ' ') {
                while (canMove(0, 1, rotation)) ++y;
                lockPiece();
            } else if ((fall || lower) && canMove(0, 1, rotation)) {
                ++y;
            } else if (fall) {
                lockPiece();
            }
            if (fall || key == ' ') fallMs = 0;
            redraw = true;
        }
        if (refreshDue) redraw = true;
    }
    if (gameOver && !wasGameOver) {
        progress.scoreHistory.push_back(score);
        progress.save();
        redraw = true;
    }
    return redraw;
}
