#pragma once

#include <memory>
#include <optional>
#include <string>

namespace netlab {

// Puts the console into "dashboard mode" for as long as the object lives (RAII):
//   - key presses arrive immediately and are not echoed, and pollKey() never blocks
//   - ANSI escape codes (colours, cursor movement) work, including on Windows
//   - drawing happens on the terminal's alternate screen, so the user's scrollback is kept
// The destructor restores everything, even when leaving through an exception.
//
// This is the only platform-specific code in the project (Windows console API / POSIX termios).
class Terminal {
public:
    Terminal();
    ~Terminal();

    Terminal(const Terminal&) = delete;
    Terminal& operator=(const Terminal&) = delete;

    std::optional<char> pollKey();        // the next key pressed, if any
    void draw(const std::string& frame);  // replaces what is on screen

private:
    struct PlatformState;  // pimpl: each platform defines it in terminal.cpp
    std::unique_ptr<PlatformState> platform_;
};

}  // namespace netlab
