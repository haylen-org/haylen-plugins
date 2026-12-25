#pragma once

#include <windows.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Networking.PushNotifications.h>

#include "PushNotificationsBridge.hpp"
#include "PushNotificationsWorker.hpp"
#include "haylen/contract/c/HaylenPlatform.h"

namespace push_notifications_plugin {

// The push channel of the app on Windows, built on the Windows Push Notification Services through `Windows.Networking.PushNotifications`, called with C++/WinRT. Windows gives a channel only to an app with a package identity, which the MSIX package brings. It shows the toasts of the server itself, and the plugin hears each one while the app is in front. The handlers run on the frame thread and hand their work to a thread of the plugin in the multithreaded apartment.
class WindowsPushNotifications final {
  public:
    static constexpr std::array<std::string_view, 4> kMethods{"push-notifications.configure", "push-notifications.subscribe", "push-notifications.unsubscribe", "push-notifications.open"};

    explicit WindowsPushNotifications(PushNotificationsBridge value);
    WindowsPushNotifications(const WindowsPushNotifications&) = delete;
    WindowsPushNotifications& operator=(const WindowsPushNotifications&) = delete;
    ~WindowsPushNotifications();

    void handle(const HaylenPlatformNativeCallsCall& call);

  private:
    using Json = nlohmann::json;
    using XmlDocument = winrt::Windows::Data::Xml::Dom::XmlDocument;
    using Channel = winrt::Windows::Networking::PushNotifications::PushNotificationChannel;
    using Received = winrt::Windows::Networking::PushNotifications::PushNotificationReceivedEventArgs;

    // A call that fails with a code and the data of what the app lacks.
    struct Failure {
        std::string code{};
        std::string message{};
        Json data{};
    };

    // The setting of the package that tells the next start that the app is subscribed.
    static constexpr std::wstring_view kSubscribed = L"push-notifications.subscribed";

    // Windows asks its service for the channel, and the end of the app waits for the thread of the plugin at most one of its steps.
    static constexpr std::chrono::seconds kLongestWait{30};
    static constexpr std::chrono::milliseconds kStep{50};

    [[nodiscard]] static bool hasPackage();
    static void requirePackage();
    [[nodiscard]] static bool isInFront();
    [[nodiscard]] static std::string textOf(const XmlDocument& toast, std::uint32_t index);
    [[nodiscard]] static Json readToast(const XmlDocument& toast);
    [[nodiscard]] static Json readRaw(const std::string& content);
    static void receive(const PushNotificationsBridge& bridge, bool showsInForeground, const Received& received);

    void run(std::uint64_t call, const std::string& name, const std::string& paramsJson);
    [[nodiscard]] Json dispatch(const std::string& name, const Json& params);
    void configure(const Json& params);
    [[nodiscard]] Json subscribe();
    [[nodiscard]] Channel requestChannel() const;
    void unsubscribe();
    void open(const Json& params) const;
    void closeChannel();

    PushNotificationsBridge bridge;
    bool showsInForeground = true;
    std::optional<Channel> channel;
    winrt::event_token listening{};
    std::atomic<bool> ending = false;

    // The thread of the plugin, which ends before the state that its jobs use.
    std::optional<PushNotificationsWorker> worker;
};

} // namespace push_notifications_plugin
