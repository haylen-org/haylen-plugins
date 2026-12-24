#include "WindowsNotificationsProcess.hpp"

#include <exception>

#include <winrt/Windows.Foundation.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenPlatform.h"

// The entry of the process part, which the generated project of the app lists next to the entry of the engine part and the players find in the same library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_local_notifications_process(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return local_notifications_plugin::WindowsNotificationsProcess::define(definition);
}

namespace local_notifications_plugin {

const WindowsNotificationsProcess::TapsTable WindowsNotificationsProcess::kTapsTable{&WindowsNotificationsProcess::listen};

HaylenResult WindowsNotificationsProcess::define(HaylenPluginDefinition* definition) {
    auto part = std::make_unique<WindowsNotificationsProcess>();
    part->requirements[0] = {.service = text(HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE), .flags = 0, .resolved = &part->nativeReplies};
    part->provisions[0].service = text(kTaps);
    part->provisions[0].object = {&kTapsTable, part.get()};

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = text("local-notifications");
    definition->name = text("Local Notifications");
    definition->version = text("1.0.0");
    definition->requirements = part->requirements.data();
    definition->requirementCount = part->requirements.size();
    definition->provisions = part->provisions.data();
    definition->provisionCount = part->provisions.size();
    definition->startProcess = &WindowsNotificationsProcess::startProcess;
    definition->stopProcess = &WindowsNotificationsProcess::stopProcess;
    definition->release = &WindowsNotificationsProcess::release;
    definition->self = part.release();
    return HAYLEN_RESULT_OK;
}

HaylenString WindowsNotificationsProcess::text(std::string_view value) {
    return {value.data(), value.size()};
}

HaylenResult WindowsNotificationsProcess::fail(HaylenError* error, std::string_view message) {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, text(message), text({}));
    }

    return HAYLEN_RESULT_FAILED;
}

HaylenResult WindowsNotificationsProcess::startProcess(void* self, const HaylenKernel*, HaylenError* error) {
    auto* part = static_cast<WindowsNotificationsProcess*>(self);
    try {
        part->taps = std::make_unique<NotificationsTaps>(part->nativeReplies);
        return HAYLEN_RESULT_OK;
    } catch (const winrt::hresult_error& failure) {
        return fail(error, winrt::to_string(failure.message()));
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }
}

void WindowsNotificationsProcess::stopProcess(void* self) {
    static_cast<WindowsNotificationsProcess*>(self)->taps.reset();
}

void WindowsNotificationsProcess::release(void* self) {
    const std::unique_ptr<WindowsNotificationsProcess> part(static_cast<WindowsNotificationsProcess*>(self));
}

void WindowsNotificationsProcess::listen(void* self, const GUID& activator) {
    static_cast<WindowsNotificationsProcess*>(self)->taps->listen(activator);
}

} // namespace local_notifications_plugin
