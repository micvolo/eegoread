#pragma once
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

SemaphoreHandle_t simSemaphoreCreate(int kind, unsigned maxCount, unsigned initial);
enum { SIM_SEM_MUTEX = 1, SIM_SEM_RECURSIVE = 2, SIM_SEM_COUNTING = 3 };

inline SemaphoreHandle_t xSemaphoreCreateMutex() { return simSemaphoreCreate(SIM_SEM_MUTEX, 1, 1); }
inline SemaphoreHandle_t xSemaphoreCreateMutexStatic(StaticSemaphore_t*) { return xSemaphoreCreateMutex(); }
inline SemaphoreHandle_t xSemaphoreCreateRecursiveMutex() { return simSemaphoreCreate(SIM_SEM_RECURSIVE, 1, 1); }
inline SemaphoreHandle_t xSemaphoreCreateRecursiveMutexStatic(StaticSemaphore_t*) {
  return xSemaphoreCreateRecursiveMutex();
}
inline SemaphoreHandle_t xSemaphoreCreateBinary() { return simSemaphoreCreate(SIM_SEM_COUNTING, 1, 0); }
inline SemaphoreHandle_t xSemaphoreCreateBinaryStatic(StaticSemaphore_t*) { return xSemaphoreCreateBinary(); }
inline SemaphoreHandle_t xSemaphoreCreateCounting(unsigned max, unsigned init) {
  return simSemaphoreCreate(SIM_SEM_COUNTING, max, init);
}
BaseType_t xSemaphoreTake(SemaphoreHandle_t s, TickType_t ticks);
BaseType_t xSemaphoreGive(SemaphoreHandle_t s);
inline BaseType_t xSemaphoreTakeRecursive(SemaphoreHandle_t s, TickType_t t) { return xSemaphoreTake(s, t); }
inline BaseType_t xSemaphoreGiveRecursive(SemaphoreHandle_t s) { return xSemaphoreGive(s); }
inline BaseType_t xSemaphoreGiveFromISR(SemaphoreHandle_t s, BaseType_t*) { return xSemaphoreGive(s); }
inline BaseType_t xSemaphoreTakeFromISR(SemaphoreHandle_t s, BaseType_t*) { return xSemaphoreTake(s, 0); }
TaskHandle_t xSemaphoreGetMutexHolder(SemaphoreHandle_t s);
UBaseType_t uxSemaphoreGetCount(SemaphoreHandle_t s);
void vSemaphoreDelete(SemaphoreHandle_t s);
