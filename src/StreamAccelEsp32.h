#pragma once
#include "StreamAccelParallel.h"
#if defined(ESP_PLATFORM)
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
namespace streamaccel {
// Optional explicit FreeRTOS adapter. Creates one worker and two semaphores.
// Not reentrant; begin/run/end from one owner task only.
class Esp32PairWorker {
public:
    Esp32PairWorker()=default;
    ~Esp32PairWorker(){end();}
    Esp32PairWorker(const Esp32PairWorker&)=delete;
    Esp32PairWorker& operator=(const Esp32PairWorker&)=delete;
    bool begin();
    void end();
    bool active() const {return task_!=nullptr;}
    static void execute(Job a,void* x,Job b,void* y,void* context);
private:
    static void worker(void*);
    TaskHandle_t task_=nullptr;
    SemaphoreHandle_t ready_=nullptr,done_=nullptr;
    Job job_=nullptr;
    void* arg_=nullptr;
};
}
#endif
