#pragma once

#include <windows.h>

#include <NotificationActivationCallback.h>

#include <winrt/Windows.Foundation.h>

#include "LocalNotificationsBridge.hpp"

namespace local_notifications_plugin {

// The COM class of the toast activator, whose `Activate` Windows calls with the launch arguments of the toast that the person tapped, the JSON of the notification that the plugin wrote. It sends the tap as `{id, data}`, retained, so the tap that started the app reaches the first listener.
struct NotificationsActivator : winrt::implements<NotificationsActivator, INotificationActivationCallback> {
    // The class factory that the plugin registers with COM for the class of the activator while the process runs.
    struct Factory : winrt::implements<Factory, IClassFactory> {
        explicit Factory(LocalNotificationsBridge value);

        HRESULT __stdcall CreateInstance(IUnknown* outer, REFIID interfaceId, void** object) noexcept final;
        HRESULT __stdcall LockServer(BOOL) noexcept final;

        LocalNotificationsBridge bridge;
    };

    explicit NotificationsActivator(LocalNotificationsBridge value);

    HRESULT __stdcall Activate(LPCWSTR, LPCWSTR invokedArgs, const NOTIFICATION_USER_INPUT_DATA*, ULONG) noexcept final;

    LocalNotificationsBridge bridge;
};

} // namespace local_notifications_plugin
