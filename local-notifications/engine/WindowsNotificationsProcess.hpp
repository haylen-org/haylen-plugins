#pragma once

#include <array>
#include <memory>
#include <string_view>

#include <windows.h>

#include "NotificationsTaps.hpp"
#include "haylen/contract/HaylenContract.h"

namespace local_notifications_plugin {

// The process part of the Local Notifications plugin on Windows, a plugin of the process scope from the library of the engine part, which starts before the first app and outlives every engine. It holds the toast activator and sends the taps, so a tap that comes while an app restarts waits for the next one.
class WindowsNotificationsProcess final {
  public:
    // The table of the service `local-notifications.Taps`, which only the engine part of this plugin calls.
    struct TapsTable {
        // Registers the toast activator of the app with COM until the process part ends, once for each class.
        void (*listen)(void* self, const GUID& activator);
    };

    static constexpr const char* kTaps = "local-notifications.Taps";

    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static HaylenString text(std::string_view value);
    static HaylenResult fail(HaylenError* error, std::string_view message);
    static HaylenResult startProcess(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stopProcess(void* self);
    static void release(void* self);
    static void listen(void* self, const GUID& activator);

    static const TapsTable kTapsTable;

    HaylenObject nativeReplies{};
    std::array<HaylenServiceRequirement, 1> requirements{};
    std::array<HaylenServiceProvision, 1> provisions{};
    std::unique_ptr<NotificationsTaps> taps;
};

} // namespace local_notifications_plugin
