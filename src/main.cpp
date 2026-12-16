#include "cards.h"
#include "config.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <map>
#include <thread>
#include <utility>

#ifdef _WIN32
#include <conio.h>
#define NOMINMAX
#include <windows.h>

int readKey() {
    if (!_kbhit()) return -1;
    int key = _getch();
    if (key != 0 && key != 224) return key;
    switch (_getch()) {
        case 75: return 'a';
        case 77: return 'd';
        case 80: return 'x';
        case 72: return 'w';
        default: return -1;
    }
}
#else
#include <poll.h>
#include <termios.h>
#include <unistd.h>

class TerminalInput {
public:
    bool enable() {
        if (tcgetattr(STDIN_FILENO, &original) == -1) return false;
        termios mode = original;
        mode.c_lflag &= ~(ICANON | ECHO);
        active = tcsetattr(STDIN_FILENO, TCSANOW, &mode) == 0;
        return active;
    }

    ~TerminalInput() {
        if (active) tcsetattr(STDIN_FILENO, TCSANOW, &original);
    }

private:
    termios original{};
    bool active = false;
};

int readKey() {
    static int escapeBytes = 0;
    pollfd input{STDIN_FILENO, POLLIN, 0};
    unsigned char key;
    if (poll(&input, 1, 0) <= 0 || read(STDIN_FILENO, &key, 1) != 1) return -1;

    if (key == 27) {
        escapeBytes = 1;
        return -1;
    }
    if (escapeBytes == 1) {
        escapeBytes = (key == '[' || key == 'O') ? 2 : 0;
        if (escapeBytes == 2) return -1;
    }
    if (escapeBytes == 2) {
        escapeBytes = 0;
        switch (key) {
            case 'D': return 'a';
            case 'C': return 'd';
            case 'B': return 'x';
            case 'A': return 'w';
            default: return -1;
        }
    }
    return key;
}
#endif

using namespace std;
#define H 20
#define W 15
char board[H][W] = {};

int x, y, b, rotation = 0;
EffectManager effects;
std::mt19937 cardRng(std::random_device{}());
std::vector<Card> offer;
int pendingOffers = 0;
int rightWall = W - 1;
int nextB; // khối sẽ xuất hiện sau khối hiện tại
bool fromHold = false;
bool paused = false; // đang tạm dừng (phím p)
bool gameOver = false; // khối mới không còn chỗ xuất hiện
const char blocks[][4][4] = {
        {{' ',' ',' ',' '}, {'I','I','I','I'}, {' ',' ',' ',' '}, {' ',' ',' ',' '}},
        {{' ',' ',' ',' '}, {' ','O','O',' '}, {' ','O','O',' '}, {' ',' ',' ',' '}},
        {{' ',' ',' ',' '}, {' ','T',' ',' '}, {'T','T','T',' '}, {' ',' ',' ',' '}},
        {{' ',' ',' ',' '}, {' ','S','S',' '}, {'S','S',' ',' '}, {' ',' ',' ',' '}},
        {{' ',' ',' ',' '}, {'Z','Z',' ',' '}, {' ','Z','Z',' '}, {' ',' ',' ',' '}},
        {{' ',' ',' ',' '}, {'J',' ',' ',' '}, {'J','J','J',' '}, {' ',' ',' ',' '}},
        {{' ',' ',' ',' '}, {' ',' ','L',' '}, {'L','L','L',' '}, {' ',' ',' ',' '}}
};

static_assert(GameConfig::rowsPerOffer > 0, "rowsPerOffer must be positive");
static_assert(GameConfig::pieceTypes > 0 &&
              GameConfig::pieceTypes <= sizeof(blocks) / sizeof(blocks[0]),
              "pieceTypes must be between 1 and the catalog size");

char pieceLabel(int piece) {
    for (const auto& row : blocks[piece]) {
        for (char cell : row) {
            if (cell != ' ') return cell;
        }
    }
    return '?';
}

int rotationIndex(int row, int column, int turns) {
    for (int turn = 0; turn < turns; ++turn) {
        int nextRow = column;
        column = 3 - row;
        row = nextRow;
    }
    return row * 4 + column;
}

bool canMove(int dx, int dy, int turns){
    for (int i = 0; i < 4; i++ )
        for (int j = 0; j < 4; j++ )
            if (blocks[b][i][j] != ' ') {
                int index = rotationIndex(i, j, turns);
                int xt = x + index % 4 + dx;
                int yt = y + index / 4 + dy;
                if (xt < 1 || xt >= rightWall || yt < 1 || yt >= H - 1) return false;
                if (board[yt][xt] != ' ') return false;
            }
    return true;
}

bool tryRotate() {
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

void block2Board(){
    for (int i = 0; i < 4; i++ )
        for (int j = 0; j < 4; j++ )
            if (blocks[b][i][j] != ' ') {
                int index = rotationIndex(i, j, rotation);
                board[y + index / 4][x + index % 4] = blocks[b][i][j];
            }
}
// Xáo mỗi loại khối được bật một lần trong túi.
int bag[GameConfig::pieceTypes];
int bagIndex = GameConfig::pieceTypes;
int drawFromBag() {
    if (bagIndex == GameConfig::pieceTypes) {
        for (int i = 0; i < GameConfig::pieceTypes; ++i) bag[i] = i;
        for (int i = GameConfig::pieceTypes - 1; i > 0; --i) {
            swap(bag[i], bag[rand() % (i + 1)]);
        }
        bagIndex = 0;
    }
    return bag[bagIndex++];
}

const int firstRow = 1;
const int bottomRow = H - 2;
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
string message;

enum Synergy { GoldRush, Bulldozer, Intuition, Meditation, Versatile, AllIn, SynergyCount };
const char* synergyNames[] = {"Con sot vang", "May ui", "Truc giac", "Thien dinh",
                              "Tay da nang", "All in"};
unsigned discoveries = 0;
unsigned achievements = 0;
long long highScore = 0;
long long lifetimeRows = 0;
vector<long long> scoreHistory;
const char* savePath = "local-state.json";

bool readJsonChar(istream& input, char expected) {
    return (input >> ws).get() == expected;
}

bool readScoreHistory(istream& input, vector<long long>& history) {
    if (!readJsonChar(input, '[')) return false;
    if ((input >> ws).peek() != ']') {
        do {
            long long points;
            if (!(input >> points) || points < 0) return false;
            history.push_back(points);
            if ((input >> ws).peek() != ',') break;
            input.get();
        } while (true);
    }
    return readJsonChar(input, ']');
}

void loadProgress() {
    ifstream input(savePath);
    if (!readJsonChar(input, '{')) return;

    map<string, long long> values;
    vector<long long> history;
    bool hasScoreHistory = false;
    while (true) {
        string key;
        if (!readJsonChar(input, '"') || !getline(input, key, '"') ||
            !readJsonChar(input, ':')) return;

        if (key == "scoreHistory") {
            if (hasScoreHistory || !readScoreHistory(input, history)) return;
            hasScoreHistory = true;
        } else {
            long long value;
            if (!(input >> value) || value < 0 || !values.emplace(key, value).second) return;
        }
        if ((input >> ws).peek() != ',') break;
        input.get();
    }

    if (!readJsonChar(input, '}') || (input >> ws).peek() != char_traits<char>::eof() ||
        !values.count("highScore") || !values.count("lifetimeRows") ||
        !values.count("discoveries") || !values.count("achievements")) return;

    scoreHistory = std::move(history);
    highScore = values.at("highScore");
    lifetimeRows = values.at("lifetimeRows");
    discoveries = static_cast<unsigned>(values.at("discoveries") & ((1u << SynergyCount) - 1));
    achievements = static_cast<unsigned>(values.at("achievements") & 3u);
}

void saveProgress() {
#ifdef _WIN32
    const auto processId = GetCurrentProcessId();
#else
    const auto processId = getpid();
#endif
    const string tempPath = string(savePath) + "." + to_string(processId) + ".tmp";
    ofstream output(tempPath);
    output << "{\n"
           << "  \"highScore\": " << highScore << ",\n"
           << "  \"lifetimeRows\": " << lifetimeRows << ",\n"
           << "  \"discoveries\": " << discoveries << ",\n"
           << "  \"achievements\": " << achievements << ",\n"
           << "  \"scoreHistory\": [";
    for (size_t i = 0; i < scoreHistory.size(); ++i) {
        if (i != 0) output << ", ";
        output << scoreHistory[i];
    }
    output << "]\n}\n";
    output.close();

    if (output) {
#ifdef _WIN32
        if (MoveFileExA(tempPath.c_str(), savePath, MOVEFILE_REPLACE_EXISTING)) return;
#else
        if (std::rename(tempPath.c_str(), savePath) == 0) return;
#endif
    }
    std::remove(tempPath.c_str());
}

void notify(const string& text) {
    if (messageMs > 0) message += " | " + text;
    else message = text;
    messageMs = 3500;
}

void discover(Synergy synergy) {
    const unsigned bit = 1u << synergy;
    if (discoveries & bit) return;
    discoveries |= bit;
    notify(string("Synergy: ") + synergyNames[synergy]);
    if (discoveries == (1u << SynergyCount) - 1) {
        notify("Achievement: Discover all 6 synergies");
    }
    saveProgress();
}

void achieve(unsigned bit, const char* name) {
    if (achievements & bit) return;
    achievements |= bit;
    notify(string("Achievement: ") + name);
    saveProgress();
}

void addScore(int points) {
    score += points;
    if (score > highScore) {
        highScore = score;
        saveProgress();
    }
}

void initBoard() {
    for (int row = 0; row < H; ++row) {
        for (int col = 0; col < W; ++col) {
            board[row][col] = row == 0 || row == H - 1 || col == 0 || col >= rightWall
                ? '#' : ' ';
        }
    }
}

void placePiece(int piece) {
    x = (rightWall + 1 - 4) / 2;
    y = firstRow;
    b = piece;
    rotation = 0;
    activePiece = canMove(0, 0, rotation);
    gameOver = !activePiece;
}

void spawnBlock() {
    placePiece(nextB);
    nextB = drawFromBag();
    holdUsed = false;
    fromHold = false;
}

bool holdPiece() {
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

void newGame() {
    effects = EffectManager{};
    offer.clear();
    pendingOffers = 0;
    rightWall = W - 1;
    held = -1;
    rerollUsed = false;
    ghostMs = messageMs = greedMs = naturalRows = 0;
    level = 1;
    score = 0;
    previousBest = highScore;
    paused = false;
    initBoard();
    nextB = drawFromBag();
    spawnBlock();
}

void deleteRow(int row) {
    for (int target = row; target > firstRow; --target) {
        copy(board[target - 1] + 1, board[target - 1] + rightWall, board[target] + 1);
    }
    fill(board[firstRow] + 1, board[firstRow] + rightWall, ' ');
}

int clearFullRows() {
    int cleared = 0;
    for (int row = bottomRow; row >= firstRow;) {
        if (find(board[row] + 1, board[row] + rightWall, ' ') == board[row] + rightWall) {
            deleteRow(row);
            ++cleared;
        } else {
            --row;
        }
    }
    return cleared;
}

void clearGreedRow() {
    for (int row = bottomRow; row >= firstRow; --row) {
        if (any_of(board[row] + 1, board[row] + rightWall, [](char cell) { return cell != ' '; })) {
            deleteRow(row);
            return;
        }
    }
}

void addGarbage(int count) {
    std::uniform_int_distribution<int> hole(1, rightWall - 1);
    for (int i = 0; i < count; ++i) {
        if (any_of(board[firstRow] + 1, board[firstRow] + rightWall,
                   [](char cell) { return cell != ' '; })) gameOver = true;
        for (int row = firstRow; row < bottomRow; ++row) {
            copy(board[row + 1] + 1, board[row + 1] + rightWall, board[row] + 1);
        }
        fill(board[bottomRow] + 1, board[bottomRow] + rightWall, '+');
        board[bottomRow][hole(cardRng)] = ' ';
    }
}

void lockPiece() {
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
        lifetimeRows += cleared;
        pendingOffers = naturalRows / GameConfig::rowsPerOffer - before;
        level += pendingOffers;
        saveProgress();
        if (pendingOffers > 0) {
            offer = effects.offer(level, cardRng);
            return;
        }
    }
    spawnBlock();
}

void checkSynergies(Card picked) {
    if (effects.active(Greed) && effects.active(DoubleScore)) discover(GoldRush);
    if (picked == Cleanup && effects.active(Greed)) discover(Bulldozer);
    if (effects.active(UnlimitedHold) && effects.active(Blind)) discover(Intuition);
    if (effects.active(Breathe) && effects.active(Blind)) discover(Meditation);
    if (effects.active(Reverse) && effects.active(UnlimitedHold)) discover(Versatile);
    if (picked == Gamble && effects.active(DoubleScore)) discover(AllIn);
}

void pickCard(Card card) {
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

void draw() {
#ifdef _WIN32
    system("cls");
#else
    cout << "\033[H\033[J";
#endif
    char display[H][W];
    for (int row = 0; row < H; ++row) copy(board[row], board[row] + W, display[row]);
    if (activePiece) {
        int distance = 0;
        if (!effects.active(Blind) || ghostMs > 0) {
            while (canMove(0, distance + 1, rotation)) ++distance;
        }
        for (int i = 0; i < 4; ++i) {
            for (int j = 0; j < 4; ++j) {
                if (blocks[b][i][j] == ' ') continue;
                const int index = rotationIndex(i, j, rotation);
                const int col = x + index % 4;
                const int row = y + index / 4;
                display[row + distance][col] = '.';
            }
        }
        for (int i = 0; i < 4; ++i) {
            for (int j = 0; j < 4; ++j) {
                if (blocks[b][i][j] == ' ') continue;
                const int index = rotationIndex(i, j, rotation);
                display[y + index / 4][x + index % 4] = blocks[b][i][j];
            }
        }
    }

    constexpr int leaderboardSize = 10;
    long long topScores[leaderboardSize];
    int rankedCount = 0;
    if (gameOver) {
        rankedCount = static_cast<int>(
            partial_sort_copy(scoreHistory.begin(), scoreHistory.end(),
                              topScores, topScores + leaderboardSize,
                              [](long long a, long long b) { return a > b; }) - topScores);
    }

    for (int row = 0; row < H; ++row) {
        cout.write(display[row], rightWall + 1);
        if (gameOver && row >= 4 && row < 5 + leaderboardSize) {
            const int rankIndex = row - 5;
            if (row == 4) cout << "   Bảng xếp hạng (Top " << leaderboardSize << ')';
            else if (rankIndex < rankedCount) {
                cout << "   " << rankIndex + 1 << ". " << topScores[rankIndex] << " điểm";
            }
            cout << '\n';
            continue;
        }
        if (row == 0) cout << "   Score " << score << " | Best " << highScore;
        if (row == 1 && previousBest > 0 && score <= previousBest) {
            cout << "   " << previousBest - score + 1 << " points to beat your record";
        }
        if (row == 2) {
            cout << "   Level " << level << " | Lines " << naturalRows;
            if (!offer.empty()) {
                cout << " | Đang chọn thẻ";
            } else {
                cout << " | Tiến độ nhận thẻ: " << naturalRows % GameConfig::rowsPerOffer
                     << '/' << GameConfig::rowsPerOffer << " hàng";
            }
        }
        if (row == 3) cout << "   Lifetime lines " << lifetimeRows;
        if (row == 4) cout << "   Next: " << (effects.active(DoubleScore) ? "hidden" : "");
        if (row >= 5 && row <= 8 && !effects.active(DoubleScore)) {
            cout << "   ";
            cout.write(blocks[nextB][row - 5], 4);
        }
        if (row == 10) {
            cout << "   Hold: " << (held < 0 ? '-' : pieceLabel(held));
            if (holdUsed && !effects.active(UnlimitedHold)) cout << " (used)";
        }
        if (row == 12) cout << "   a/d Move   w Rotate   x Drop";
        if (row == 13) cout << "   Space Hard drop   c Hold";
        if (row == 14) cout << "   p Pause   q Quit";
        if (row == 16 && paused) cout << "   *** PAUSED ***";
        if (row == 16 && gameOver) cout << "   *** GAME OVER ***";
        if (row == 17 && gameOver) cout << "   r: play again   q: quit";
        cout << '\n';
    }
    if (!offer.empty()) {
        const char* tiers[] = {"Thường", "Hiếm", "Sử thi", "Dự phòng"};
        cout << "Chọn thẻ (1-3) | 0 Bỏ qua";
        if (!rerollUsed) cout << " | r Rút lại";
        cout << '\n';
        for (size_t i = 0; i < offer.size(); ++i) {
            cout << i + 1 << ". ";
            if (offer[i] == Skip) {
                cout << "Bỏ qua\n";
                continue;
            }
            const auto& info = cards[offer[i]];
            cout << '[' << tiers[info.tier] << "] " << info.name << " (";
            if (info.seconds == 0) cout << "Tức thì";
            else if (info.seconds < 0) cout << "Cả ván";
            else cout << info.seconds << " giây";
            cout << ") - " << info.effect << '\n';
        }
    }
    for (int i = Greed; i <= Steady; ++i) {
        const int remaining = effects.timeLeft(static_cast<Card>(i));
        if (remaining == 0) continue;
        cout << "  " << cards[i].name << " (";
        if (remaining < 0) cout << "Cả ván";
        else cout << (remaining + 999) / 1000 << " giây";
        cout << ')';
    }
    cout << '\n';
    if (messageMs > 0) cout << message << '\n';
    cout << flush;
}

int fallInterval() {
    const int base = max(80, 500 - (level - 1) * 45);
    return base * 100 / effects.speedPercent();
}

int main() {
#ifdef _WIN32
    const UINT originalOutputCodePage = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
#else
    TerminalInput terminal;
    if (!terminal.enable()) {
        cerr << "Run the game in a terminal.\n";
        return 1;
    }
#endif
    using Clock = std::chrono::steady_clock;
    using Milliseconds = std::chrono::milliseconds;
    srand(time(nullptr));
    loadProgress();
    newGame();
    draw();

    auto last = Clock::now();
    auto lastDraw = last;
    int fallMs = 0;
    while (true) {
        const auto now = Clock::now();
        const int elapsed = static_cast<int>(std::chrono::duration_cast<Milliseconds>(now - last).count());
        last = now;
        const int key = readKey();
        if (key == 'q' || key == 'Q') break;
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
            ghostMs = max(0, ghostMs - elapsed);
            messageMs = max(0, messageMs - elapsed);
            if (level < 5) greedMs = 0;
            else if (effects.active(Greed) && !(achievements & 2u)) {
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
            if (now - lastDraw >= Milliseconds(200)) redraw = true;
        }
        if (gameOver && !wasGameOver) {
            scoreHistory.push_back(score);
            saveProgress();
            redraw = true;
        }
        if (redraw) {
            draw();
            lastDraw = Clock::now();
        }
        std::this_thread::sleep_for(Milliseconds(10));
    }
#ifdef _WIN32
    if (originalOutputCodePage != 0) SetConsoleOutputCP(originalOutputCodePage);
#endif
    return 0;
}
