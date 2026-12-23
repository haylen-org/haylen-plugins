#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "DeviceMicrophonePlugin.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace device_microphone {

// The engine part of the Device Microphone plugin, which joins every engine of the app through the plugin contract. It records the microphone of the system into an audio stream and answers the permission `microphone`. It adds the handlers of the methods of the plugin wherever no native part of the plugin in the language of the platform answers them, such as in the desktop player, and the plugin that answers them lives for the whole process, since its work outlives the restarts of the app.
class DeviceMicrophoneEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static constexpr std::string_view kId = "device-microphone";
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

    static DeviceMicrophoneEngine instance;

    DeviceMicrophonePlugin::Services services{};
    HaylenObject lifetimes{};
    HaylenObject handlers{};
    HaylenObject calls{};
    std::array<HaylenServiceRequirement, 5> requirements{};
    HaylenOwner owner = 0;
    DeviceMicrophonePlugin* plugin = nullptr;
};

} // namespace device_microphone
