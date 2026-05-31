# Marquee

Marquee is a small ncurses-based terminal app that animates ASCII art above a simple text input area. The art moves around the screen while you type and submit lines in the lower panel.

## Requirements

- C++20 compiler
- CMake 3.21 or newer
- ncurses development package

## Build

Using the provided Linux preset:

```bash
cmake --preset linux-debug
cmake --build --preset linux-debug
```

## Run

From the build directory:

```bash
./build/linux-debug/marquee
```

The build copies the `asset/` directory next to the executable, so the ASCII art file is available at runtime.

## Project Layout

- `src/main.cpp` - thin entry point
- `src/marquee_app.cpp` - app logic, drawing, and input loop
- `include/marquee_app.hpp` - app interface
- `asset/art.txt` - ASCII art used by the animation