#pragma once

#include <array>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#include <windows.h>

#include <winrt/Windows.Foundation.h>

#include "BluetoothFailure.hpp"

namespace bluetooth_plugin {

// A thread of the plugin that runs its jobs in order, at once or once their delay passed, in the multithreaded apartment, where a job may wait for an asynchronous operation of the Windows Runtime. It lives as long as the plugin, and a callback of the Windows Runtime that posts a job later reaches no thread.
class WindowsBluetoothWorker final {
  public:
    using Clock = std::chrono::steady_clock;

    WindowsBluetoothWorker();
    WindowsBluetoothWorker(const WindowsBluetoothWorker&) = delete;
    WindowsBluetoothWorker& operator=(const WindowsBluetoothWorker&) = delete;
    ~WindowsBluetoothWorker();

    void post(std::function<void()> job);
    void postAfter(Clock::duration delay, std::function<void()> job);

    // Drops the jobs that wait, runs `last` on the thread after the job that runs and waits for the end of the thread.
    void end(std::function<void()> last);

    // Waits on the thread for an asynchronous operation and returns its result, or cancels it and throws a failure once the thread ends.
    template <typename Operation> auto finish(const Operation& operation) const {
        // The handler shares the event, since it may run after a wait that the end of the thread cut short.
        const auto finished = std::make_shared<winrt::handle>(winrt::check_pointer(CreateEventExW(nullptr, nullptr, CREATE_EVENT_MANUAL_RESET, EVENT_ALL_ACCESS)));
        operation.Completed([finished](const auto&, winrt::Windows::Foundation::AsyncStatus) { SetEvent(finished->get()); });

        const std::array<HANDLE, 2> events{finished->get(), ending.get()};
        if (WaitForMultipleObjects(static_cast<DWORD>(events.size()), events.data(), FALSE, INFINITE) != WAIT_OBJECT_0) {
            operation.Cancel();
            throw BluetoothFailure{"cancelled", "The app ended."};
        }
        return operation.GetResults();
    }

  private:
    void run();

    std::mutex mutex;
    std::condition_variable wake;
    std::multimap<Clock::time_point, std::function<void()>> jobs;
    winrt::handle ending;
    bool ended = false;
    std::thread thread;
};

} // namespace bluetooth_plugin
