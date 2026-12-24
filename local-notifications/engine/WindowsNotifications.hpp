#pragma once

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.UI.Notifications.h>

#include "LocalNotificationsBridge.hpp"
#include "NotificationsWorker.hpp"

namespace local_notifications_plugin {

// The desktop half of the Local Notifications plugin on Windows, which schedules the toasts of the app with `Windows.UI.Notifications`, called with C++/WinRT, and Windows keeps them while the app is closed. A desktop app shows toasts only under the AppUserModelID of a shortcut of the Start menu, and Windows hands the tap on a toast to the COM class that the shortcut names as its toast activator, starting the app for it when the app is closed. The installer of the app creates the shortcut and registers the class, and the plugin checks both and hands the class to the process part, which sends the taps. An app that another app embeds has no process part of its own, since a tap on its toasts starts the app that the installer put on the computer. The handlers run on the frame thread and hand their work to a thread of the plugin in the multithreaded apartment.
class WindowsNotifications final {
  public:
    static constexpr std::array<std::string_view, 8> kMethods{"local-notifications.configure", "local-notifications.schedule", "local-notifications.cancel", "local-notifications.cancelAll", "local-notifications.pending", "local-notifications.delivered", "local-notifications.permission", "local-notifications.requestPermission"};

    // The services that the engine part hands the plugin.
    struct Services {
        HaylenObject log{};
        // The service of `WindowsNotificationsProcess`, without a table in an embedded app.
        HaylenObject taps{};
    };

    WindowsNotifications(LocalNotificationsBridge value, const Services& found);
    WindowsNotifications(const WindowsNotifications&) = delete;
    WindowsNotifications& operator=(const WindowsNotifications&) = delete;

    void handle(const HaylenPlatformNativeCallsCall& call);
    // Every call answers once Windows did its work, which no cancel of the app shortens.
    void cancel(std::uint64_t call) const;

  private:
    using Json = nlohmann::json;
    using ToastNotifier = winrt::Windows::UI::Notifications::ToastNotifier;
    using XmlDocument = winrt::Windows::Data::Xml::Dom::XmlDocument;

    // A failure that a call answers with its code, its sentence and its data, which is null when it has none.
    struct Failure {
        std::string code;
        std::string message;
        Json data;
    };

    // The group of every toast of the plugin, so the plugin cancels only its own.
    static constexpr wchar_t kGroup[] = L"notifications";
    static constexpr std::string_view kNoShortcut = "The app has no shortcut of the Start menu with its AppUserModelID and its toast activator, which the notifications of Windows need.";
    static constexpr std::string_view kRefused = "Windows does not let the app show notifications.";

    [[nodiscard]] static std::string write(const Json& value);
    [[nodiscard]] static std::string text(const Json& params, const char* key);
    [[nodiscard]] static std::wstring executableName();
    [[nodiscard]] static std::wstring escapeXml(std::string_view text);
    [[nodiscard]] static double now();
    [[nodiscard]] static double dateOf(const Json& notification);
    [[nodiscard]] static Json launchOf(const XmlDocument& content);
    [[nodiscard]] static Json list(std::vector<Json> notifications);
    [[nodiscard]] static std::string state(const ToastNotifier& notifier);

    void run(std::uint64_t call, const std::string& name, const std::string& paramsJson);
    [[nodiscard]] Json dispatch(const std::string& name, const Json& params);
    void configure(const Json& params);

    // Looks for the shortcut of the app and its toast activator once, and hands the activator to the process part for the taps.
    void check();

    // Returns what the project of the app lacks, which the log says once, or nothing for an app that is ready.
    [[nodiscard]] std::optional<Json> missing();

    [[nodiscard]] Json permission();
    [[nodiscard]] ToastNotifier ready();
    [[nodiscard]] Json schedule(const ToastNotifier& notifier, const Json& params);
    void cancelToast(const ToastNotifier& notifier, const std::string& id);
    void cancelAll(const ToastNotifier& notifier);
    [[nodiscard]] Json pending(const ToastNotifier& notifier);
    [[nodiscard]] Json delivered();

    void warn(const std::string& message) const;

    LocalNotificationsBridge bridge;
    Services services;
    std::wstring identifier;
    bool isChecked = false;
    bool isReady = false;
    bool logged = false;

    // The thread of the plugin, which ends before the state that its jobs use.
    NotificationsWorker worker;
};

} // namespace local_notifications_plugin
