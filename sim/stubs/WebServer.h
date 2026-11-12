#pragma once
// Host simulator: type-only WebServer (the file-transfer server is not simulated).
#include <Arduino.h>

#include <functional>
enum HTTPMethod {
  HTTP_ANY,
  HTTP_GET,
  HTTP_HEAD,
  HTTP_POST,
  HTTP_PUT,
  HTTP_PATCH,
  HTTP_DELETE,
  HTTP_OPTIONS,
  HTTP_PROPFIND,
  HTTP_MKCOL,
  HTTP_MOVE,
  HTTP_COPY,
  HTTP_LOCK,
  HTTP_UNLOCK
};
enum HTTPRawStatus { RAW_START, RAW_WRITE, RAW_END, RAW_ABORTED };
struct HTTPRaw {
  HTTPRawStatus status;
  size_t totalSize;
  size_t currentSize;
  uint8_t buf[1436];
};
struct HTTPUpload {
  int status;
  String filename;
  String name;
  String type;
  size_t totalSize;
  size_t currentSize;
  uint8_t buf[1436];
};
class WebServer;
class RequestHandler {
 public:
  virtual ~RequestHandler() = default;
  virtual bool canHandle(WebServer&, HTTPMethod, const String&) { return false; }
  virtual bool canUpload(WebServer&, const String&) { return false; }
  virtual bool canRaw(WebServer&, const String&) { return false; }
  virtual bool handle(WebServer&, HTTPMethod, const String&) { return false; }
  virtual void upload(WebServer&, const String&, HTTPUpload&) {}
  virtual void raw(WebServer&, const String&, HTTPRaw&) {}
  RequestHandler* next() { return next_; }
  void next(RequestHandler* r) { next_ = r; }

 private:
  RequestHandler* next_ = nullptr;
};
class WebServer {
 public:
  explicit WebServer(int = 80) {}
  void begin() {}
  void stop() {}
  void close() {}
  void handleClient() {}
};
