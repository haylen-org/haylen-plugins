#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

#include "SystemDialogsPlugin.hpp"
#include "SystemDialogsReplies.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace system_dialogs_plugin {

// The engine part of the System Dialogs plugin, which joins every engine of the app through the plugin contract. It reads each request and hands it to the dialogs of the system, the sheets of AppKit on macOS, the dialogs of the shell on Windows and GTK 3 on Linux. It adds the handlers of the methods of the plugin wherever no native part of the plugin in the language of the platform answers them, such as in the desktop player. Each engine, that of an embedded app included, has a plugin of its own, which starts and ends with it and answers that engine alone.
class SystemDialogsEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static constexpr std::string_view kId = "system-dialogs";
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

    SystemDialogsBridge::Services services{};
    HaylenObject lifetimes{};
    HaylenObject handlers{};
    HaylenObject nativeReplies{};
    HaylenObject calls{};
    std::array<HaylenServiceRequirement, 5> requirements{};
    HaylenOwner owner = 0;
    std::shared_ptr<SystemDialogsReplies> replies;
    std::unique_ptr<SystemDialogsPlugin> plugin;
};

} // namespace system_dialogs_plugin
