#include "WindowsLocationWorker.hpp"

#include <utility>

#include <roapi.h>

namespace device_location_plugin {

WindowsLocationWorker::WindowsLocationWorker() : ending(CreateEventExW(nullptr, nullptr, CREATE_EVENT_MANUAL_RESET, EVENT_ALL_ACCESS)), thread(&WindowsLocationWorker::run, this) {}

WindowsLocationWorker::~WindowsLocationWorker() {
    end({});
}

void WindowsLocationWorker::post(std::function<void()> job) {
    {
        const std::lock_guard guard(mutex);
        if (ended) {
            return;
        }
        jobs.push_back(std::move(job));
    }
    wake.notify_one();
}

void WindowsLocationWorker::end(std::function<void()> last) {
    {
        const std::lock_guard guard(mutex);
        if (ended) {
            return;
        }
        ended = true;
        jobs.clear();
        if (last) {
            jobs.push_back(std::move(last));
        }
    }
    SetEvent(ending.Get());
    wake.notify_one();
    thread.join();
}

HANDLE WindowsLocationWorker::getEnding() const {
    return ending.Get();
}

void WindowsLocationWorker::run() {
    const Microsoft::WRL::Wrappers::RoInitializeWrapper apartment(RO_INIT_MULTITHREADED);
    for (;;) {
        std::function<void()> job;
        {
            std::unique_lock guard(mutex);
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

} // namespace device_location_plugin
