// Host simulator runtime: process entry, Arduino timing, frame store, input
// queue and a tiny HTTP server for the web front end and scripted control.
#include "SimHost.h"

#include <Arduino.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>
#include <zlib.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#ifndef SIM_SOURCE_DIR
#define SIM_SOURCE_DIR "."
#endif

void setup();
void loop();

HardwareSerial Serial;
EspClass ESP;
HardwareSerial Serial0;
HardwareSerial Serial1;

namespace {
using Clock = std::chrono::steady_clock;
const Clock::time_point kStart = Clock::now();

uint64_t nowMs() {
  return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - kStart).count());
}

// ---- log ring buffer ---------------------------------------------------------
std::mutex logMutex;
std::string logBuffer;
uint64_t logBase = 0;  // absolute offset of logBuffer[0]
constexpr size_t kLogKeep = 256 * 1024;

// ---- frame store -------------------------------------------------------------
std::mutex frameMutex;
std::condition_variable frameCv;
std::vector<uint8_t> frameGray;
uint16_t frameW = 0, frameH = 0;
uint64_t frameSeqNo = 0;
uint64_t lastFrameAt = 0;
std::string lastReason = "none";
int frameTurns = 1;

// ---- input queue -------------------------------------------------------------
std::mutex inputMutex;
std::deque<sim::InputEvent> inputQueue;
uint64_t scheduleCursor = 0;
std::atomic<uint64_t> lastInputAt{0};

std::vector<std::string> gArgs;
int gListenFd = -1;
int gPort = 8765;
std::string gSdRoot;
bool gWoke = false;

std::string pngEncode(const std::vector<uint8_t>& gray, int w, int h) {
  std::vector<uint8_t> raw;
  raw.reserve(static_cast<size_t>(h) * (w + 1));
  for (int y = 0; y < h; ++y) {
    raw.push_back(0);
    raw.insert(raw.end(), gray.begin() + static_cast<size_t>(y) * w, gray.begin() + static_cast<size_t>(y + 1) * w);
  }
  uLongf zlen = compressBound(raw.size());
  std::vector<uint8_t> z(zlen);
  compress2(z.data(), &zlen, raw.data(), raw.size(), 6);
  z.resize(zlen);

  std::string out("\x89PNG\r\n\x1a\n", 8);
  auto be32 = [](std::string& s, uint32_t v) {
    s.push_back(static_cast<char>(v >> 24));
    s.push_back(static_cast<char>(v >> 16));
    s.push_back(static_cast<char>(v >> 8));
    s.push_back(static_cast<char>(v));
  };
  auto chunk = [&](const char* type, const std::string& data) {
    be32(out, static_cast<uint32_t>(data.size()));
    std::string td(type, 4);
    td += data;
    out += td;
    be32(out, static_cast<uint32_t>(crc32(0, reinterpret_cast<const Bytef*>(td.data()), td.size())));
  };
  std::string ihdr;
  be32(ihdr, w);
  be32(ihdr, h);
  ihdr += std::string("\x08\x00\x00\x00\x00", 5);  // 8-bit grayscale
  chunk("IHDR", ihdr);
  chunk("IDAT", std::string(reinterpret_cast<const char*>(z.data()), z.size()));
  chunk("IEND", "");
  return out;
}

std::vector<uint8_t> rotate(const std::vector<uint8_t>& g, int w, int h, int turns, int& ow, int& oh) {
  turns = ((turns % 4) + 4) % 4;
  ow = (turns % 2) ? h : w;
  oh = (turns % 2) ? w : h;
  if (turns == 0) return g;
  std::vector<uint8_t> r(g.size());
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      int nx, ny;
      switch (turns) {
        case 1:  // 90° clockwise
          nx = h - 1 - y;
          ny = x;
          break;
        case 2:
          nx = w - 1 - x;
          ny = h - 1 - y;
          break;
        default:  // 270°
          nx = y;
          ny = w - 1 - x;
          break;
      }
      r[static_cast<size_t>(ny) * ow + nx] = g[static_cast<size_t>(y) * w + x];
    }
  return r;
}

std::string frameStatePath() { return "/tmp/eegoread-sim-" + std::to_string(gPort) + ".frame"; }

void saveFrameForRestart() {
  std::lock_guard<std::mutex> lk(frameMutex);
  std::ofstream f(frameStatePath(), std::ios::binary);
  f.write(reinterpret_cast<const char*>(&frameW), 2);
  f.write(reinterpret_cast<const char*>(&frameH), 2);
  f.write(reinterpret_cast<const char*>(&frameSeqNo), 8);
  f.write(reinterpret_cast<const char*>(&frameTurns), sizeof(frameTurns));
  f.write(reinterpret_cast<const char*>(frameGray.data()), static_cast<std::streamsize>(frameGray.size()));
}

void loadFrameAfterRestart() {
  std::ifstream f(frameStatePath(), std::ios::binary);
  if (!f) return;
  uint16_t w = 0, h = 0;
  uint64_t seq = 0;
  f.read(reinterpret_cast<char*>(&w), 2);
  f.read(reinterpret_cast<char*>(&h), 2);
  f.read(reinterpret_cast<char*>(&seq), 8);
  int turns = 1;
  f.read(reinterpret_cast<char*>(&turns), sizeof(turns));
  std::vector<uint8_t> g(static_cast<size_t>(w) * h);
  f.read(reinterpret_cast<char*>(g.data()), static_cast<std::streamsize>(g.size()));
  if (!f) return;
  frameW = w;
  frameH = h;
  frameSeqNo = seq;
  frameTurns = turns;
  frameGray = std::move(g);
}

// ---- input script ------------------------------------------------------------
bool parseKey(const std::string& name, sim::Key& key) {
  static const std::map<std::string, sim::Key> keys = {
      {"back", sim::Key::Back}, {"confirm", sim::Key::Confirm}, {"ok", sim::Key::Confirm},
      {"left", sim::Key::Left}, {"right", sim::Key::Right},     {"up", sim::Key::Up},
      {"down", sim::Key::Down}, {"power", sim::Key::Power},     {"home", sim::Key::Home}};
  auto it = keys.find(name);
  if (it == keys.end()) return false;
  key = it->second;
  return true;
}

// ---- HTTP --------------------------------------------------------------------
struct Request {
  std::string method, path;
  std::map<std::string, std::string> query;
  std::string body;
};

std::string urlDecode(const std::string& s) {
  std::string r;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '+') {
      r += ' ';
    } else if (s[i] == '%' && i + 2 < s.size()) {
      r += static_cast<char>(strtol(s.substr(i + 1, 2).c_str(), nullptr, 16));
      i += 2;
    } else {
      r += s[i];
    }
  }
  return r;
}

bool readRequest(int fd, Request& req) {
  std::string data;
  char buf[4096];
  size_t headerEnd = std::string::npos;
  while ((headerEnd = data.find("\r\n\r\n")) == std::string::npos) {
    const ssize_t n = recv(fd, buf, sizeof(buf), 0);
    if (n <= 0) return false;
    data.append(buf, static_cast<size_t>(n));
    if (data.size() > 1 << 20) return false;
  }
  std::istringstream head(data.substr(0, headerEnd));
  std::string target, version;
  head >> req.method >> target >> version;
  size_t contentLength = 0;
  std::string line;
  std::getline(head, line);
  while (std::getline(head, line)) {
    std::string lower = line;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    if (lower.rfind("content-length:", 0) == 0) contentLength = strtoul(line.c_str() + 15, nullptr, 10);
  }
  req.body = data.substr(headerEnd + 4);
  while (req.body.size() < contentLength) {
    const ssize_t n = recv(fd, buf, sizeof(buf), 0);
    if (n <= 0) return false;
    req.body.append(buf, static_cast<size_t>(n));
  }
  const size_t q = target.find('?');
  req.path = target.substr(0, q);
  if (q != std::string::npos) {
    std::istringstream qs(target.substr(q + 1));
    std::string kv;
    while (std::getline(qs, kv, '&')) {
      const size_t eq = kv.find('=');
      req.query[urlDecode(kv.substr(0, eq))] = eq == std::string::npos ? "" : urlDecode(kv.substr(eq + 1));
    }
  }
  return true;
}

void sendAll(int fd, const std::string& s) {
  size_t off = 0;
  while (off < s.size()) {
    const ssize_t n = send(fd, s.data() + off, s.size() - off, 0);
    if (n <= 0) return;
    off += static_cast<size_t>(n);
  }
}

void respond(int fd, int code, const std::string& type, const std::string& body, const std::string& extraHeaders = "") {
  std::ostringstream h;
  h << "HTTP/1.1 " << code << (code == 200 ? " OK" : " Error") << "\r\n"
    << "Content-Type: " << type << "\r\n"
    << "Content-Length: " << body.size() << "\r\n"
    << "Cache-Control: no-store\r\n"
    << "Access-Control-Allow-Origin: *\r\n"
    << "Connection: close\r\n"
    << extraHeaders << "\r\n";
  sendAll(fd, h.str());
  sendAll(fd, body);
}

unsigned qnum(const Request& r, const char* key, unsigned def) {
  auto it = r.query.find(key);
  return it == r.query.end() || it->second.empty() ? def
                                                   : static_cast<unsigned>(strtoul(it->second.c_str(), nullptr, 10));
}

std::string stateJson() {
  std::lock_guard<std::mutex> lk(frameMutex);
  std::ostringstream o;
  o << "{\"seq\":" << frameSeqNo << ",\"width\":" << frameW << ",\"height\":" << frameH << ",\"reason\":\""
    << lastReason << "\",\"rot\":" << frameTurns << ",\"uptimeMs\":" << nowMs() << "}";
  return o.str();
}

void handle(int fd) {
  Request req;
  if (!readRequest(fd, req)) {
    close(fd);
    return;
  }
  if (req.method == "GET" && (req.path == "/" || req.path == "/index.html" || req.path == "/mini")) {
    std::ifstream f(std::string(SIM_SOURCE_DIR) + (req.path == "/mini" ? "/web/mini.html" : "/web/index.html"));
    std::stringstream ss;
    ss << f.rdbuf();
    respond(fd, 200, "text/html; charset=utf-8", ss.str());
  } else if (req.path == "/screen.png") {
    const unsigned settle = qnum(req, "settle", 0);
    if (settle) sim::waitForQuiet(settle, qnum(req, "max", 15000));
    const int rot = req.query.count("rot") && req.query["rot"] != "auto" ? static_cast<int>(qnum(req, "rot", 0)) : -1;
    const std::string png = sim::currentFramePng(rot);
    respond(fd, 200, "image/png", png, "X-Frame-Seq: " + std::to_string(sim::frameSeq()) + "\r\n");
  } else if (req.path == "/state") {
    respond(fd, 200, "application/json", stateJson());
  } else if (req.path == "/wait") {
    sim::waitForFrameAfter(qnum(req, "seq", 0), qnum(req, "timeout", 20000));
    respond(fd, 200, "application/json", stateJson());
  } else if (req.path == "/input" && req.method == "POST") {
    std::string script = req.body;
    if (script.empty() && req.query.count("cmd")) script = req.query["cmd"];
    const std::string err = sim::runInputScript(script);
    if (!err.empty()) {
      respond(fd, 400, "text/plain", err + "\n");
    } else {
      const unsigned settle = qnum(req, "settle", 0);
      if (settle) sim::waitForQuiet(settle, qnum(req, "max", 15000));
      respond(fd, 200, "application/json", stateJson());
    }
  } else if (req.path == "/log") {
    const uint64_t since = qnum(req, "since", 0);
    std::lock_guard<std::mutex> lk(logMutex);
    uint64_t from = std::max<uint64_t>(since, logBase);
    if (from > logBase + logBuffer.size()) from = logBase;  // client is ahead: process restarted
    const std::string body = logBuffer.substr(static_cast<size_t>(from - logBase));
    respond(fd, 200, "text/plain; charset=utf-8", body,
            "X-Log-Next: " + std::to_string(logBase + logBuffer.size()) + "\r\n");
  } else if (req.path == "/restart" && req.method == "POST") {
    respond(fd, 200, "text/plain", "restarting\n");
    close(fd);
    sim::restartProcess(false);
  } else {
    respond(fd, 404, "text/plain", "not found\n");
  }
  close(fd);
}
}  // namespace

// ---- Arduino timing ------------------------------------------------------------
unsigned long millis() { return static_cast<unsigned long>(nowMs()); }
unsigned long micros() {
  return static_cast<unsigned long>(
      std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - kStart).count());
}
void delay(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
void delayMicroseconds(uint32_t us) { std::this_thread::sleep_for(std::chrono::microseconds(us)); }
void yield() { std::this_thread::yield(); }
extern "C" int64_t esp_timer_get_time(void) { return static_cast<int64_t>(micros()); }
extern "C" void esp_restart(void) { sim::restartProcess(false); }
extern "C" void esp_deep_sleep_start(void) { sim::deepSleepUntilPower(); }

size_t simSerialWrite(const uint8_t* buf, size_t n) {
  fwrite(buf, 1, n, stderr);
  std::lock_guard<std::mutex> lk(logMutex);
  logBuffer.append(reinterpret_cast<const char*>(buf), n);
  if (logBuffer.size() > 2 * kLogKeep) {
    const size_t drop = logBuffer.size() - kLogKeep;
    logBuffer.erase(0, drop);
    logBase += drop;
  }
  return n;
}

namespace sim {

void publishFrame(const std::vector<uint8_t>& gray, uint16_t width, uint16_t height, const char* reason,
                  int quarterTurns) {
  {
    std::lock_guard<std::mutex> lk(frameMutex);
    frameTurns = quarterTurns;
    frameGray = gray;
    frameW = width;
    frameH = height;
    ++frameSeqNo;
    lastFrameAt = nowMs();
    lastReason = reason ? reason : "";
  }
  frameCv.notify_all();
}

uint64_t frameSeq() {
  std::lock_guard<std::mutex> lk(frameMutex);
  return frameSeqNo;
}

std::string currentFramePng(int quarterTurns) {
  std::vector<uint8_t> g;
  int w, h;
  {
    std::lock_guard<std::mutex> lk(frameMutex);
    if (frameGray.empty()) {
      w = 768;
      h = 552;
      g.assign(static_cast<size_t>(w) * h, 255);
    } else {
      g = frameGray;
      w = frameW;
      h = frameH;
    }
    if (quarterTurns < 0) quarterTurns = frameTurns;
  }
  int ow, oh;
  auto r = rotate(g, w, h, quarterTurns, ow, oh);
  return pngEncode(r, ow, oh);
}

void waitForQuiet(unsigned quietMs, unsigned maxMs) {
  const uint64_t deadline = nowMs() + maxMs;
  for (;;) {
    const uint64_t now = nowMs();
    if (now >= deadline) return;
    bool quiet;
    {
      std::lock_guard<std::mutex> lk(frameMutex);
      quiet = now - std::max<uint64_t>(lastFrameAt, lastInputAt.load()) >= quietMs;
    }
    if (quiet && !hasPendingInput()) return;
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
}

uint64_t waitForFrameAfter(uint64_t seq, unsigned timeoutMs) {
  std::unique_lock<std::mutex> lk(frameMutex);
  frameCv.wait_for(lk, std::chrono::milliseconds(timeoutMs), [seq] { return frameSeqNo > seq; });
  return frameSeqNo;
}

void pushInput(const InputEvent& ev) {
  std::lock_guard<std::mutex> lk(inputMutex);
  // Keep the queue ordered by due time (scripts schedule ahead).
  auto it = std::upper_bound(inputQueue.begin(), inputQueue.end(), ev,
                             [](const InputEvent& a, const InputEvent& b) { return a.atMs < b.atMs; });
  inputQueue.insert(it, ev);
}

bool popDueInput(uint64_t now, InputEvent& out) {
  std::lock_guard<std::mutex> lk(inputMutex);
  if (inputQueue.empty() || inputQueue.front().atMs > now) return false;
  out = inputQueue.front();
  inputQueue.pop_front();
  lastInputAt = now;
  return true;
}

bool hasPendingInput() {
  std::lock_guard<std::mutex> lk(inputMutex);
  return !inputQueue.empty();
}

std::string runInputScript(const std::string& script) {
  // Commands run one after another: each is scheduled after the previous one.
  std::string normalized = script;
  std::replace(normalized.begin(), normalized.end(), ';', '\n');
  std::istringstream lines(normalized);
  std::string line;
  std::vector<InputEvent> events;
  uint64_t t;
  {
    std::lock_guard<std::mutex> lk(inputMutex);
    t = std::max<uint64_t>(nowMs() + 5, scheduleCursor);
  }
  constexpr uint64_t kGap = 120;  // between commands, so each lands in its own frame
  using T = InputEvent::Type;
  auto add = [&](T type, Key key, int x, int y, uint64_t at) {
    InputEvent e{type, key, x, y, at};
    events.push_back(e);
  };
  while (std::getline(lines, line)) {
    std::istringstream in(line);
    std::string cmd;
    if (!(in >> cmd) || cmd[0] == '#') continue;
    std::transform(cmd.begin(), cmd.end(), cmd.begin(), ::tolower);
    std::vector<long> n;
    std::string word;
    std::string keyName;
    while (in >> word) {
      char* end = nullptr;
      const long v = strtol(word.c_str(), &end, 10);
      if (end && *end == '\0') {
        n.push_back(v);
      } else {
        keyName = word;
        std::transform(keyName.begin(), keyName.end(), keyName.begin(), ::tolower);
      }
    }
    Key key = Key::Back;
    if (cmd == "press" || cmd == "hold" || cmd == "keydown" || cmd == "keyup") {
      if (!parseKey(keyName, key)) return "unknown key in: " + line;
      if (cmd == "keydown") {
        add(T::KeyDown, key, 0, 0, t);
        t += 20;
      } else if (cmd == "keyup") {
        add(T::KeyUp, key, 0, 0, t);
        t += kGap;
      } else {
        const uint64_t ms = n.empty() ? (cmd == "hold" ? 1000 : 60) : static_cast<uint64_t>(n[0]);
        add(T::KeyDown, key, 0, 0, t);
        add(T::KeyUp, key, 0, 0, t + ms);
        t += ms + kGap;
      }
    } else if (parseKey(cmd, key) && n.size() <= 1) {  // shorthand: "down", "power 900"
      const uint64_t ms = n.empty() ? 60 : static_cast<uint64_t>(n[0]);
      add(T::KeyDown, key, 0, 0, t);
      add(T::KeyUp, key, 0, 0, t + ms);
      t += ms + kGap;
    } else if (cmd == "tap" || cmd == "longtap" || cmd == "longpress") {
      if (n.size() < 2) return "usage: tap X Y [ms]";
      const uint64_t ms = n.size() > 2 ? static_cast<uint64_t>(n[2]) : (cmd == "tap" ? 60 : 800);
      add(T::TouchDown, Key::Back, n[0], n[1], t);
      add(T::TouchUp, Key::Back, n[0], n[1], t + ms);
      t += ms + kGap;
    } else if (cmd == "swipe" || cmd == "drag") {
      if (n.size() < 4) return "usage: swipe X1 Y1 X2 Y2 [ms]";
      const uint64_t ms = n.size() > 4 ? static_cast<uint64_t>(n[4]) : (cmd == "swipe" ? 250 : 900);
      constexpr int steps = 10;
      add(T::TouchDown, Key::Back, n[0], n[1], t);
      for (int i = 1; i <= steps; ++i) {
        const int x = static_cast<int>(n[0] + (n[2] - n[0]) * i / steps);
        const int y = static_cast<int>(n[1] + (n[3] - n[1]) * i / steps);
        add(i == steps ? T::TouchUp : T::TouchMove, Key::Back, x, y, t + ms * i / steps);
      }
      t += ms + kGap;
    } else if (cmd == "touchdown" || cmd == "touchmove" || cmd == "touchup") {
      if (n.size() < 2) return "usage: " + cmd + " X Y";
      const T type = cmd == "touchdown" ? T::TouchDown : cmd == "touchmove" ? T::TouchMove : T::TouchUp;
      add(type, Key::Back, n[0], n[1], t);
      t += type == T::TouchUp ? kGap : 0;
    } else if (cmd == "wait" || cmd == "sleep") {
      t += n.empty() ? 500 : static_cast<uint64_t>(n[0]);
    } else {
      return "unknown command: " + line;
    }
  }
  {
    std::lock_guard<std::mutex> lk(inputMutex);
    scheduleCursor = t;
  }
  for (const auto& e : events) pushInput(e);
  return "";
}

std::string sdRoot() { return gSdRoot; }
bool wokeFromSleep() { return gWoke; }

void restartProcess(bool wake) {
  saveFrameForRestart();
  fflush(stderr);
  setenv("EEGOREAD_SIM_WAKE", wake ? "1" : "0", 1);
  setenv("EEGOREAD_SIM_RESTORE_FRAME", "1", 1);
  std::vector<char*> argv;
  for (auto& a : gArgs) argv.push_back(a.data());
  argv.push_back(nullptr);
  char exe[4096];
  uint32_t size = sizeof(exe);
  if (_NSGetExecutablePath(exe, &size) != 0) strcpy(exe, gArgs[0].c_str());
  execv(exe, argv.data());
  perror("execv");
  _exit(1);
}

void deepSleepUntilPower() {
  for (;;) {
    InputEvent ev;
    if (popDueInput(nowMs(), ev) && ev.type == InputEvent::Type::KeyDown && ev.key == Key::Power) {
      // Wait for the release so the wake press does not leak into the new boot.
      for (int i = 0; i < 300; ++i) {
        if (popDueInput(nowMs(), ev) && ev.type == InputEvent::Type::KeyUp && ev.key == Key::Power) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
      restartProcess(true);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
}

void startHttpServer(int port) {
  gListenFd = socket(AF_INET, SOCK_STREAM, 0);
  int one = 1;
  setsockopt(gListenFd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
  fcntl(gListenFd, F_SETFD, FD_CLOEXEC);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port));
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  // After a restart the old socket may linger briefly.
  for (int attempt = 0; bind(gListenFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0; ++attempt) {
    if (attempt > 50) {
      perror("bind");
      exit(1);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  listen(gListenFd, 64);
  std::thread([] {
    for (;;) {
      const int fd = accept(gListenFd, nullptr, nullptr);
      if (fd < 0) continue;
      fcntl(fd, F_SETFD, FD_CLOEXEC);
      std::thread(handle, fd).detach();
    }
  }).detach();
  fprintf(stderr, "[SIM] Eegoread simulator: http://localhost:%d\n", port);
}

}  // namespace sim

int main(int argc, char** argv) {
  signal(SIGPIPE, SIG_IGN);
  for (int i = 0; i < argc; ++i) gArgs.emplace_back(argv[i]);
  gSdRoot = std::string(SIM_SOURCE_DIR) + "/sdcard";
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--port" && i + 1 < argc) gPort = atoi(argv[++i]);
    if (a == "--sd" && i + 1 < argc) gSdRoot = argv[++i];
  }
  if (const char* sd = getenv("EEGOREAD_SIM_SD")) gSdRoot = sd;
  if (const char* w = getenv("EEGOREAD_SIM_WAKE")) gWoke = strcmp(w, "1") == 0;
  if (const char* r = getenv("EEGOREAD_SIM_RESTORE_FRAME"); r && strcmp(r, "1") == 0) loadFrameAfterRestart();
  unsetenv("EEGOREAD_SIM_WAKE");
  unsetenv("EEGOREAD_SIM_RESTORE_FRAME");

  sim::startHttpServer(gPort);
  setup();
  for (;;) loop();
}
