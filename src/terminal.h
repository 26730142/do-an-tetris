#pragma once

#ifndef _WIN32
#include <termios.h>
#endif

class Terminal {
public:
    Terminal() = default;
    Terminal(const Terminal&) = delete;
    Terminal& operator=(const Terminal&) = delete;

    bool enable();
    ~Terminal();

private:
#ifdef _WIN32
    unsigned int originalOutputCodePage = 0;
#else
    termios original{};
    bool active = false;
#endif
};

#ifdef _WIN32
#include <cstdlib>
#include <conio.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

inline bool Terminal::enable() {
    originalOutputCodePage = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
    return true;
}

inline Terminal::~Terminal() {
    if (originalOutputCodePage != 0) SetConsoleOutputCP(originalOutputCodePage);
}

inline int readKey() {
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
#include <iostream>
#include <poll.h>
#include <unistd.h>

inline bool Terminal::enable() {
    if (tcgetattr(STDIN_FILENO, &original) == -1) return false;
    termios mode = original;
    mode.c_lflag &= ~(ICANON | ECHO);
    active = tcsetattr(STDIN_FILENO, TCSANOW, &mode) == 0;
    return active;
}

inline Terminal::~Terminal() {
    if (active) tcsetattr(STDIN_FILENO, TCSANOW, &original);
}

inline int readKey() {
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

inline void clearScreen() {
#ifdef _WIN32
    std::system("cls");
#else
    std::cout << "\033[H\033[J";
#endif
}
