#include "WindowsShareWorker.hpp"

#include <roapi.h>
#include <wrl/wrappers/corewrappers.h>

#include <utility>

namespace share_sheet_plugin {

WindowsShareWorker::WindowsShareWorker() : ending(winrt::check_pointer(CreateEventExW(nullptr, nullptr, CREATE_EVENT_MANUAL_RESET, EVENT_ALL_ACCESS))), thread(&WindowsShareWorker::run, this) {}

WindowsShareWorker::~WindowsShareWorker() {
    {
        const std::scoped_lock lock(mutex);
        ended = true;
    }
    SetEvent(ending.get());
    wake.notify_one();
    thread.join();
}

void WindowsShareWorker::post(std::function<void()> job) {
    {
        const std::scoped_lock lock(mutex);
        jobs.push_back(std::move(job));
    }
    wake.notify_one();
}

void WindowsShareWorker::run() {
    const Microsoft::WRL::Wrappers::RoInitializeWrapper apartment(RO_INIT_MULTITHREADED);
    for (;;) {
        std::function<void()> job;
        {
            std::unique_lock lock(mutex);
            wake.wait(lock, [this] { return ended || !jobs.empty(); });
            if (jobs.empty()) {
                return;
            }
            job = std::move(jobs.front());
            jobs.pop_front();
        }
        job();
    }
}

} // namespace share_sheet_plugin
