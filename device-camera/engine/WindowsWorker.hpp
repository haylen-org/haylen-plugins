#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

#include <windows.h>

#include <wrl/wrappers/corewrappers.h>

namespace device_camera_plugin {

// A thread of the plugin that runs its jobs in order, in the multithreaded apartment of COM, where Media Foundation, WIC and the Windows Runtime work. It lives as long as the camera of its engine.
class WindowsWorker final {
  public:
    WindowsWorker();

    WindowsWorker(const WindowsWorker&) = delete;
    WindowsWorker& operator=(const WindowsWorker&) = delete;

    void post(std::function<void()> job);

    // Drops the jobs that wait, cuts the wait for the person or the system short, runs `last` after the job that runs and waits for the end of the thread.
    void end(std::function<void()> last);

    // The event that `end` sets, which ends the wait of a job.
    [[nodiscard]] HANDLE getEnding() const;
    [[nodiscard]] bool isEnding() const;

  private:
    void run();

    std::mutex mutex;
    std::condition_variable wake;
    std::deque<std::function<void()>> jobs;
    Microsoft::WRL::Wrappers::Event ending;
    bool ended = false;
    std::thread thread;
};

} // namespace device_camera_plugin
