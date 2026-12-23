#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <dbus/dbus.h>
#include <nlohmann/json.hpp>

#include "LocalNotificationsBridge.hpp"

namespace local_notifications {

// The desktop half of the Local Notifications plugin on Linux, which shows notifications through the notification server of the session bus, `org.freedesktop.Notifications`, and sends the taps and the closes of the person as the events `local-notifications.activated` and `local-notifications.closed`. The Lua module `local-notifications.linux` waits for the notifications that the app schedules and calls `local-notifications.show` when each one is due. One thread of the plugin does all the work with the bus, so the frame thread never waits for the server: the handlers queue their work for it, and it answers the calls once the server replied.
class LinuxNotifications final {
  public:
    static constexpr std::array<std::string_view, 5> kMethods{"local-notifications.show", "local-notifications.showSilent", "local-notifications.close", "local-notifications.permission", "local-notifications.requestPermission"};

    // Connects the plugin to the session bus. The plugin lives as long as the process, since its thread of the bus may reach it until the process ends.
    explicit LinuxNotifications(LocalNotificationsBridge value);
    LinuxNotifications(const LinuxNotifications&) = delete;
    LinuxNotifications& operator=(const LinuxNotifications&) = delete;

    void handle(const HaylenPlatformNativeCallsCall& call);
    // Every call answers once the server replied, which no cancel of the app shortens.
    void cancel(std::uint64_t call) const;

  private:
    using Json = nlohmann::json;
    using Message = std::unique_ptr<DBusMessage, decltype(&dbus_message_unref)>;

    enum class Work { Show, ShowSilent, Close, Permission };

    // The work that a handler hands the thread of the bus, with copies of the texts of the call.
    struct Job {
        LinuxNotifications* owner;
        Work work;
        std::uint64_t call;
        std::string title;
        std::string body;
        std::string appName;
        std::string desktopEntry;
        dbus_uint32_t serverId;
    };

    static constexpr const char* kService = "org.freedesktop.Notifications";
    static constexpr const char* kPath = "/org/freedesktop/Notifications";
    static constexpr const char* kMatch = "type='signal',interface='org.freedesktop.Notifications'";

    // The milliseconds that the thread of the bus waits for a message before it looks at its queue again.
    static constexpr int kPollMilliseconds = 50;

    // The milliseconds that a call to the server may take before it fails.
    static constexpr int kReplyMilliseconds = 5000;

    void handleShow(std::uint64_t call, Work work, std::span<const HaylenBytes> buffers);
    void handleClose(std::uint64_t call, std::string_view paramsJson);
    void handlePermission(std::uint64_t call);
    static void replied(DBusPendingCall* pending, void* user);
    static void releaseJob(void* user);
    static DBusHandlerResult filter(DBusConnection* connection, DBusMessage* message, void* user);

    [[nodiscard]] static std::string write(const Json& value);
    [[nodiscard]] static Message notifyMessage(const Job& job);
    [[nodiscard]] static Message messageOf(const Job& job);

    void connect();
    void loop();
    [[nodiscard]] std::unique_ptr<Job> newJob(Work work, std::uint64_t call);
    void enqueue(std::unique_ptr<Job> job);
    void run(std::unique_ptr<Job> job);
    void answer(const Job& job, DBusMessage* reply);
    void succeed(std::uint64_t call, const Json& result) const;
    void fail(std::uint64_t call, std::string_view message, std::string_view code) const;
    void failJob(const Job& job, const std::string& message) const;
    void emit(const char* event, const Json& payload) const;

    LocalNotificationsBridge bridge;
    DBusConnection* bus = nullptr;
    std::string busFailure;
    std::mutex lock;
    std::vector<std::unique_ptr<Job>> queue;
};

} // namespace local_notifications
