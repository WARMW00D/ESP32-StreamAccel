#include "StreamAccelEsp32.h"
#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
namespace streamaccel {
bool Esp32PairWorker::begin() {
    if(task_)return true;
#if defined(CONFIG_FREERTOS_UNICORE) && CONFIG_FREERTOS_UNICORE
    return false;
#else
    ready_=xSemaphoreCreateBinary();done_=xSemaphoreCreateBinary();
    if(ready_&&done_&&xTaskCreatePinnedToCore(worker,"sa_pair",3072,this,
                    uxTaskPriorityGet(nullptr),&task_,1-xPortGetCoreID())==pdPASS)
        return true;
    task_=nullptr;
    if(ready_)vSemaphoreDelete(ready_);
    if(done_)vSemaphoreDelete(done_);
    ready_=done_=nullptr;return false;
#endif
}
void Esp32PairWorker::worker(void* ptr) {
    auto& self=*static_cast<Esp32PairWorker*>(ptr);
    for(;;) {
        xSemaphoreTake(self.ready_,portMAX_DELAY);
        Job fn=self.job_;
        if(!fn) {
            // Owner waits for completion; no further access to owner state.
            xSemaphoreGive(self.done_);
            vTaskDelete(nullptr);
            return;
        }
        fn(self.arg_);
        xSemaphoreGive(self.done_);
    }
}
void Esp32PairWorker::end() {
    if(!task_)return;
    job_=nullptr;xSemaphoreGive(ready_);xSemaphoreTake(done_,portMAX_DELAY);
    task_=nullptr;
    vSemaphoreDelete(ready_);vSemaphoreDelete(done_);
    ready_=done_=nullptr;
}
void Esp32PairWorker::execute(Job a,void* x,Job b,void* y,void* context) {
    auto* w=static_cast<Esp32PairWorker*>(context);
    if(!w||!w->active()){a(x);b(y);return;}
    w->job_=b;w->arg_=y;xSemaphoreGive(w->ready_);
    a(x);xSemaphoreTake(w->done_,portMAX_DELAY);
}
}
#endif

