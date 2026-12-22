#include "EosSettings.hpp"

#include <fstream>

#include <nlohmann/json.hpp>

#include "EosModule.hpp"

namespace eos {

// The build step of the plugin writes `haylen-eos.json` next to the executable of every Windows and Linux build.
std::optional<EosSettings> EosSettings::readStored(std::string& failure) {
    for (const std::filesystem::path& folder : EosModule::getFolders()) {
        std::ifstream file(folder / "haylen-eos.json");
        if (!file) {
            continue;
        }

        const nlohmann::json parsed = nlohmann::json::parse(file, nullptr, false);
        if (!parsed.is_object()) {
            failure = "The settings of Epic Online Services next to the app are damaged. Build the app again with \"haylen app build\".";
            return std::nullopt;
        }

        return EosSettings{
            .productName = parsed.value("productName", std::string()),
            .productId = parsed.value("productId", std::string()),
            .sandboxId = parsed.value("sandboxId", std::string()),
            .deploymentId = parsed.value("deploymentId", std::string()),
            .clientId = parsed.value("clientId", std::string()),
            .clientSecret = parsed.value("clientSecret", std::string()),
        };
    }

    failure = "The settings of Epic Online Services are not with the app. Run it with \"haylen app run\", or build it with \"haylen app build\", which places them next to the executable.";
    return std::nullopt;
}

} // namespace eos
