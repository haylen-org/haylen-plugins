#pragma once

#include <optional>
#include <string>

#include "haylen/contract/HaylenContract.h"

namespace epic_online_services_plugin {

// The settings of the product that the SDK starts with, from the parameters of the plugin, which the engine part reads through the service `haylen.core.PluginParameters` as the process starts.
struct EosSettings {
    std::string productName;
    std::string productVersion;
    std::string productId;
    std::string sandboxId;
    std::string deploymentId;
    std::string clientId;
    std::string clientSecret;

    // Reads the settings from the values of the parameters, or answers nothing with the reason in `failure` when one has no value.
    [[nodiscard]] static std::optional<EosSettings> read(const HaylenVariant& parameters, std::string& failure);

    // Answers the first setting that is empty, or nothing when every one holds a value.
    [[nodiscard]] std::optional<std::string> findMissing() const;
};

} // namespace epic_online_services_plugin
