#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace push_notifications_plugin {

// A thread of the plugin that runs its jobs in order, in the multithreaded apartment, where the push channel of Windows works. It lives as long as the plugin.
class PushNotificationsWorker final {
  public:
    PushNotificationsWorker();
    PushNotificationsWorker(const PushNotificationsWorker&) = delete;
    PushNotificationsWorker& operator=(const PushNotificationsWorker&) = delete;

    // Waits for every job, so the end of a subscription that the app asked for right before it ended still reaches Windows.
    ~PushNotificationsWorker();

    void post(std::function<void()> job);

  private:
    void run();

    std::mutex mutex;
    std::condition_variable wake;
    std::deque<std::function<void()>> jobs;
    bool ended = false;
    std::thread thread;
};

} // namespace push_notifications_plugin
