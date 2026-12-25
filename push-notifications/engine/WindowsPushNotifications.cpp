#include "WindowsPushNotifications.hpp"

#include <appmodel.h>

#include <exception>
#include <utility>

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.UI.Notifications.h>

#include "PushNotificationsLink.hpp"

namespace push_notifications_plugin {

using winrt::Windows::Foundation::AsyncStatus;
using winrt::Windows::Networking::PushNotifications::PushNotificationChannelManager;
using winrt::Windows::Networking::PushNotifications::PushNotificationType;
using winrt::Windows::Storage::ApplicationData;

WindowsPushNotifications::WindowsPushNotifications(PushNotificationsBridge value) : bridge(std::move(value)) {
    worker.emplace();
}

// The jobs that wait still run, while a request for a channel gives up, and then no message reaches the plugin anymore.
WindowsPushNotifications::~WindowsPushNotifications() {
    ending = true;
    // clang-format off
    worker->post([this] {
        if (channel) {
            channel->PushNotificationReceived(listening);
        }
        channel.reset();
    });
    // clang-format on
    worker.reset();
}

void WindowsPushNotifications::handle(const HaylenPlatformNativeCallsCall& call) {
    const std::uint64_t id = call.id;
    std::string name = std::string(call.method.data, call.method.size).substr(std::string_view("push-notifications.").size());
    std::string params(call.params.data, call.params.size);
    // clang-format off
    worker->post([this, id, name = std::move(name), params = std::move(params)] {
        run(id, name, params);
    });
    // clang-format on
}

bool WindowsPushNotifications::hasPackage() {
    UINT32 length = 0;
    return GetCurrentPackageFullName(&length, nullptr) != APPMODEL_ERROR_NO_PACKAGE;
}

void WindowsPushNotifications::requirePackage() {
    if (hasPackage()) {
        return;
    }

    const Json package = {{"kind", "package"}, {"name", "msix"}, {"file", "haylen.json"}, {"snippet", "haylen app package <app> --target windows --format msix"}};
    throw Failure{"unsupported", "Windows sends push notifications only to an app with a package identity. Package the app with \"haylen app package <app> --target windows --format msix\" and run the app that the package installs.", {{"missing", Json::array({package})}}};
}

bool WindowsPushNotifications::isInFront() {
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

std::string WindowsPushNotifications::textOf(const XmlDocument& toast, std::uint32_t index) {
    const auto texts = toast.GetElementsByTagName(L"text");
    return index < texts.Length() ? winrt::to_string(texts.Item(index).InnerText()) : std::string();
}

// The message of a toast is the one of its link, with the texts that it shows where the link names none.
WindowsPushNotifications::Json WindowsPushNotifications::readToast(const XmlDocument& toast) {
    const std::string launch = winrt::to_string(toast.DocumentElement().GetAttribute(L"launch"));
    Json message = PushNotificationsLink::read(launch).value_or(Json::object());
    message.emplace("title", textOf(toast, 0));
    message.emplace("body", textOf(toast, 1));
    message.emplace("data", Json::object());
    message["silent"] = false;
    return message;
}

// A raw notification holds the data of the app as JSON, and any other text reaches the app as it is.
WindowsPushNotifications::Json WindowsPushNotifications::readRaw(const std::string& content) {
    const Json data = Json::parse(content, nullptr, false);
    return {{"data", data.is_discarded() ? Json(content) : data}, {"silent", true}};
}

// Windows calls it on a thread of its own while the app runs. A toast that arrives while another app is in front shows and stays out of the app, as on the other platforms, until the person taps it.
void WindowsPushNotifications::receive(const PushNotificationsBridge& bridge, bool showsInForeground, const Received& received) {
    if (received.NotificationType() == PushNotificationType::Raw) {
        bridge.emit("push-notifications.received", readRaw(winrt::to_string(received.RawNotification().Content())));
        return;
    }
    if (received.NotificationType() != PushNotificationType::Toast || !isInFront()) {
        return;
    }

    bridge.emit("push-notifications.received", readToast(received.ToastNotification().Content()));
    received.Cancel(!showsInForeground);
}

// Answers a call on the thread of the plugin, where every failure becomes an answer, since no exception may leave the thread.
void WindowsPushNotifications::run(std::uint64_t call, const std::string& name, const std::string& paramsJson) {
    try {
        bridge.succeed(call, dispatch(name, Json::parse(paramsJson, nullptr, false)));
    } catch (const Failure& failure) {
        bridge.fail(call, failure.message, failure.code, failure.data);
    } catch (const winrt::hresult_error& error) {
        bridge.fail(call, "The Windows Push Notification Services refused the call: " + winrt::to_string(error.message()), "unavailable");
    } catch (const std::exception& error) {
        bridge.fail(call, error.what(), "failed");
    }
}

WindowsPushNotifications::Json WindowsPushNotifications::dispatch(const std::string& name, const Json& params) {
    if (name == "subscribe") {
        return subscribe();
    }
    if (name == "unsubscribe") {
        unsubscribe();
    } else if (name == "configure") {
        configure(params);
    } else {
        open(params);
    }
    return Json::object();
}

// The Lua API sends the settings of the app as it loads. A channel expires after thirty days, so every start of a subscribed app asks for one again.
void WindowsPushNotifications::configure(const Json& params) {
    showsInForeground = params.value("showInForeground", true);
    if (hasPackage() && ApplicationData::Current().LocalSettings().Values().HasKey(kSubscribed)) {
        static_cast<void>(subscribe());
    }
}

WindowsPushNotifications::Json WindowsPushNotifications::subscribe() {
    requirePackage();
    const Channel requested = requestChannel();
    closeChannel();
    channel = requested;
    // clang-format off
    listening = channel->PushNotificationReceived([replies = bridge, shows = showsInForeground](const Channel&, const Received& received) {
        receive(replies, shows, received);
    });
    // clang-format on
    ApplicationData::Current().LocalSettings().Values().Insert(kSubscribed, winrt::box_value(true));

    const auto expiry = winrt::clock::to_sys(channel->ExpirationTime()).time_since_epoch();
    const Json subscription = {{"service", "wns"}, {"token", winrt::to_string(channel->Uri())}, {"expiresAt", std::chrono::duration_cast<std::chrono::seconds>(expiry).count()}};
    bridge.emit("push-notifications.subscribed", subscription);
    return subscription;
}

WindowsPushNotifications::Channel WindowsPushNotifications::requestChannel() const {
    const auto request = PushNotificationChannelManager::CreatePushNotificationChannelForApplicationAsync();
    const auto deadline = std::chrono::steady_clock::now() + kLongestWait;
    while (request.wait_for(kStep) == AsyncStatus::Started) {
        if (ending || std::chrono::steady_clock::now() > deadline) {
            request.Cancel();
            throw Failure{"unavailable", "The Windows Push Notification Services gave the app no channel in time.", nullptr};
        }
    }
    return request.GetResults();
}

// Drops the channel of this run, which stays valid at the service, since Windows hands every request the same one until it expires.
void WindowsPushNotifications::closeChannel() {
    if (channel) {
        channel->PushNotificationReceived(listening);
        channel.reset();
    }
}

// Closes the channel at the service, so its address no longer reaches the app.
void WindowsPushNotifications::unsubscribe() {
    requirePackage();
    ApplicationData::Current().LocalSettings().Values().TryRemove(kSubscribed);
    const Channel closing = channel ? *channel : requestChannel();
    closeChannel();
    closing.Close();
}

// The tap on a toast opens the app with its link, which the Lua API hands over, and every other link belongs to the app.
void WindowsPushNotifications::open(const Json& params) const {
    std::optional<Json> message = PushNotificationsLink::read(params.value("url", std::string()));
    if (!message) {
        return;
    }
    message->emplace("data", Json::object());
    (*message)["silent"] = false;
    bridge.emit("push-notifications.opened", *message);
}

} // namespace push_notifications_plugin
