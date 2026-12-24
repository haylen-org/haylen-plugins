#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace local_notifications_plugin {

// A thread of the plugin that runs its jobs in order, in the multithreaded apartment, where the notifier of Windows and COM work. It lives as long as the plugin.
class NotificationsWorker final {
  public:
    NotificationsWorker();
    NotificationsWorker(const NotificationsWorker&) = delete;
    NotificationsWorker& operator=(const NotificationsWorker&) = delete;

    // Waits for every job, since a notification that the app scheduled right before it ended still shows.
    ~NotificationsWorker();

    void post(std::function<void()> job);

  private:
    void run();

    std::mutex mutex;
    std::condition_variable wake;
    std::deque<std::function<void()>> jobs;
    bool ended = false;
    std::thread thread;
};

} // namespace local_notifications_plugin
