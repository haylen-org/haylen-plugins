#include "WindowsBluetoothWorker.hpp"

#include <roapi.h>
#include <wrl/wrappers/corewrappers.h>

#include <utility>

namespace bluetooth_plugin {

WindowsBluetoothWorker::WindowsBluetoothWorker() : ending(winrt::check_pointer(CreateEventExW(nullptr, nullptr, CREATE_EVENT_MANUAL_RESET, EVENT_ALL_ACCESS))), thread(&WindowsBluetoothWorker::run, this) {}

WindowsBluetoothWorker::~WindowsBluetoothWorker() {
    end({});
}

void WindowsBluetoothWorker::post(std::function<void()> job) {
    postAfter(Clock::duration::zero(), std::move(job));
}

void WindowsBluetoothWorker::postAfter(Clock::duration delay, std::function<void()> job) {
    {
        const std::lock_guard<std::mutex> guard(mutex);
        if (ended) {
            return;
        }
        jobs.emplace(Clock::now() + delay, std::move(job));
    }
    wake.notify_one();
}

void WindowsBluetoothWorker::end(std::function<void()> last) {
    {
        const std::lock_guard<std::mutex> guard(mutex);
        if (ended) {
            return;
        }
        ended = true;
        jobs.clear();
        if (last) {
            jobs.emplace(Clock::now(), std::move(last));
        }
    }
    SetEvent(ending.get());
    wake.notify_one();
    thread.join();
}

void WindowsBluetoothWorker::run() {
    const Microsoft::WRL::Wrappers::RoInitializeWrapper apartment(RO_INIT_MULTITHREADED);
    for (;;) {
        std::function<void()> job;
        {
            std::unique_lock<std::mutex> guard(mutex);
            while (!jobs.empty() && jobs.begin()->first > Clock::now()) {
                const Clock::time_point due = jobs.begin()->first;
                wake.wait_until(guard, due);
            }
            if (jobs.empty()) {
                if (ended) {
                    return;
                }
                wake.wait(guard);
                continue;
            }
            job = std::move(jobs.begin()->second);
            jobs.erase(jobs.begin());
        }
        job();
    }
}

} // namespace bluetooth_plugin
