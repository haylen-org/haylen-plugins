#include "WindowsWorker.hpp"

#include <utility>

#include <mfapi.h>
#include <roapi.h>

namespace device_camera_plugin {

WindowsWorker::WindowsWorker() : ending(CreateEventExW(nullptr, nullptr, CREATE_EVENT_MANUAL_RESET, EVENT_ALL_ACCESS)), thread(&WindowsWorker::run, this) {}

void WindowsWorker::post(std::function<void()> job) {
    {
        const std::lock_guard<std::mutex> guard(mutex);
        jobs.push_back(std::move(job));
    }
    wake.notify_one();
}

void WindowsWorker::end(std::function<void()> last) {
    {
        const std::lock_guard<std::mutex> guard(mutex);
        jobs.clear();
        jobs.push_back(std::move(last));
        ended = true;
    }
    SetEvent(ending.Get());
    wake.notify_one();
    thread.join();
}

HANDLE WindowsWorker::getEnding() const {
    return ending.Get();
}

bool WindowsWorker::isEnding() const {
    return WaitForSingleObject(ending.Get(), 0) == WAIT_OBJECT_0;
}

void WindowsWorker::run() {
    const Microsoft::WRL::Wrappers::RoInitializeWrapper apartment(RO_INIT_MULTITHREADED);
    MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET);
    for (;;) {
        std::function<void()> job;
        {
            std::unique_lock<std::mutex> guard(mutex);
            wake.wait(guard, [this] { return ended || !jobs.empty(); });
            if (jobs.empty()) {
                break;
            }
            job = std::move(jobs.front());
            jobs.pop_front();
        }
        job();
    }
    MFShutdown();
}

} // namespace device_camera_plugin
