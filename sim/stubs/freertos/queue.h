#pragma once
#include "FreeRTOS.h"

QueueHandle_t xQueueCreate(UBaseType_t length, UBaseType_t itemSize);
inline QueueHandle_t xQueueCreateStatic(UBaseType_t length, UBaseType_t itemSize, uint8_t*, StaticQueue_t*) {
  return xQueueCreate(length, itemSize);
}
BaseType_t xQueueSend(QueueHandle_t q, const void* item, TickType_t ticks);
inline BaseType_t xQueueSendToBack(QueueHandle_t q, const void* item, TickType_t ticks) {
  return xQueueSend(q, item, ticks);
}
inline BaseType_t xQueueSendFromISR(QueueHandle_t q, const void* item, BaseType_t*) { return xQueueSend(q, item, 0); }
BaseType_t xQueueOverwrite(QueueHandle_t q, const void* item);
BaseType_t xQueueReceive(QueueHandle_t q, void* item, TickType_t ticks);
BaseType_t xQueuePeek(QueueHandle_t q, void* item, TickType_t ticks);
BaseType_t xQueueReset(QueueHandle_t q);
UBaseType_t uxQueueMessagesWaiting(QueueHandle_t q);
void vQueueDelete(QueueHandle_t q);
