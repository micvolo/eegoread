// Host simulator: FreeRTOS primitives on std::thread / std::condition_variable.
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using Clock = std::chrono::steady_clock;

namespace {
const Clock::time_point kStart = Clock::now();
std::recursive_mutex gCritical;

Clock::time_point deadline(TickType_t ticks) {
  if (ticks == portMAX_DELAY) return Clock::time_point::max();
  return Clock::now() + std::chrono::milliseconds(ticks);
}

template <typename Pred>
bool waitUntil(std::condition_variable& cv, std::unique_lock<std::mutex>& lk, TickType_t ticks, Pred pred) {
  if (ticks == portMAX_DELAY) {
    cv.wait(lk, pred);
    return true;
  }
  return cv.wait_until(lk, deadline(ticks), pred);
}
}  // namespace

struct SimTask {
  std::string name;
  std::mutex m;
  std::condition_variable cv;
  uint32_t notifyValue = 0;
  bool notifyPending = false;
  bool deleted = false;
};

static thread_local SimTask* tCurrent = nullptr;

void simEnterCritical() { gCritical.lock(); }
void simExitCritical() { gCritical.unlock(); }

TickType_t xTaskGetTickCount() {
  return static_cast<TickType_t>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - kStart).count());
}

TaskHandle_t xTaskGetCurrentTaskHandle() {
  if (!tCurrent) {
    tCurrent = new SimTask();
    tCurrent->name = "main";
  }
  return tCurrent;
}

BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char* name, uint32_t, void* arg, UBaseType_t,
                                   TaskHandle_t* out, BaseType_t) {
  auto* task = new SimTask();
  task->name = name ? name : "task";
  if (out) *out = task;
  std::thread([fn, arg, task] {
    tCurrent = task;
    fn(arg);
  }).detach();
  return pdPASS;
}

TaskHandle_t xTaskCreateStaticPinnedToCore(TaskFunction_t fn, const char* name, uint32_t stack, void* arg,
                                           UBaseType_t prio, StackType_t*, StaticTask_t*, BaseType_t core) {
  TaskHandle_t h = nullptr;
  xTaskCreatePinnedToCore(fn, name, stack, arg, prio, &h, core);
  return h;
}

void vTaskDelete(TaskHandle_t t) {
  if (t == nullptr || t == tCurrent) {
    // A task deleting itself: park the thread forever (the real task never returns).
    if (tCurrent) tCurrent->deleted = true;
    for (;;) std::this_thread::sleep_for(std::chrono::hours(24));
  }
  // Deleting another task: the simulator cannot kill a std::thread; mark it.
  t->deleted = true;
}

void vTaskDelay(TickType_t ticks) { std::this_thread::sleep_for(std::chrono::milliseconds(ticks)); }
void vTaskSuspend(TaskHandle_t) {}
void vTaskResume(TaskHandle_t) {}
const char* pcTaskGetName(TaskHandle_t t) {
  if (!t) t = xTaskGetCurrentTaskHandle();
  return t->name.c_str();
}
eTaskState eTaskGetState(TaskHandle_t t) { return (t && t->deleted) ? eDeleted : eBlocked; }

BaseType_t xTaskGenericNotify(TaskHandle_t t, uint32_t value, eNotifyAction action, uint32_t* prev) {
  if (!t) return pdFAIL;
  {
    std::lock_guard<std::mutex> lk(t->m);
    if (prev) *prev = t->notifyValue;
    switch (action) {
      case eNoAction:
        break;
      case eSetBits:
        t->notifyValue |= value;
        break;
      case eIncrement:
        t->notifyValue += 1;
        break;
      case eSetValueWithOverwrite:
        t->notifyValue = value;
        break;
      case eSetValueWithoutOverwrite:
        if (t->notifyPending) return pdFAIL;
        t->notifyValue = value;
        break;
    }
    t->notifyPending = true;
  }
  t->cv.notify_all();
  return pdPASS;
}

uint32_t ulTaskNotifyTake(BaseType_t clearOnExit, TickType_t ticks) {
  SimTask* t = xTaskGetCurrentTaskHandle();
  std::unique_lock<std::mutex> lk(t->m);
  waitUntil(t->cv, lk, ticks, [t] { return t->notifyValue != 0; });
  const uint32_t v = t->notifyValue;
  if (v) t->notifyValue = clearOnExit ? 0 : v - 1;
  t->notifyPending = t->notifyValue != 0;
  return v;
}

BaseType_t xTaskNotifyWait(uint32_t clearOnEntry, uint32_t clearOnExit, uint32_t* value, TickType_t ticks) {
  SimTask* t = xTaskGetCurrentTaskHandle();
  std::unique_lock<std::mutex> lk(t->m);
  if (!t->notifyPending) t->notifyValue &= ~clearOnEntry;
  const bool got = waitUntil(t->cv, lk, ticks, [t] { return t->notifyPending; });
  if (value) *value = t->notifyValue;
  if (!got) return pdFALSE;
  t->notifyValue &= ~clearOnExit;
  t->notifyPending = false;
  return pdTRUE;
}

// ---- semaphores and queues share one object ---------------------------------
struct SimSemaphore {
  int kind = 0;  // SIM_SEM_* or 0 for a queue
  std::mutex m;
  std::condition_variable cv;
  unsigned count = 0;
  unsigned maxCount = 1;
  TaskHandle_t holder = nullptr;
  unsigned recursion = 0;
  // queue
  size_t itemSize = 0;
  size_t length = 0;
  std::deque<std::vector<uint8_t>> items;
};

SemaphoreHandle_t simSemaphoreCreate(int kind, unsigned maxCount, unsigned initial) {
  auto* s = new SimSemaphore();
  s->kind = kind;
  s->maxCount = maxCount;
  s->count = initial;
  return s;
}

BaseType_t xSemaphoreTake(SemaphoreHandle_t s, TickType_t ticks) {
  if (!s) return pdFALSE;
  TaskHandle_t self = xTaskGetCurrentTaskHandle();
  std::unique_lock<std::mutex> lk(s->m);
  if (s->kind == SIM_SEM_RECURSIVE && s->holder == self) {
    ++s->recursion;
    return pdTRUE;
  }
  if (!waitUntil(s->cv, lk, ticks, [s] { return s->count > 0; })) return pdFALSE;
  --s->count;
  if (s->kind != SIM_SEM_COUNTING) {
    s->holder = self;
    s->recursion = 1;
  }
  return pdTRUE;
}

BaseType_t xSemaphoreGive(SemaphoreHandle_t s) {
  if (!s) return pdFALSE;
  {
    std::lock_guard<std::mutex> lk(s->m);
    if (s->kind == SIM_SEM_RECURSIVE && s->recursion > 1) {
      --s->recursion;
      return pdTRUE;
    }
    if (s->count >= s->maxCount) return pdFALSE;
    ++s->count;
    s->holder = nullptr;
    s->recursion = 0;
  }
  s->cv.notify_all();
  return pdTRUE;
}

TaskHandle_t xSemaphoreGetMutexHolder(SemaphoreHandle_t s) {
  if (!s) return nullptr;
  std::lock_guard<std::mutex> lk(s->m);
  return s->holder;
}

UBaseType_t uxSemaphoreGetCount(SemaphoreHandle_t s) {
  if (!s) return 0;
  std::lock_guard<std::mutex> lk(s->m);
  return s->count;
}

void vSemaphoreDelete(SemaphoreHandle_t s) { delete s; }

QueueHandle_t xQueueCreate(UBaseType_t length, UBaseType_t itemSize) {
  auto* q = new SimSemaphore();
  q->length = length;
  q->itemSize = itemSize;
  return q;
}

BaseType_t xQueueSend(QueueHandle_t q, const void* item, TickType_t ticks) {
  if (!q) return pdFAIL;
  {
    std::unique_lock<std::mutex> lk(q->m);
    if (!waitUntil(q->cv, lk, ticks, [q] { return q->items.size() < q->length; })) return errQUEUE_FULL;
    const auto* p = static_cast<const uint8_t*>(item);
    q->items.emplace_back(p, p + q->itemSize);
  }
  q->cv.notify_all();
  return pdPASS;
}

BaseType_t xQueueOverwrite(QueueHandle_t q, const void* item) {
  if (!q) return pdFAIL;
  {
    std::lock_guard<std::mutex> lk(q->m);
    q->items.clear();
    const auto* p = static_cast<const uint8_t*>(item);
    q->items.emplace_back(p, p + q->itemSize);
  }
  q->cv.notify_all();
  return pdPASS;
}

static BaseType_t queueGet(QueueHandle_t q, void* item, TickType_t ticks, bool remove) {
  if (!q) return pdFALSE;
  if (q->kind != 0) {
    // A semaphore viewed as a queue of zero-size items (RenderLock::peek).
    if (remove) return xSemaphoreTake(q, ticks);
    std::unique_lock<std::mutex> lk(q->m);
    return waitUntil(q->cv, lk, ticks, [q] { return q->count > 0; }) ? pdTRUE : pdFALSE;
  }
  std::unique_lock<std::mutex> lk(q->m);
  if (!waitUntil(q->cv, lk, ticks, [q] { return !q->items.empty(); })) return pdFALSE;
  if (item) memcpy(item, q->items.front().data(), q->itemSize);
  if (remove) q->items.pop_front();
  lk.unlock();
  q->cv.notify_all();
  return pdTRUE;
}

BaseType_t xQueueReceive(QueueHandle_t q, void* item, TickType_t ticks) { return queueGet(q, item, ticks, true); }
BaseType_t xQueuePeek(QueueHandle_t q, void* item, TickType_t ticks) { return queueGet(q, item, ticks, false); }

BaseType_t xQueueReset(QueueHandle_t q) {
  if (!q) return pdFAIL;
  {
    std::lock_guard<std::mutex> lk(q->m);
    q->items.clear();
  }
  q->cv.notify_all();
  return pdPASS;
}

UBaseType_t uxQueueMessagesWaiting(QueueHandle_t q) {
  if (!q) return 0;
  std::lock_guard<std::mutex> lk(q->m);
  return static_cast<UBaseType_t>(q->items.size());
}

void vQueueDelete(QueueHandle_t q) { delete q; }
