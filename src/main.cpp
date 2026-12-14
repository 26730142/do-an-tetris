#include <chrono>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <thread>
#include <utility>

#ifdef _WIN32
#include <conio.h>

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
int nextB; // khối sẽ xuất hiện sau khối hiện tại
bool paused = false; // đang tạm dừng (phím p)
bool gameOver = false; // khối mới không còn chỗ xuất hiện
char blocks[7][4][4] = {
        {{' ',' ',' ',' '}, {'I','I','I','I'}, {' ',' ',' ',' '}, {' ',' ',' ',' '}},
        {{' ',' ',' ',' '}, {' ','O','O',' '}, {' ','O','O',' '}, {' ',' ',' ',' '}},
        {{' ',' ',' ',' '}, {' ','T',' ',' '}, {'T','T','T',' '}, {' ',' ',' ',' '}},
        {{' ',' ',' ',' '}, {' ','S','S',' '}, {'S','S',' ',' '}, {' ',' ',' ',' '}},
        {{' ',' ',' ',' '}, {'Z','Z',' ',' '}, {' ','Z','Z',' '}, {' ',' ',' ',' '}},
        {{' ',' ',' ',' '}, {'J',' ',' ',' '}, {'J','J','J',' '}, {' ',' ',' ',' '}},
        {{' ',' ',' ',' '}, {' ',' ','L',' '}, {'L','L','L',' '}, {' ',' ',' ',' '}}
};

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
                if (xt < 1 || xt >= W - 1 || yt < 1 || yt >= H - 1) return false;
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
void boardDelBlock(){
    for (int i = 0; i < 4; i++ )
        for (int j = 0; j < 4; j++ )
            if (blocks[b][i][j] != ' ') {
                int index = rotationIndex(i, j, rotation);
                board[y + index / 4][x + index % 4] = ' ';
            }
}
void initBoard(){
    for (int i = 0 ; i < H ; i++)
        for (int j = 0 ; j < W ; j++)
            if (i == 0 || i == H-1 || j ==0 || j == W-1) board[i][j] = '#';
            else board[i][j] = ' ';
}
const int CONTROL_LINES = 8;
const char* controls[CONTROL_LINES] = {
    "Controls:",
    "a / Left   move left",
    "d / Right  move right",
    "w / Up     rotate",
    "x / Down   soft drop",
    "Space      hard drop",
    "p          pause / resume",
    "q          quit",
};
void draw(){
#ifdef _WIN32
    system("cls");
#else
    cout << "\033[H\033[J";
#endif

    for (int i = 0 ; i < H ; i++, cout<<'\n') {
        for (int j = 0 ; j < W ; j++) cout<<board[i][j];
        // Khung "Next" bên phải bàn chơi: dòng 1 là tiêu đề, dòng 2-5 là khối 4x4
        if (i == 1) cout << "   Next:";
        if (i >= 2 && i <= 5) {
            cout << "   ";
            for (int j = 0; j < 4; j++) cout << blocks[nextB][i - 2][j];
        }
        // Dòng 7: trạng thái ván chơi
        if (i == 7 && paused) cout << "   *** PAUSED ***";
        if (i == 7 && gameOver) cout << "   *** GAME OVER ***";
        if (i == 8 && gameOver) cout << "   r: play again   q: quit";
        // Bảng hướng dẫn phím ở dòng 10-16, để người chơi không cần mở README
        if (i >= 10 && i < 10 + CONTROL_LINES) cout << "   " << controls[i - 10];
    }
    cout << flush;
}

// "Túi 7 khối": xáo trộn đủ 7 loại khối rồi lấy lần lượt, hết túi thì xáo túi mới.
// Nhờ vậy không có loại khối nào bị chờ quá lâu hoặc lặp lại quá nhiều lần liên tiếp.
int bag[7];
int bagIndex = 7; // = 7 nghĩa là túi đã hết, lần lấy tiếp theo sẽ xáo túi mới
int drawFromBag() {
    if (bagIndex == 7) {
        for (int i = 0; i < 7; i++) bag[i] = i;
        for (int i = 6; i > 0; i--) swap(bag[i], bag[rand() % (i + 1)]); // xáo Fisher-Yates
        bagIndex = 0;
    }
    return bag[bagIndex++];
}

// Vị trí xuất hiện: khung 4x4 của khối nằm giữa bảng theo chiều ngang, sát mép trên
const int SPAWN_X = (W - 4) / 2;
const int SPAWN_Y = 1;

// Lấy khối "Next" làm khối hiện tại ở vị trí xuất phát, rồi lấy khối Next mới từ túi
void spawnBlock() {
    x = SPAWN_X; y = SPAWN_Y; b = nextB; rotation = 0;
    nextB = drawFromBag();
}
// Bắt đầu ván mới: xoá bảng, sinh khối đầu tiên và khối Next
void newGame() {
    initBoard();
    nextB = drawFromBag();
    spawnBlock();
    block2Board();
    paused = false;
    gameOver = false;
}
void removeLine(){
    int i,j;
    for (i = H-2 ; i > 0 ; i-- ){
        for (j = 0 ; j < W ; j++)
            if (board[i][j] == ' ') break;
        if (j == W){
            for (int ii = i ; ii > 0 ; ii--)
                for (int jj = 0; jj < W; jj++)
                    board[ii][jj] = board[ii-1][jj];
            i++;
            draw();
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
    }
}

int main()
{
#ifndef _WIN32
    TerminalInput terminal;
    if (!terminal.enable()) {
        cerr << "Run the game in a terminal.\n";
        return 1;
    }
#endif
    using Clock = std::chrono::steady_clock;
    const std::chrono::milliseconds fallInterval(500);
    srand(time(0));
    newGame();
    draw();

    auto nextFall = Clock::now() + fallInterval;
    while (true) {
        int key = readKey();
        if (key == 'q' || key == 'Q') break;

        // Hết ván: chỉ chờ người chơi bấm r để chơi lại (hoặc q để thoát)
        if (gameOver) {
            if (key == 'r' || key == 'R') {
                newGame();
                nextFall = Clock::now() + fallInterval;
                draw();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        if (key == 'p' || key == 'P') {
            paused = !paused;
            // Tiếp tục chơi thì khối chờ trọn một nhịp rồi mới rơi, không bị rơi ngay lập tức
            nextFall = Clock::now() + fallInterval;
            draw();
        }
        if (paused) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        const bool fall = Clock::now() >= nextFall;
        int dx = 0;
        if (key == 'a' || key == 'A') dx = -1;
        if (key == 'd' || key == 'D') dx = 1;
        const bool lower = key == 'x' || key == 'X';
        const bool rotateKey = key == 'w' || key == 'W';
        const bool hardDrop = key == ' ';

        if (fall || dx || lower || rotateKey || hardDrop) {
            boardDelBlock();
            if (rotateKey) tryRotate();
            if (dx && canMove(dx, 0, rotation)) x += dx;
            if (hardDrop) {
                while (canMove(0, 1, rotation)) y++;
                block2Board();
                removeLine();
                spawnBlock();
                if (!canMove(0, 0, rotation)) gameOver = true;
            } else if ((fall || lower) && canMove(0, 1, rotation)) {
                y++;
            } else if (fall) {
                block2Board();
                removeLine();
                spawnBlock();
                if (!canMove(0, 0, rotation)) gameOver = true;
            }
            if (fall || hardDrop) nextFall = Clock::now() + fallInterval;
            block2Board();
            draw();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return 0;
}
