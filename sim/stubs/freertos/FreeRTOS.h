#pragma once
// Host simulator: FreeRTOS API on std::thread. One tick = 1 ms.

#include <stddef.h>
#include <stdint.h>

typedef uint32_t TickType_t;
typedef int BaseType_t;
typedef unsigned int UBaseType_t;
typedef uint32_t StackType_t;

#define pdTRUE 1
#define pdFALSE 0
#define pdPASS 1
#define pdFAIL 0
#define errQUEUE_FULL 0
#define portMAX_DELAY 0xffffffffu
#define portTICK_PERIOD_MS 1
#define configTICK_RATE_HZ 1000
#define configMAX_PRIORITIES 25
#define tskIDLE_PRIORITY 0
#define tskNO_AFFINITY 0x7fffffff
#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))
#define pdTICKS_TO_MS(t) ((uint32_t)(t))
#define portYIELD_FROM_ISR(...) ((void)0)
#define IRAM_ATTR_FREERTOS

struct SimTask;
typedef SimTask* TaskHandle_t;
struct SimSemaphore;
typedef SimSemaphore* SemaphoreHandle_t;
typedef SimSemaphore* QueueHandle_t;
typedef struct {
  uint8_t pad[96];
} StaticSemaphore_t;
typedef struct {
  uint8_t pad[96];
} StaticTask_t;
typedef struct {
  uint8_t pad[96];
} StaticQueue_t;

typedef struct {
  int unused;
} portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED {0}
void simEnterCritical();
void simExitCritical();
#define portENTER_CRITICAL(m) simEnterCritical()
#define portEXIT_CRITICAL(m) simExitCritical()
#define portENTER_CRITICAL_ISR(m) simEnterCritical()
#define portEXIT_CRITICAL_ISR(m) simExitCritical()
#define portENTER_CRITICAL_SAFE(m) simEnterCritical()
#define portEXIT_CRITICAL_SAFE(m) simExitCritical()
#define taskENTER_CRITICAL(m) simEnterCritical()
#define taskEXIT_CRITICAL(m) simExitCritical()
#define spinlock_initialize(m) ((void)0)

TickType_t xTaskGetTickCount();
inline BaseType_t xPortGetCoreID() { return 1; }
inline bool xPortInIsrContext() { return false; }
