#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "LocalNotificationsReplies.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

#if defined(_WIN32)
#include "WindowsNotifications.hpp"
#else
#include "LinuxNotifications.hpp"
#endif

namespace local_notifications_plugin {

// The engine part of the Local Notifications plugin, which joins every engine of the app through the plugin contract. On Windows it schedules the toasts of the app, and on Linux it shows notifications through the notification server of the session bus. It adds the handlers of the methods of the plugin wherever no native part of the plugin in the language of the platform answers them, such as in the desktop player. Each engine, that of an embedded app included, has a plugin of its own, which starts and ends with it and answers that engine alone, and the process part holds what lives between two apps, the taps of Windows.
class LocalNotificationsEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
#if defined(_WIN32)
    using Plugin = WindowsNotifications;
#else
    using Plugin = LinuxNotifications;
#endif

    static constexpr std::string_view kId = "local-notifications";
    static const HaylenPlatformBridgeHandlerTable kHandlerTable;

    static HaylenString text(std::string_view value);
    static HaylenResult fail(HaylenError* error, std::string_view message);
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static void release(void* self);
    static HaylenResult call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    static void cancel(void* self, std::uint64_t id);

    // Tells whether a native part of the plugin in the language of the platform answers its calls, such as its Swift part in the macOS app.
    [[nodiscard]] bool hasPlatformPart() const;
    HaylenResult addHandlers(HaylenError* error);

    void require(const char* service, HaylenObject& resolved, std::uint32_t flags = 0);
    [[nodiscard]] std::unique_ptr<Plugin> makePlugin() const;

    HaylenObject lifetimes{};
    HaylenObject handlers{};
    HaylenObject nativeReplies{};
    HaylenObject calls{};
#if defined(_WIN32)
    HaylenObject log{};
    HaylenObject taps{};
    HaylenObject window{};
#endif
    std::vector<HaylenServiceRequirement> requirements;
    HaylenOwner owner = 0;
    std::shared_ptr<LocalNotificationsReplies> replies;
    std::unique_ptr<Plugin> plugin;
};

} // namespace local_notifications_plugin
