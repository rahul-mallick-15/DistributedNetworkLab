#include "ui/terminal.hpp"

#include <iostream>
#include <sstream>
#include <string_view>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <conio.h>
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#else
#include <termios.h>
#include <unistd.h>
#endif

namespace netlab {
namespace {

constexpr std::string_view kEnterAlternateScreen = "\x1b[?1049h";
constexpr std::string_view kLeaveAlternateScreen = "\x1b[?1049l";
constexpr std::string_view kHideCursor = "\x1b[?25l";
constexpr std::string_view kShowCursor = "\x1b[?25h";
constexpr std::string_view kResetColors = "\x1b[0m";
constexpr std::string_view kCursorHome = "\x1b[H";
constexpr std::string_view kClearRestOfLine = "\x1b[K";
constexpr std::string_view kClearRestOfScreen = "\x1b[J";

}  // namespace

#ifdef _WIN32

// Windows: turn on ANSI escape code support. _kbhit()/_getch() read keys without echo.
struct Terminal::PlatformState {
    PlatformState() {
        GetConsoleMode(output, &originalMode);
        SetConsoleMode(output, originalMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
    ~PlatformState() { SetConsoleMode(output, originalMode); }

    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD originalMode = 0;
};

std::optional<char> Terminal::pollKey() {
    if (_kbhit() == 0) return std::nullopt;
    const int key = _getch();
    if (key == 0 || key == 0xE0) {  // arrow and function keys arrive as two codes: skip both
        _getch();
        return std::nullopt;
    }
    return static_cast<char>(key);
}

#else

// POSIX: switch off line buffering and echo, and make read() return immediately.
struct Terminal::PlatformState {
    PlatformState() {
        tcgetattr(STDIN_FILENO, &originalSettings);
        termios raw = originalSettings;
        raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);
        raw.c_cc[VMIN] = 0;   // read() may return without any input...
        raw.c_cc[VTIME] = 0;  // ...and without waiting for it
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    }
    ~PlatformState() { tcsetattr(STDIN_FILENO, TCSANOW, &originalSettings); }

    termios originalSettings{};
};

std::optional<char> Terminal::pollKey() {
    char key = 0;
    if (read(STDIN_FILENO, &key, 1) == 1) return key;
    return std::nullopt;
}

#endif

Terminal::Terminal() : platform_(std::make_unique<PlatformState>()) {
    std::cout << kEnterAlternateScreen << kHideCursor << std::flush;
}

Terminal::~Terminal() {
    std::cout << kResetColors << kShowCursor << kLeaveAlternateScreen << std::flush;
}  // platform_ restores the original console mode when it is destroyed, right after this

void Terminal::draw(const std::string& frame) {
    // Overwrite the previous frame in place; clearing the screen first would make it flicker.
    // There is no newline after the last line, so the terminal never scrolls.
    std::string output(kCursorHome);
    std::istringstream lines(frame);
    std::string line;
    for (bool first = true; std::getline(lines, line); first = false) {
        if (!first) output += '\n';
        output += line;
        output += kClearRestOfLine;
    }
    output += kClearRestOfScreen;
    std::cout << output << std::flush;
}

}  // namespace netlab
