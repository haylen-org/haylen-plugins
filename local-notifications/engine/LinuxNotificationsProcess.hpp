#pragma once

#include "haylen/contract/HaylenContract.h"

namespace local_notifications_plugin {

// The process part of the Local Notifications plugin on Linux, a plugin of the process scope that `plugin.json` names for both desktops. It holds nothing, since the notification server reports a tap only to the engine part of the app that showed the notification.
class LinuxNotificationsProcess final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);
};

} // namespace local_notifications_plugin
