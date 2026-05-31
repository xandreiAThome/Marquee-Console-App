#include "marquee_app.hpp"
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ncurses.h>
#include <string>
#include <thread>
#include <vector>

namespace marquee {
namespace {
constexpr int MIN_CONSOLE_WIDTH = 40;

constexpr int BUFFER_REGION_HEIGHT = 6;
constexpr int ASCII_REGION_HEIGHT = 16;

constexpr int MOVEMENT_SCALE = 100;
constexpr int MOVEMENT_SPEED_X = 10;
constexpr int MOVEMENT_SPEED_Y = 10;

constexpr int FRAME_DELAY_MS = 7;

constexpr const char *ASCII_ART_FILE = "asset/art.txt";

constexpr const char *TITLE = "--- Marquee Terminal ---";
constexpr const char *PROMPT = "Enter text: ";
constexpr const char *PREFIX = ">> ";

constexpr int TITLE_Y = 0;
constexpr int SEPARATOR_Y = 1;
constexpr int ASCII_START_Y = 2;
constexpr int BUFFER_SEPARATOR_Y = ASCII_START_Y + ASCII_REGION_HEIGHT;
constexpr int MIN_CONSOLE_HEIGHT =
    BUFFER_SEPARATOR_Y + BUFFER_REGION_HEIGHT + 1;

struct AppState {
  std::string currentBuffer;
  std::vector<std::string> submittedLines;
};

class NcursesSession {
public:
  NcursesSession() {
    initscr();
    noecho();
    cbreak();
    nodelay(stdscr, TRUE);
    keypad(stdscr, TRUE);
    curs_set(0);
    flushinp();
  }

  ~NcursesSession() { endwin(); }

  NcursesSession(const NcursesSession &) = delete;
  NcursesSession &operator=(const NcursesSession &) = delete;
};

std::vector<std::string> LoadAsciiArt(const std::filesystem::path &filePath) {
  std::vector<std::string> lines;
  std::ifstream file(filePath);
  std::string line;

  while (std::getline(file, line)) {
    lines.push_back(line);
  }

  // clang-format off
  if (lines.empty()) {
    lines = {"  /\\_/\\", 
             " ( o.o )", 
             "  > ^ <"};
  }
  // clang-format on

  return lines;
}

void DrawSeparator(int y, int consoleWidth) {
  for (int x = 0; x < consoleWidth; x++) {
    mvaddch(y, x, '=');
  }
}

void DrawWrappedText(int &lineIndex, int maxHeight, int consoleWidth,
                     const std::string &text) {
  if (text.empty()) {
    return;
  }

  size_t offset = 0;

  while (offset < text.size()) {
    if (lineIndex >= maxHeight) {
      return;
    }

    const size_t remaining = text.size() - offset;
    const size_t count = std::min(static_cast<size_t>(consoleWidth), remaining);

    mvaddnstr(lineIndex, 0, text.c_str() + offset, static_cast<int>(count));
    offset += count;
    ++lineIndex;
  }
}

void DrawFrame(int consoleWidth, const std::vector<std::string> &art, int artX,
               int artY, const std::vector<std::string> &submittedLines,
               const std::string &currentBuffer) {
  erase();

  mvaddnstr(TITLE_Y, 0, TITLE, consoleWidth);

  DrawSeparator(SEPARATOR_Y, consoleWidth);
  DrawSeparator(BUFFER_SEPARATOR_Y, consoleWidth);

  for (size_t row = 0; row < art.size(); ++row) {
    const int targetY = artY + static_cast<int>(row);

    if (targetY < ASCII_START_Y ||
        targetY >= ASCII_START_Y + ASCII_REGION_HEIGHT) {
      continue;
    }

    for (size_t col = 0; col < art[row].size(); col++) {
      const int targetX = artX + static_cast<int>(col);

      if (targetX < 0 || targetX >= consoleWidth) {
        continue;
      }

      mvaddch(targetY, targetX, art[row][col]);
    }
  }

  const int bufferStart = BUFFER_SEPARATOR_Y + 1;
  int lineIndex = bufferStart;

  DrawWrappedText(lineIndex, bufferStart + BUFFER_REGION_HEIGHT, consoleWidth,
                  std::string(PROMPT) + currentBuffer);

  const int maxSubmitted = BUFFER_REGION_HEIGHT;
  const int start =
      std::max(0, static_cast<int>(submittedLines.size()) - maxSubmitted);

  for (int i = static_cast<int>(submittedLines.size()) - 1; i >= start; i--) {
    DrawWrappedText(lineIndex, bufferStart + BUFFER_REGION_HEIGHT, consoleWidth,
                    std::string(PREFIX) + submittedLines[i]);
  }

  refresh();
}

void DrawResizeMessage(int consoleWidth, int consoleHeight) {
  erase();

  const std::string title = "Terminal too small";
  const std::string message =
      "Resize to at least " + std::to_string(MIN_CONSOLE_WIDTH) +
      " columns by " + std::to_string(MIN_CONSOLE_HEIGHT) + " rows.";
  const std::string sizeText = "Current size: " + std::to_string(consoleWidth) +
                               "x" + std::to_string(consoleHeight);

  const int titleX =
      std::max(0, (consoleWidth - static_cast<int>(title.size())) / 2);
  const int messageX =
      std::max(0, (consoleWidth - static_cast<int>(message.size())) / 2);
  const int sizeX =
      std::max(0, (consoleWidth - static_cast<int>(sizeText.size())) / 2);

  const int centerY = std::max(1, consoleHeight / 2);

  mvaddnstr(centerY - 1, titleX, title.c_str(), consoleWidth);
  mvaddnstr(centerY, messageX, message.c_str(), consoleWidth);
  mvaddnstr(centerY + 1, sizeX, sizeText.c_str(), consoleWidth);

  refresh();
}

} // namespace

int MarqueeApp::Run() {
  NcursesSession session;

  AppState state;
  const auto art = LoadAsciiArt(ASCII_ART_FILE);

  int artWidth = 0;
  const int artHeight = static_cast<int>(art.size());

  for (const auto &line : art) {
    artWidth = std::max(artWidth, static_cast<int>(line.size()));
  }

  int artX = 0;
  int artY = ASCII_START_Y;

  int artDirectionX = 1;
  int artDirectionY = 1;

  int movementAccumX = 0;
  int movementAccumY = 0;

  auto advanceAxis = [](int &position, int &accumulator, int direction,
                        int minPosition, int maxPosition, int speed) {
    accumulator += direction * speed;

    while (accumulator >= MOVEMENT_SCALE) {
      position += 1;
      accumulator -= MOVEMENT_SCALE;
    }

    while (accumulator <= -MOVEMENT_SCALE) {
      position -= 1;
      accumulator += MOVEMENT_SCALE;
    }

    position = std::clamp(position, minPosition, maxPosition);
  };

  while (true) {
    int consoleWidth;
    int consoleHeight;

    getmaxyx(stdscr, consoleHeight, consoleWidth);

    if (consoleWidth < MIN_CONSOLE_WIDTH ||
        consoleHeight < MIN_CONSOLE_HEIGHT) {
      DrawResizeMessage(consoleWidth, consoleHeight);
      std::this_thread::sleep_for(std::chrono::milliseconds(FRAME_DELAY_MS));
      continue;
    }

    const int minArtY = ASCII_START_Y;
    const int maxArtY =
        std::max(minArtY, ASCII_REGION_HEIGHT - artHeight + ASCII_START_Y);

    const int minArtX = 0;
    const int maxArtX = std::max(minArtX, consoleWidth - artWidth);

    advanceAxis(artX, movementAccumX, artDirectionX, minArtX, maxArtX,
                MOVEMENT_SPEED_X);
    advanceAxis(artY, movementAccumY, artDirectionY, minArtY, maxArtY,
                MOVEMENT_SPEED_Y);

    artX = std::clamp(artX, minArtX, maxArtX);
    artY = std::clamp(artY, minArtY, maxArtY);

    if (artX <= minArtX) {
      artX = minArtX;
      artDirectionX = 1;
    } else if (artX >= maxArtX) {
      artX = maxArtX;
      artDirectionX = -1;
    }

    if (artY <= minArtY) {
      artY = minArtY;
      artDirectionY = 1;
    } else if (artY >= maxArtY) {
      artY = maxArtY;
      artDirectionY = -1;
    }

    DrawFrame(consoleWidth, art, artX, artY, state.submittedLines,
              state.currentBuffer);

    const int ch = getch();

    if (ch == '\n') {
      state.submittedLines.push_back(state.currentBuffer);
      state.currentBuffer.clear();
    } else if (ch == KEY_BACKSPACE || ch == 127 || ch == 8) {
      if (!state.currentBuffer.empty()) {
        state.currentBuffer.pop_back();
      }
    } else if (ch >= 32 && ch <= 126) {
      state.currentBuffer.push_back(static_cast<char>(ch));
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(FRAME_DELAY_MS));
  }

  return 0;
}

} // namespace marquee