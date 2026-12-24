#include "NotificationsWorker.hpp"

#include <windows.h>

#include <roapi.h>
#include <wrl/wrappers/corewrappers.h>

#include <utility>

namespace local_notifications_plugin {

NotificationsWorker::NotificationsWorker() : thread(&NotificationsWorker::run, this) {}

NotificationsWorker::~NotificationsWorker() {
    {
        const std::lock_guard<std::mutex> guard(mutex);
        ended = true;
    }
    wake.notify_one();
    thread.join();
}

void NotificationsWorker::post(std::function<void()> job) {
    {
        const std::lock_guard<std::mutex> guard(mutex);
        jobs.push_back(std::move(job));
    }
    wake.notify_one();
}

void NotificationsWorker::run() {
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

} // namespace local_notifications_plugin
