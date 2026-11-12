// Host simulator: link-level stand-ins for subsystems that need real hardware
// or a network (file-transfer server, OTA, firmware flashing, battery gauge).
#include <BatteryMonitor.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <FreeInkDisplay.h>
#include <Logging.h>
#include <MemoryManager.h>
#include <Network.h>
#include <Preferences.h>
#include <SPI.h>
#include <WiFi.h>
#include <XteinkDetect.h>
#include <nvs.h>
#include <sys/stat.h>
#include <uzlib.h>
#include <zlib.h>

#include <cstdio>
#include <string>

#include "../../src/network/CrossPointWebServer.h"
#include "../../src/network/FirmwareFlasher.h"
#include "../../src/network/OtaUpdater.h"
#include "../host/SimHost.h"

WiFiClass WiFi;
MDNSResponder MDNS;
NetworkManager Network;
SPIClass SPI;

// Logging.h routes `Serial` through this proxy.
MySerialImpl MySerialImpl::instance;
size_t MySerialImpl::write(uint8_t b) { return logSerial.write(b); }
size_t MySerialImpl::write(const uint8_t* buffer, size_t size) { return logSerial.write(buffer, size); }
void MySerialImpl::flush() {}
size_t MySerialImpl::printf(const char* format, ...) {
  va_list ap;
  va_start(ap, format);
  const size_t n = logSerial.vprintf(format, ap);
  va_end(ap);
  return n;
}

extern "C" uint32_t uzlib_adler32(const void* data, unsigned int length, uint32_t prev) {
  return static_cast<uint32_t>(adler32(prev, static_cast<const Bytef*>(data), length));
}
extern "C" uint32_t uzlib_crc32(const void* data, unsigned int length, uint32_t crc) {
  // uzlib passes/returns the raw (pre-inverted) register.
  return ~static_cast<uint32_t>(crc32(~crc, static_cast<const Bytef*>(data), length));
}

namespace freeink {
EpdBus::~EpdBus() {}
bool applyXteinkDisplayController() { return false; }
}  // namespace freeink

bool BatteryMonitor::loadDesignCapacity() { return false; }
void handoffUsbOtgToSerialJtag() {}

// ---- file transfer web server: not simulated ---------------------------------
CrossPointWebServer::CrossPointWebServer() {}
CrossPointWebServer::~CrossPointWebServer() {}
void CrossPointWebServer::begin() { LOG_INF("SIM", "File transfer server is not available in the simulator"); }
void CrossPointWebServer::handleClient() {}
CrossPointWebServer::WsUploadStatus CrossPointWebServer::getWsUploadStatus() const { return {}; }

// ---- OTA ---------------------------------------------------------------------
bool OtaUpdater::isUpdateNewer() const { return false; }
const std::string& OtaUpdater::getLatestVersion() const { return latestVersion; }
OtaUpdater::OtaUpdaterError OtaUpdater::checkForUpdate() { return HTTP_ERROR; }
OtaUpdater::OtaUpdaterError OtaUpdater::installUpdate(ProgressCallback, void*) { return INTERNAL_UPDATE_ERROR; }

namespace firmware_flash {
Result flashFromSdPath(const char*, ProgressCb, void*, bool) { return Result::NO_PARTITION; }
Result validateImageFile(const char*, size_t) { return Result::NO_PARTITION; }
const char* resultName(Result) { return "not available in simulator"; }
}  // namespace firmware_flash

// ---- NVS / Preferences: files under <sdcard>/../nvs ---------------------------
namespace {
std::string nvsDir(const std::string& ns) {
  const std::string base = sim::sdRoot() + "/../nvs";
  mkdir(base.c_str(), 0755);
  const std::string d = base + "/" + ns;
  mkdir(d.c_str(), 0755);
  return d;
}
bool readBlob(const std::string& path, std::string& out) {
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) return false;
  char buf[4096];
  size_t n;
  out.clear();
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
  fclose(f);
  return true;
}
bool writeBlob(const std::string& path, const void* data, size_t len) {
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) return false;
  const bool ok = fwrite(data, 1, len, f) == len;
  fclose(f);
  return ok;
}
std::vector<std::string> nvsNamespaces;
}  // namespace

bool Preferences::begin(const char* name, bool readOnly, const char*) {
  dir_ = nvsDir(name ? name : "default");
  readOnly_ = readOnly;
  return true;
}
bool Preferences::clear() { return !readOnly_; }
bool Preferences::remove(const char* key) { return ::remove((dir_ + "/" + key).c_str()) == 0; }
bool Preferences::isKey(const char* key) {
  struct stat st{};
  return stat((dir_ + "/" + key).c_str(), &st) == 0;
}
size_t Preferences::putBytes(const char* key, const void* value, size_t len) {
  if (readOnly_) return 0;
  return writeBlob(dir_ + "/" + key, value, len) ? len : 0;
}
size_t Preferences::getBytes(const char* key, void* buf, size_t maxLen) {
  std::string data;
  if (!readBlob(dir_ + "/" + key, data)) return 0;
  const size_t n = std::min(maxLen, data.size());
  memcpy(buf, data.data(), n);
  return n;
}
size_t Preferences::getBytesLength(const char* key) {
  std::string data;
  return readBlob(dir_ + "/" + key, data) ? data.size() : 0;
}
String Preferences::getString(const char* key, const String& def) {
  std::string data;
  if (!readBlob(dir_ + "/" + key, data)) return def;
  return String(data.c_str(), data.size());
}
size_t Preferences::getString(const char* key, char* buf, size_t maxLen) {
  std::string data;
  if (!readBlob(dir_ + "/" + key, data) || maxLen == 0) return 0;
  const size_t n = std::min(maxLen - 1, data.size());
  memcpy(buf, data.data(), n);
  buf[n] = 0;
  return n;
}

esp_err_t nvs_open(const char* ns, nvs_open_mode_t, nvs_handle_t* out) {
  nvsNamespaces.push_back(nvsDir(ns));
  *out = static_cast<nvs_handle_t>(nvsNamespaces.size() - 1);
  return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t h, const char* key, void* out, size_t* len) {
  std::string data;
  if (h >= nvsNamespaces.size() || !readBlob(nvsNamespaces[h] + "/" + key, data)) return ESP_ERR_NVS_NOT_FOUND;
  if (out) {
    if (*len < data.size()) return ESP_ERR_INVALID_SIZE;
    memcpy(out, data.data(), data.size());
  }
  *len = data.size();
  return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t h, const char* key, const void* value, size_t len) {
  if (h >= nvsNamespaces.size()) return ESP_FAIL;
  return writeBlob(nvsNamespaces[h] + "/" + key, value, len) ? ESP_OK : ESP_FAIL;
}
