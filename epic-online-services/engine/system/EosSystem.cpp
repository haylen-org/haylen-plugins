#include "EosSystem.hpp"

#include <filesystem>

namespace epic_online_services_plugin {

bool EosSystem::isReady(std::string&) {
    return true;
}

// The desktops take no options of the system, and the cache of the SDK lives in the temporary folder of the user.
void EosSystem::prepare() {
    cacheDirectory = (std::filesystem::temp_directory_path() / "haylen-epic-online-services").string();
}

} // namespace epic_online_services_plugin
