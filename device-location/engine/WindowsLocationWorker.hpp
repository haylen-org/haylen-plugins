#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

#include <windows.h>

#include <wrl/wrappers/corewrappers.h>

namespace device_location_plugin {

// A thread of the plugin that runs its jobs in order, in the multithreaded apartment of COM, where the Windows Runtime works. It lives as long as the plugin, and a callback of the Windows Runtime that posts a job later reaches no thread.
class WindowsLocationWorker final {
  public:
    WindowsLocationWorker();
    WindowsLocationWorker(const WindowsLocationWorker&) = delete;
    WindowsLocationWorker& operator=(const WindowsLocationWorker&) = delete;
    ~WindowsLocationWorker();

    void post(std::function<void()> job);

    // Drops the jobs that wait, runs `last` on the thread after the job that runs and waits for the end of the thread.
    void end(std::function<void()> last);

    // The event that `end` sets, which ends the wait of a job for the person or the system.
    [[nodiscard]] HANDLE getEnding() const;

  private:
    void run();

    std::mutex mutex;
    std::condition_variable wake;
    std::deque<std::function<void()>> jobs;
    Microsoft::WRL::Wrappers::Event ending;
    bool ended = false;
    std::thread thread;
};

} // namespace device_location_plugin
