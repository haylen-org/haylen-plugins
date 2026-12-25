#include "PushNotificationsWorker.hpp"

#include <windows.h>

#include <roapi.h>
#include <wrl/wrappers/corewrappers.h>

#include <utility>

namespace push_notifications_plugin {

PushNotificationsWorker::PushNotificationsWorker() : thread(&PushNotificationsWorker::run, this) {}

PushNotificationsWorker::~PushNotificationsWorker() {
    {
        const std::lock_guard<std::mutex> guard(mutex);
        ended = true;
    }
    wake.notify_one();
    thread.join();
}

void PushNotificationsWorker::post(std::function<void()> job) {
    {
        const std::lock_guard<std::mutex> guard(mutex);
        jobs.push_back(std::move(job));
    }
    wake.notify_one();
}

void PushNotificationsWorker::run() {
    const Microsoft::WRL::Wrappers::RoInitializeWrapper apartment(RO_INIT_MULTITHREADED);
    for (;;) {
        std::function<void()> job;
        {
            std::unique_lock<std::mutex> guard(mutex);
            wake.wait(guard, [this] { return ended || !jobs.empty(); });
            if (jobs.empty()) {
                return;
            }
            job = std::move(jobs.front());
            jobs.pop_front();
        }
        job();
    }
}

} // namespace push_notifications_plugin
