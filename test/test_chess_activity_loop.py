"""Exercise the production Chess loop with contended-render and storage stubs."""

from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "src/activities/chess/ChessActivity.cpp").read_text()
loop = "void ChessActivity::loop()" + source.split("void ChessActivity::loop()", 1)[1].split(
    "void ChessActivity::render(", 1
)[0]
harness = r"""
#include <cassert>
#include <memory>
int lockDepth = 0, locks = 0, busyWaits = 0;
bool panelBusy = false;
struct RenderLock {
  RenderLock() { ++locks; ++lockDepth; if (panelBusy) ++busyWaits; }
  ~RenderLock() { --lockDepth; }
};
struct MappedInputManager {
  enum class Button { Back, NavNext, NavPrevious, Confirm };
  bool back = false, next = false, previous = false, confirm = false, down = false, up = false;
  bool wasReleased(Button button) const {
    switch (button) {
      case Button::Back: return back;
      case Button::NavNext: return next;
      case Button::NavPrevious: return previous;
      case Button::Confirm: return confirm;
    }
    return false;
  }
  bool wasScreenTouchDown(int&, int&) const { return down; }
  bool wasScreenTouchReleased() const { return up; }
};
struct Popup {
  bool active = true;
  bool isActive() const { return active; }
  template<class Fn> void handleInput(MappedInputManager&, Fn update) {
    assert(lockDepth == 1); update();
  }
};
struct Manager { int home = 0; void goHome() { ++home; } } activityManager;
struct ChessActivity {
  enum Action { Board = 1, New, Undo };
  enum class Prompt { None, Mode };
  struct Game { bool engine = false; bool engineToMove() const { return engine; } } game;
  struct App { void clearTapFlash() {} } app;
  struct Touch {
    struct Event { int action = Board; } event;
    struct Snap { int touchX = 0, touchY = 0; } snap;
    bool active = false;
    explicit operator bool() const { return active; }
  } touch;
  MappedInputManager mappedInput;
  std::unique_ptr<Popup> popup;
  Prompt nextPrompt = Prompt::None;
  int selected = -1, cursor = -1, saves = 0, taps = 0, undos = 0, engines = 0, prompts = 0;
  bool ready = true;
  bool routingReady() const { return ready; }
  Touch routeTouch(const MappedInputManager&) { assert(lockDepth == 1); return touch; }
  void requestUpdate() {}
  void saveGame() { assert(lockDepth == 0); ++saves; }
  void runEngine() { assert(lockDepth == 0); ++engines; }
  void openPrompt(Prompt) { assert(lockDepth == 1); ++prompts; }
  void tapSquare(int) { assert(lockDepth == 1); ++taps; }
  void undoMove() { assert(lockDepth == 1); ++undos; }
  int squareAt(int, int) const { return 12; }
  void stepCursor(int direction) { assert(lockDepth == 1); cursor += direction; }
  void confirmCursor() { assert(lockDepth == 1); }
  void loop();
};
""" + loop + r"""
int main() {
  panelBusy = true;
  ChessActivity idle;
  for (int i = 0; i < 100; ++i) idle.loop();
  assert(locks == 0 && busyWaits == 0); // idle polling stays live throughout refresh
  ChessActivity move;
  move.mappedInput.up = true;
  move.touch.active = true;
  move.loop();
  assert(move.taps == 1 && move.saves == 1 && busyWaits == 1);
  assert(lockDepth == 0); // captured input waits safely; SD work does not hold rendering
  panelBusy = false;
  ChessActivity undo;
  undo.touch.active = true;
  undo.touch.event.action = ChessActivity::Undo;
  undo.mappedInput.up = true;
  undo.loop();
  assert(undo.undos == 1 && undo.saves == 1);
  ChessActivity popup;
  popup.popup = std::make_unique<Popup>();
  popup.loop();
  assert(popup.saves == 1);
  ChessActivity engine;
  engine.game.engine = true;
  engine.loop();
  assert(engine.engines == 1 && engine.saves == 1);
  ChessActivity back;
  back.selected = 12;
  back.cursor = 28;
  back.mappedInput.back = true;
  back.loop();
  assert(back.selected == -1 && back.cursor == -1 && lockDepth == 0);
  back.loop();
  assert(activityManager.home == 1);
}
"""
with tempfile.TemporaryDirectory() as directory:
    cpp = Path(directory) / "chess_loop.cpp"
    exe = Path(directory) / "chess_loop"
    cpp.write_text(harness)
    subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", str(cpp), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print("Chess input and render/storage ownership checks passed")

def production_method(start, end):
    return start + source.split(start, 1)[1].split(end, 1)[0]

undo_policy = production_method("uint8_t ChessActivity::undoPlies()", "void ChessActivity::undoMove()")
undo_move = production_method("void ChessActivity::undoMove()", "void ChessActivity::tryMove(")
save_game = production_method("void ChessActivity::saveGame(", "void ChessActivity::openPrompt(")
state_harness = r"""
#include <array>
#include <atomic>
#include <cassert>
#include <ChessGame.h>
using namespace chess;
#define LOG_ERR(...) ((void)0)
constexpr const char* SAVE_PATH = "chess.bin";
constexpr const char* SAVE_TMP = "chess.tmp";
struct HalFile {
  size_t write(const uint8_t*, size_t size) { return size; }
  void flush() {}
  bool close() { return true; }
};
struct StorageStub {
  bool working = false;
  int attempts = 0;
  bool ensureDirectoryExists(const char*) { ++attempts; return working; }
  bool openFileForWrite(const char*, const char*, HalFile&) { return working; }
  bool replaceFile(const char*, const char*) { return working; }
} Storage;
struct ChessActivity {
  ChessGame game;
  std::array<uint8_t, ChessGame::SAVE_BYTES> record{};
  int selected = 12, cursor = 28, promotionTo = 56;
  bool dirty = false, savePending = false;
  std::atomic<bool> saveFailed{false};
  void markDirty() { dirty = savePending = true; }
  uint8_t undoPlies() const;
  void undoMove();
  void saveGame(bool force = false);
};
""" + undo_policy + undo_move + save_game + r"""
constexpr int square(char file, char rank) { return (rank - '1') * 8 + file - 'a'; }
Move move(const char* from, const char* to) {
  return makeMove(square(from[0], from[1]), square(to[0], to[1]));
}
int main() {
  ChessActivity normal;
  normal.game.start(ChessGame::Mode::OnePlayer, 0);
  std::array<uint8_t, ChessGame::SAVE_BYTES> initial{}, restored{}, beforeMate{};
  normal.game.encode(initial);
  assert(normal.game.play(move("e2", "e4")));
  assert(normal.game.play(move("e7", "e5")));
  assert(normal.undoPlies() == 2);
  normal.undoMove();
  normal.game.encode(restored);
  assert(initial == restored && normal.dirty && normal.savePending);
  assert(normal.selected == -1 && normal.cursor == -1 && normal.promotionTo == -1);

  ChessActivity terminal;
  terminal.game.start(ChessGame::Mode::OnePlayer, 0);
  for (Move next : {move("e2", "e4"), move("e7", "e5"), move("d1", "h5"), move("b8", "c6"),
                    move("f1", "c4"), move("g8", "f6")}) assert(terminal.game.play(next));
  terminal.game.encode(beforeMate);
  assert(terminal.game.play(move("h5", "f7")));
  assert(terminal.game.status() == ChessGame::Status::Checkmate);
  assert(terminal.undoPlies() == 1);
  terminal.undoMove();
  terminal.game.encode(restored);
  assert(restored == beforeMate && !terminal.game.engineToMove());

  ChessActivity resumed;
  assert(resumed.game.decode(beforeMate));
  assert(resumed.game.play(move("h5", "f7")));
  assert(resumed.game.canUndo(resumed.undoPlies())); // one checkpoint suffices
  resumed.undoMove();
  resumed.game.encode(restored);
  assert(restored == beforeMate);

  ChessActivity two;
  two.game.start(ChessGame::Mode::TwoPlayers, 0);
  two.game.encode(initial);
  assert(two.game.play(move("e2", "e4")) && two.undoPlies() == 1);
  two.undoMove();
  two.game.encode(restored);
  assert(restored == initial);

  ChessActivity failed;
  failed.game.start(ChessGame::Mode::TwoPlayers, 0);
  failed.markDirty();
  for (int i = 0; i < 100; ++i) failed.saveGame();
  assert(Storage.attempts == 1 && failed.dirty && failed.saveFailed.load());
  failed.markDirty();
  failed.saveGame();
  assert(Storage.attempts == 2 && failed.dirty);
  failed.saveGame(true); // lifecycle retry, not an idle retry loop
  assert(Storage.attempts == 3 && failed.dirty);
  Storage.working = true;
  failed.saveGame(true);
  assert(Storage.attempts == 4 && !failed.dirty && !failed.saveFailed.load());
  failed.saveGame(true);
  assert(Storage.attempts == 4);
}
"""
with tempfile.TemporaryDirectory() as directory:
    cpp = Path(directory) / "chess_state.cpp"
    exe = Path(directory) / "chess_state"
    cpp.write_text(state_harness)
    subprocess.run([
        "c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", str(root / "lib/Chess"),
        str(cpp), str(root / "lib/Chess/ChessGame.cpp"), str(root / "lib/Chess/ChessPosition.cpp"),
        "-o", str(exe),
    ], check=True)
    subprocess.run([str(exe)], check=True)
print("Chess Undo policy, terminal/resumed games and failed-save retry checks passed")
