#pragma once
// Host simulator glue shared by the simulated HAL and the HTTP front end.

#include <cstdint>
#include <string>
#include <vector>

namespace sim {

// ---- screen -----------------------------------------------------------------
// Publish what the panel shows now. `gray` holds one byte per panel pixel
// (0 = black, 255 = white), panel-native orientation.
// `quarterTurns` = clockwise turns that make the image upright for the reader
// (from the renderer orientation).
void publishFrame(const std::vector<uint8_t>& gray, uint16_t width, uint16_t height, const char* reason,
                  int quarterTurns);
uint64_t frameSeq();
// Encode the current panel image as PNG, optionally rotated by 90° steps.
// quarterTurns < 0 uses the firmware orientation.
std::string currentFramePng(int quarterTurns);
// Block until no frame has been published for `quietMs` (or `maxMs` passed).
void waitForQuiet(unsigned quietMs, unsigned maxMs);
// Block until frameSeq() > seq or timeout. Returns the current seq.
uint64_t waitForFrameAfter(uint64_t seq, unsigned timeoutMs);

// ---- input ------------------------------------------------------------------
enum class Key : uint8_t { Back = 0, Confirm = 1, Left = 2, Right = 3, Up = 4, Down = 5, Power = 6, Home = 7 };
struct InputEvent {
  enum class Type : uint8_t { KeyDown, KeyUp, TouchDown, TouchMove, TouchUp } type;
  Key key = Key::Back;
  int x = 0;  // panel-native pixels
  int y = 0;
  uint64_t atMs = 0;  // millis() when the event becomes due
};
void pushInput(const InputEvent& ev);
// Pops the next due event (atMs <= now). Returns false if none is due.
bool popDueInput(uint64_t nowMs, InputEvent& out);
bool hasPendingInput();
// Parse and enqueue a text command script (see sim/README.md). Returns an error
// message, or empty on success.
std::string runInputScript(const std::string& script);

// ---- process ----------------------------------------------------------------
void startHttpServer(int port);
std::string sdRoot();
bool wokeFromSleep();
// Re-exec the simulator binary (esp_restart / wake from deep sleep).
[[noreturn]] void restartProcess(bool wakeFromSleep);
// Deep sleep: keep serving the last frame until Power is pressed, then wake.
[[noreturn]] void deepSleepUntilPower();

}  // namespace sim
