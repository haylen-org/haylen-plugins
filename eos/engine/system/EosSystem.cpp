#include "EosSystem.hpp"

#include <filesystem>

namespace eos {

bool EosSystem::isReady(std::string&) {
    return true;
}

// The desktops take no options of the system, and the cache of the SDK lives in the temporary folder of the user.
void EosSystem::prepare() {
    cacheDirectory = (std::filesystem::temp_directory_path() / "haylen-eos").string();
}

} // namespace eos
