#pragma once
// Host simulator: SdFat's open flags on top of POSIX fcntl.h.
#include <fcntl.h>
#include <stdint.h>
#define O_AT_END O_NONBLOCK
typedef int oflag_t;
#define O_READ O_RDONLY
#define O_WRITE O_WRONLY
inline bool isWriteMode(oflag_t oflag) {
  oflag &= O_ACCMODE;
  return oflag == O_WRONLY || oflag == O_RDWR;
}
const uint8_t LS_A = 1;
const uint8_t LS_DATE = 2;
const uint8_t LS_SIZE = 4;
const uint8_t LS_R = 8;
const uint8_t T_ACCESS = 1;
const uint8_t T_CREATE = 2;
const uint8_t T_WRITE = 4;
