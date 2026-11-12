// Host simulator HalStorage: the SD card is a directory on the host
// (sim/sdcard by default, or $CROSSPOINT_SIM_SD).
#include "HalStorage.h"

#include <Logging.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#include "../host/SimHost.h"

HalStorage HalStorage::instance;

namespace {
std::string hostPath(const char* path) {
  std::string p = path ? path : "/";
  if (p.empty() || p[0] != '/') p = "/" + p;
  // Collapse trailing slash (except root).
  while (p.size() > 1 && p.back() == '/') p.pop_back();
  return sim::sdRoot() + (p == "/" ? "" : p);
}

bool isDir(const std::string& hp) {
  struct stat st{};
  return stat(hp.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool mkdirs(const std::string& hp) {
  if (isDir(hp)) return true;
  const size_t slash = hp.find_last_of('/');
  if (slash != std::string::npos && slash > 0 && !mkdirs(hp.substr(0, slash))) return false;
  return ::mkdir(hp.c_str(), 0755) == 0 || errno == EEXIST;
}

bool removeTree(const std::string& hp) {
  if (!isDir(hp)) return ::unlink(hp.c_str()) == 0;
  DIR* d = opendir(hp.c_str());
  if (!d) return false;
  while (dirent* e = readdir(d)) {
    const std::string n = e->d_name;
    if (n == "." || n == "..") continue;
    removeTree(hp + "/" + n);
  }
  closedir(d);
  return ::rmdir(hp.c_str()) == 0;
}
}  // namespace

class HalStorage::StorageLock {
 public:
  StorageLock() { xSemaphoreTakeRecursive(HalStorage::getInstance().storageMutex, portMAX_DELAY); }
  ~StorageLock() { xSemaphoreGiveRecursive(HalStorage::getInstance().storageMutex); }
};

class HalFile::Impl {
 public:
  std::string sdPath;  // path as the firmware sees it
  std::string host;
  FILE* f = nullptr;
  bool dir = false;
  std::vector<std::string> entries;
  size_t next = 0;
  ~Impl() {
    if (f) fclose(f);
  }
};

HalStorage::HalStorage() { storageMutex = xSemaphoreCreateRecursiveMutex(); }

bool HalStorage::begin() {
  initialized = mkdirs(sim::sdRoot());
  LOG_INF("SIM", "SD card root: %s", sim::sdRoot().c_str());
  return initialized;
}
bool HalStorage::ready() const { return initialized; }
void HalStorage::prepareForDeepSleep() {}
bool HalStorage::beginUsbDrive() { return false; }
bool HalStorage::disconnectUsbDriveHost() { return false; }
void HalStorage::endUsbDrive() {}
UsbDriveState HalStorage::usbDriveState() const { return UsbDriveState::Unsupported; }
bool HalStorage::usbDriveHostSuspended() const { return false; }

std::vector<String> HalStorage::listFiles(const char* path, int maxFiles) {
  std::vector<String> ret;
  HalFile root = open(path);
  if (!root || !root.isDirectory()) return ret;
  char name[256];
  for (auto f = root.openNextFile(); f && static_cast<int>(ret.size()) < maxFiles; f = root.openNextFile()) {
    if (f.isDirectory()) continue;
    f.getName(name, sizeof(name));
    ret.emplace_back(name);
  }
  return ret;
}

String HalStorage::readFile(const char* path) {
  HalFile f;
  if (!openFileForRead("SD", path, f)) return String("");
  String content;
  constexpr size_t maxSize = 50000;
  size_t n = 0;
  int c;
  while (n < maxSize && (c = f.read()) >= 0) {
    content += static_cast<char>(c);
    ++n;
  }
  return content;
}

bool HalStorage::readFileToStream(const char* path, Print& out, size_t chunkSize) {
  HalFile f;
  if (!openFileForRead("SD", path, f)) return false;
  uint8_t buf[256];
  const size_t want = chunkSize == 0 || chunkSize > sizeof(buf) ? sizeof(buf) : chunkSize;
  int r;
  while ((r = f.read(buf, want)) > 0) {
    if (out.write(buf, static_cast<size_t>(r)) != static_cast<size_t>(r)) return false;
  }
  return true;
}

size_t HalStorage::readFileToBuffer(const char* path, char* buffer, size_t bufferSize, size_t maxBytes) {
  if (!buffer || bufferSize == 0) return 0;
  buffer[0] = '\0';
  HalFile f;
  if (!openFileForRead("SD", path, f)) return 0;
  const size_t maxToRead = maxBytes == 0 ? bufferSize - 1 : std::min(maxBytes, bufferSize - 1);
  const int r = f.read(buffer, maxToRead);
  const size_t total = r > 0 ? static_cast<size_t>(r) : 0;
  buffer[total] = '\0';
  return total;
}

bool HalStorage::readFileToString(const char* moduleName, const std::string& path, size_t cap, std::string& out) {
  out.clear();
  HalFile file;
  if (!openFileForRead(moduleName, path, file)) return false;
  if (file.isDirectory()) return false;
  const size_t size = file.fileSize();
  if (size == 0 || size > cap) return false;
  out.resize(size);
  return file.read(out.data(), size) == static_cast<int>(size);
}

bool HalStorage::writeFile(const char* path, const String& content) {
  const std::string tmp = std::string(path) + ".tmp";
  {
    HalFile f;
    if (!openFileForWrite("SD", tmp.c_str(), f)) return false;
    if (f.write(content.c_str(), content.length()) != content.length()) return false;
  }
  return replaceFile(tmp.c_str(), path);
}

bool HalStorage::ensureDirectoryExists(const char* path) { return mkdirs(hostPath(path)); }

HalFile HalStorage::open(const char* path, const oflag_t oflag) {
  StorageLock lock;
  auto impl = std::make_unique<HalFile::Impl>();
  impl->sdPath = path ? path : "/";
  impl->host = hostPath(path);
  if (isDir(impl->host)) {
    impl->dir = true;
    DIR* d = opendir(impl->host.c_str());
    if (!d) return HalFile();
    while (dirent* e = readdir(d)) {
      const std::string n = e->d_name;
      if (n == "." || n == ".." || n == ".DS_Store") continue;
      impl->entries.push_back(n);
    }
    closedir(d);
    std::sort(impl->entries.begin(), impl->entries.end());
    return HalFile(std::move(impl));
  }
  const int acc = oflag & O_ACCMODE;
  const bool write = acc == O_WRONLY || acc == O_RDWR;
  const bool exists = access(impl->host.c_str(), F_OK) == 0;
  if (!exists && !(oflag & O_CREAT)) return HalFile();
  if (exists && (oflag & O_CREAT) && (oflag & O_EXCL)) return HalFile();
  const char* mode = "rb";
  if (write) {
    if ((oflag & O_TRUNC) || !exists) {
      mode = acc == O_RDWR ? "w+b" : "wb";
    } else {
      mode = "r+b";
    }
  }
  impl->f = fopen(impl->host.c_str(), mode);
  if (!impl->f) return HalFile();
  if (oflag & (O_APPEND | O_AT_END)) fseeko(impl->f, 0, SEEK_END);
  return HalFile(std::move(impl));
}

bool HalStorage::mkdir(const char* path, const bool pFlag) {
  const std::string hp = hostPath(path);
  if (pFlag) return mkdirs(hp);
  return ::mkdir(hp.c_str(), 0755) == 0;
}
bool HalStorage::exists(const char* path) { return access(hostPath(path).c_str(), F_OK) == 0; }
bool HalStorage::remove(const char* path) {
  const std::string hp = hostPath(path);
  return !isDir(hp) && ::unlink(hp.c_str()) == 0;
}
bool HalStorage::rename(const char* oldPath, const char* newPath) {
  const std::string to = hostPath(newPath);
  if (access(to.c_str(), F_OK) == 0) return false;  // SdFat never overwrites
  return ::rename(hostPath(oldPath).c_str(), to.c_str()) == 0;
}
bool HalStorage::replaceFile(const char* tmpPath, const char* path) {
  return ::rename(hostPath(tmpPath).c_str(), hostPath(path).c_str()) == 0;
}
bool HalStorage::rmdir(const char* path) { return ::rmdir(hostPath(path).c_str()) == 0; }
bool HalStorage::removeDir(const char* path) { return removeTree(hostPath(path)); }

bool HalStorage::openFileForRead(const char* moduleName, const char* path, HalFile& file) {
  file = open(path, O_RDONLY);
  if (!file) {
    LOG_DBG(moduleName, "Failed to open file for reading: %s", path);
    return false;
  }
  return true;
}
bool HalStorage::openFileForRead(const char* m, const std::string& p, HalFile& f) {
  return openFileForRead(m, p.c_str(), f);
}
bool HalStorage::openFileForRead(const char* m, const String& p, HalFile& f) {
  return openFileForRead(m, p.c_str(), f);
}
bool HalStorage::openFileForWrite(const char* moduleName, const char* path, HalFile& file) {
  file = open(path, O_RDWR | O_CREAT | O_TRUNC);
  if (!file) {
    LOG_ERR(moduleName, "Failed to open file for writing: %s", path);
    return false;
  }
  return true;
}
bool HalStorage::openFileForWrite(const char* m, const std::string& p, HalFile& f) {
  return openFileForWrite(m, p.c_str(), f);
}
bool HalStorage::openFileForWrite(const char* m, const String& p, HalFile& f) {
  return openFileForWrite(m, p.c_str(), f);
}

// ---- HalFile ------------------------------------------------------------------
HalFile::HalFile() = default;
HalFile::HalFile(std::unique_ptr<Impl> i) : impl(std::move(i)) {}
HalFile::~HalFile() = default;
HalFile::HalFile(HalFile&&) = default;
HalFile& HalFile::operator=(HalFile&&) = default;

void HalFile::flush() {
  if (impl && impl->f) fflush(impl->f);
}
size_t HalFile::getName(char* name, size_t len) {
  if (!name || !len) return 0;
  name[0] = 0;
  if (!impl) return 0;
  const std::string& p = impl->sdPath;
  const size_t slash = p.find_last_of('/');
  std::string base = slash == std::string::npos ? p : p.substr(slash + 1);
  if (base.empty()) base = "/";
  snprintf(name, len, "%s", base.c_str());
  return strlen(name);
}
size_t HalFile::size() { return fileSize(); }
size_t HalFile::fileSize() { return static_cast<size_t>(fileSize64()); }
uint64_t HalFile::fileSize64() {
  if (!impl) return 0;
  struct stat st{};
  if (impl->f) {
    fflush(impl->f);
    if (fstat(fileno(impl->f), &st) == 0) return static_cast<uint64_t>(st.st_size);
    return 0;
  }
  return stat(impl->host.c_str(), &st) == 0 ? static_cast<uint64_t>(st.st_size) : 0;
}
uint32_t HalFile::modificationTime() {
  if (!impl) return 0;
  struct stat st{};
  if (stat(impl->host.c_str(), &st) != 0) return 0;
  struct tm t{};
  localtime_r(&st.st_mtime, &t);
  const uint16_t date = static_cast<uint16_t>(((t.tm_year + 1900 - 1980) << 9) | ((t.tm_mon + 1) << 5) | t.tm_mday);
  const uint16_t tim = static_cast<uint16_t>((t.tm_hour << 11) | (t.tm_min << 5) | (t.tm_sec / 2));
  return (static_cast<uint32_t>(date) << 16) | tim;
}
bool HalFile::seek(size_t pos) { return seekSet(pos); }
bool HalFile::seek64(uint64_t pos) {
  if (impl && impl->dir) {  // directories seek by entry index
    if (pos > impl->entries.size()) return false;
    impl->next = static_cast<size_t>(pos);
    return true;
  }
  return impl && impl->f && fseeko(impl->f, static_cast<off_t>(pos), SEEK_SET) == 0;
}
bool HalFile::seekCur(int64_t off) {
  return impl && impl->f && fseeko(impl->f, static_cast<off_t>(off), SEEK_CUR) == 0;
}
bool HalFile::seekSet(size_t off) { return seek64(off); }
bool HalFile::truncate(const uint64_t length) {
  if (!impl || !impl->f) return false;
  fflush(impl->f);
  return ftruncate(fileno(impl->f), static_cast<off_t>(length)) == 0;
}
int HalFile::available() const {
  if (!impl || !impl->f) return 0;
  const off_t pos = ftello(impl->f);
  struct stat st{};
  fflush(impl->f);
  if (fstat(fileno(impl->f), &st) != 0) return 0;
  const off_t rem = st.st_size - pos;
  return rem > 0x7fffffff ? 0x7fffffff : static_cast<int>(rem < 0 ? 0 : rem);
}
size_t HalFile::position() const {
  if (impl && impl->dir) return impl->next;
  return impl && impl->f ? static_cast<size_t>(ftello(impl->f)) : 0;
}
int HalFile::read(void* buf, size_t count) {
  if (!impl || !impl->f) return -1;
  return static_cast<int>(fread(buf, 1, count, impl->f));
}
int HalFile::read() {
  uint8_t c;
  return read(&c, 1) == 1 ? c : -1;
}
size_t HalFile::write(const uint8_t* buf, size_t count) {
  if (!impl || !impl->f) return 0;
  return fwrite(buf, 1, count, impl->f);
}
size_t HalFile::write(const void* buf, size_t count) { return write(static_cast<const uint8_t*>(buf), count); }
size_t HalFile::write(uint8_t b) { return write(&b, 1); }
bool HalFile::rename(const char* newPath) {
  if (!impl) return false;
  if (impl->f) fflush(impl->f);
  const std::string to = hostPath(newPath);
  if (::rename(impl->host.c_str(), to.c_str()) != 0) return false;
  impl->host = to;
  impl->sdPath = newPath;
  return true;
}
bool HalFile::isDirectory() const { return impl && impl->dir; }
void HalFile::rewindDirectory() {
  if (impl) impl->next = 0;
}
bool HalFile::close() {
  bool ok = true;
  if (impl && impl->f) ok = fclose(impl->f) == 0;
  if (impl) impl->f = nullptr;
  impl.reset();
  return ok;
}
HalFile HalFile::openNextFile() {
  if (!impl || !impl->dir || impl->next >= impl->entries.size()) return HalFile();
  const std::string& name = impl->entries[impl->next++];
  std::string child = impl->sdPath;
  if (child.empty() || child.back() != '/') child += '/';
  child += name;
  return Storage.open(child.c_str(), O_RDONLY);
}
bool HalFile::isOpen() const { return impl != nullptr && (impl->f != nullptr || impl->dir); }
HalFile::operator bool() const { return isOpen(); }
