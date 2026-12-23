#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

#if defined(__APPLE__)
#include "MacosLocation.hpp"
#elif defined(_WIN32)
#include "WindowsLocation.hpp"
#else
#include "LinuxLocation.hpp"
#endif

namespace device_location {

// The engine part of the Device Location plugin, which joins every engine of the app through the plugin contract. It reads one fix and the updates of the location through the API of each system, and answers the permissions of the plugin. It adds the handlers of the methods of the plugin wherever no native part of the plugin in the language of the platform answers them, such as in the desktop player, and the plugin that answers them lives for the whole process, since its work outlives the restarts of the app.
class DeviceLocationEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
#if defined(__APPLE__)
    using Plugin = MacosLocation;
#elif defined(_WIN32)
    using Plugin = WindowsLocation;
#else
    using Plugin = LinuxLocation;
#endif

    static constexpr std::string_view kId = "device-location";
    static const HaylenPlatformBridgeHandlerTable kHandlerTable;

    static HaylenString text(std::string_view value);
    static HaylenResult fail(HaylenError* error, std::string_view message);
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static HaylenResult call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    static void cancel(void* self, std::uint64_t id);

    // Tells whether a native part of the plugin in the language of the platform answers its calls, such as its Swift part in the macOS app.
    [[nodiscard]] bool hasPlatformPart() const;
    HaylenResult addHandlers(HaylenError* error);

    static DeviceLocationEngine instance;

    DeviceLocationBridge::Services services{};
    HaylenObject lifetimes{};
    HaylenObject handlers{};
    HaylenObject calls{};
    std::array<HaylenServiceRequirement, 4> requirements{};
    HaylenOwner owner = 0;
    Plugin* plugin = nullptr;
};

} // namespace device_location
