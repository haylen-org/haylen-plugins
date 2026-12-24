#include "LinuxNotificationsProcess.hpp"

#include <string_view>

#include "haylen/contract/c/HaylenContractVersion.h"

// The entry of the process part, which the generated project of the app lists next to the entry of the engine part and the players find in the same library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_local_notifications_process(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return local_notifications_plugin::LinuxNotificationsProcess::define(definition);
}

namespace local_notifications_plugin {

HaylenResult LinuxNotificationsProcess::define(HaylenPluginDefinition* definition) {
    auto text = [](std::string_view value) { return HaylenString{value.data(), value.size()}; };

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = text("local-notifications");
    definition->name = text("Local Notifications");
    definition->version = text("1.0.0");
    return HAYLEN_RESULT_OK;
}

} // namespace local_notifications_plugin
