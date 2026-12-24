#pragma once

#include <windows.h>

#include <memory>
#include <vector>

#include "LocalNotificationsReplies.hpp"
#include "haylen/contract/HaylenContract.h"

namespace local_notifications_plugin {

// The taps of the person on the toasts of the app, for as long as the process runs. It registers the toast activator of each app that asks for it with COM, which calls it on threads of its own, and each tap goes to the app as the retained event `local-notifications.opened`.
class NotificationsTaps final {
  public:
    explicit NotificationsTaps(HaylenObject nativeReplies);
    NotificationsTaps(const NotificationsTaps&) = delete;
    NotificationsTaps& operator=(const NotificationsTaps&) = delete;

    // Takes the activators back from COM, and a tap that still runs reaches nobody.
    ~NotificationsTaps();

    // Registers the class once, from the thread of the plugin, and throws the failure of COM.
    void listen(const GUID& activator);

  private:
    struct Registration {
        GUID activator;
        DWORD cookie;
    };

    std::shared_ptr<LocalNotificationsReplies> replies;
    CO_MTA_USAGE_COOKIE apartment = nullptr;
    std::vector<Registration> registrations;
};

} // namespace local_notifications_plugin
