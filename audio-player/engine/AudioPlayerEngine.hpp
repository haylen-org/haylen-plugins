#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

#include "AudioPlayerPlugin.hpp"
#include "AudioPlayerReplies.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace audio_player_plugin {

// The engine part of the Audio Player plugin, which joins every engine of the app through the plugin contract. On Windows it plays the queue of the platform with the media player of the Windows Runtime, and on Linux it serves the MPRIS interface of what the mixer plays on the session bus. It adds the handlers of the methods of the plugin wherever no native part of the plugin in the language of the platform answers them, such as in the desktop player. Each engine, that of an embedded app included, has a plugin of its own, which starts and ends with it and answers that engine alone, and `AudioPlayerProcess` keeps the player whose queue plays on between two apps.
class AudioPlayerEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static constexpr std::string_view kId = "audio-player";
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

    HaylenObject lifetimes{};
    HaylenObject handlers{};
    HaylenObject nativeReplies{};
    HaylenObject keptPlayer{};
    HaylenObject window{};
    HaylenObject calls{};
    std::array<HaylenServiceRequirement, 6> requirements{};
    HaylenOwner owner = 0;
    std::shared_ptr<AudioPlayerReplies> replies;
    std::unique_ptr<AudioPlayerPlugin> plugin;
};

} // namespace audio_player_plugin
