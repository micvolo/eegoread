#pragma once
#include "FreeRTOS.h"

typedef void (*TaskFunction_t)(void*);

typedef enum { eNoAction = 0, eSetBits, eIncrement, eSetValueWithOverwrite, eSetValueWithoutOverwrite } eNotifyAction;
typedef enum { eRunning = 0, eReady, eBlocked, eSuspended, eDeleted, eInvalid } eTaskState;

BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char* name, uint32_t stack, void* arg, UBaseType_t prio,
                                   TaskHandle_t* out, BaseType_t core);
inline BaseType_t xTaskCreate(TaskFunction_t fn, const char* name, uint32_t stack, void* arg, UBaseType_t prio,
                              TaskHandle_t* out) {
  return xTaskCreatePinnedToCore(fn, name, stack, arg, prio, out, tskNO_AFFINITY);
}
TaskHandle_t xTaskCreateStaticPinnedToCore(TaskFunction_t fn, const char* name, uint32_t stack, void* arg,
                                           UBaseType_t prio, StackType_t* stackBuf, StaticTask_t* tcb, BaseType_t core);
inline TaskHandle_t xTaskCreateStatic(TaskFunction_t fn, const char* name, uint32_t stack, void* arg, UBaseType_t prio,
                                      StackType_t* stackBuf, StaticTask_t* tcb) {
  return xTaskCreateStaticPinnedToCore(fn, name, stack, arg, prio, stackBuf, tcb, tskNO_AFFINITY);
}
void vTaskDelete(TaskHandle_t t);
void vTaskDelay(TickType_t ticks);
void vTaskSuspend(TaskHandle_t t);
void vTaskResume(TaskHandle_t t);
TaskHandle_t xTaskGetCurrentTaskHandle();
const char* pcTaskGetName(TaskHandle_t t);
inline UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t) { return 4096; }
inline UBaseType_t uxTaskPriorityGet(TaskHandle_t) { return 1; }
inline void vTaskPrioritySet(TaskHandle_t, UBaseType_t) {}
eTaskState eTaskGetState(TaskHandle_t t);

BaseType_t xTaskGenericNotify(TaskHandle_t t, uint32_t value, eNotifyAction action, uint32_t* prev);
inline BaseType_t xTaskNotify(TaskHandle_t t, uint32_t value, eNotifyAction action) {
  return xTaskGenericNotify(t, value, action, nullptr);
}
inline BaseType_t xTaskNotifyGive(TaskHandle_t t) { return xTaskGenericNotify(t, 1, eIncrement, nullptr); }
inline BaseType_t xTaskNotifyFromISR(TaskHandle_t t, uint32_t v, eNotifyAction a, BaseType_t*) {
  return xTaskGenericNotify(t, v, a, nullptr);
}
inline void vTaskNotifyGiveFromISR(TaskHandle_t t, BaseType_t*) { xTaskGenericNotify(t, 1, eIncrement, nullptr); }
uint32_t ulTaskNotifyTake(BaseType_t clearOnExit, TickType_t ticks);
BaseType_t xTaskNotifyWait(uint32_t clearOnEntry, uint32_t clearOnExit, uint32_t* value, TickType_t ticks);
inline void taskYIELD() {}
inline void vTaskSuspendAll() {}
inline BaseType_t xTaskResumeAll() { return pdTRUE; }
