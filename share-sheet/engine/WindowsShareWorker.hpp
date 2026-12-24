#pragma once

#include <windows.h>

#include <winrt/Windows.Foundation.h>

#include <array>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

namespace share_sheet_plugin {

// A thread of the plugin that runs its jobs in order, in the multithreaded apartment, where a job may wait for an asynchronous operation of the Windows Runtime. It lives as long as the plugin.
class WindowsShareWorker final {
  public:
    WindowsShareWorker();
    WindowsShareWorker(const WindowsShareWorker&) = delete;
    WindowsShareWorker& operator=(const WindowsShareWorker&) = delete;

    // Runs the jobs that wait and then ends the thread.
    ~WindowsShareWorker();

    void post(std::function<void()> job);

    // Waits on the thread for an asynchronous operation and returns its result, or cancels it and throws `hresult_canceled` once the thread ends.
    template <typename Operation> auto finish(const Operation& operation) const {
        // The handler shares the event, since it may run after a wait that the end of the thread cut short.
        const auto finished = std::make_shared<winrt::handle>(winrt::check_pointer(CreateEventExW(nullptr, nullptr, CREATE_EVENT_MANUAL_RESET, EVENT_ALL_ACCESS)));
        operation.Completed([finished](const auto&, winrt::Windows::Foundation::AsyncStatus) { SetEvent(finished->get()); });

        const std::array<HANDLE, 2> events{finished->get(), ending.get()};
        if (WaitForMultipleObjects(static_cast<DWORD>(events.size()), events.data(), FALSE, INFINITE) != WAIT_OBJECT_0) {
            operation.Cancel();
            throw winrt::hresult_canceled();
        }
        return operation.GetResults();
    }

  private:
    void run();

    std::mutex mutex;
    std::condition_variable wake;
    std::deque<std::function<void()>> jobs;
    winrt::handle ending;
    bool ended = false;
    std::thread thread;
};

} // namespace share_sheet_plugin
