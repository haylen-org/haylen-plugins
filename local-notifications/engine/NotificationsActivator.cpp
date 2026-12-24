#include "NotificationsActivator.hpp"

#include <utility>

namespace local_notifications_plugin {

NotificationsActivator::Factory::Factory(LocalNotificationsBridge value) : bridge(std::move(value)) {}

HRESULT __stdcall NotificationsActivator::Factory::CreateInstance(IUnknown* outer, REFIID interfaceId, void** object) noexcept {
    *object = nullptr;
    if (outer != nullptr) {
        return CLASS_E_NOAGGREGATION;
    }
    return winrt::make<NotificationsActivator>(bridge).as<IUnknown>()->QueryInterface(interfaceId, object);
}

HRESULT __stdcall NotificationsActivator::Factory::LockServer(BOOL) noexcept {
    return S_OK;
}

NotificationsActivator::NotificationsActivator(LocalNotificationsBridge value) : bridge(std::move(value)) {}

HRESULT __stdcall NotificationsActivator::Activate(LPCWSTR, LPCWSTR invokedArgs, const NOTIFICATION_USER_INPUT_DATA*, ULONG) noexcept {
    using Json = LocalNotificationsBridge::Json;
    if (invokedArgs == nullptr) {
        return S_OK;
    }

    const Json notification = Json::parse(winrt::to_string(invokedArgs), nullptr, false);
    const auto id = notification.find("id");
    if (!notification.is_object() || id == notification.end() || !id->is_string()) {
        return S_OK;
    }

    const auto data = notification.find("data");
    bridge.emitRetained("local-notifications.opened", {{"id", *id}, {"data", data != notification.end() ? *data : Json(nullptr)}});
    return S_OK;
}

} // namespace local_notifications_plugin
