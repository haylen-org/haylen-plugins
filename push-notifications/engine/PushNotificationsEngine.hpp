#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "PushNotificationsReplies.hpp"
#include "WindowsPushNotifications.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace push_notifications_plugin {

// The engine part of the Push Notifications plugin on Windows, which joins every engine of the app through the plugin contract, adds the handlers of the methods of the plugin and hands their calls to `WindowsPushNotifications`. Each engine has a plugin of its own, which starts and ends with it and answers that engine alone.
class PushNotificationsEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static constexpr std::string_view kId = "push-notifications";
    static const HaylenPlatformBridgeHandlerTable kHandlerTable;

    static HaylenString text(std::string_view value);
    static HaylenResult fail(HaylenError* error, std::string_view message);
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static void release(void* self);
    static HaylenResult call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    static void cancel(void* self, std::uint64_t id);

    HaylenResult addHandlers(HaylenError* error);

    void require(const char* service, HaylenObject& resolved);

    HaylenObject lifetimes{};
    HaylenObject handlers{};
    HaylenObject nativeReplies{};
    std::vector<HaylenServiceRequirement> requirements;
    HaylenOwner owner = 0;
    std::shared_ptr<PushNotificationsReplies> replies;
    std::unique_ptr<WindowsPushNotifications> plugin;
};

} // namespace push_notifications_plugin
