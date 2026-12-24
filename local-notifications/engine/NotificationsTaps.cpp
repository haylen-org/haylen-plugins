#include "NotificationsTaps.hpp"

#include <algorithm>
#include <thread>

#include <combaseapi.h>
#include <winrt/Windows.Foundation.h>

#include "LocalNotificationsBridge.hpp"
#include "NotificationsActivator.hpp"

namespace local_notifications_plugin {

// COM drops the classes of the multithreaded apartment with its last thread, and the thread of an engine part ends with its app, so the taps hold the apartment themselves.
NotificationsTaps::NotificationsTaps(HaylenObject nativeReplies) : replies(std::make_shared<LocalNotificationsReplies>(nativeReplies)) {
    winrt::check_hresult(CoIncrementMTAUsage(&apartment));
}

// COM takes a class back only from the apartment that registered it, and a new thread without an apartment of its own belongs to the multithreaded one.
NotificationsTaps::~NotificationsTaps() {
    replies->close();
    // clang-format off
    std::thread([this] {
        for (const Registration& registration : registrations) {
            CoRevokeClassObject(registration.cookie);
        }
    }).join();
    // clang-format on
    CoDecrementMTAUsage(apartment);
}

void NotificationsTaps::listen(const GUID& activator) {
    const bool known = std::ranges::any_of(registrations, [&activator](const Registration& registration) { return registration.activator == activator; });
    if (known) {
        return;
    }

    DWORD cookie = 0;
    const auto factory = winrt::make<NotificationsActivator::Factory>(LocalNotificationsBridge(replies));
    winrt::check_hresult(CoRegisterClassObject(activator, factory.as<IUnknown>().get(), CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &cookie));
    registrations.push_back({activator, cookie});
}

} // namespace local_notifications_plugin
