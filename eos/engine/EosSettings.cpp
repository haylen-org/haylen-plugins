#include "EosSettings.hpp"

#include "EosModule.hpp"

namespace eos {

// The variables of the environment come first, since a Debug run names the settings there while the app it runs may carry older ones.
std::optional<EosSettings> EosSettings::read(std::string& failure) {
    std::optional<EosSettings> settings;
    if (!EosModule::getEnvironment("HAYLEN_EOS_PRODUCT_ID").empty()) {
        settings = EosSettings{
            .productName = EosModule::getEnvironment("HAYLEN_EOS_PRODUCT_NAME"),
            .productId = EosModule::getEnvironment("HAYLEN_EOS_PRODUCT_ID"),
            .sandboxId = EosModule::getEnvironment("HAYLEN_EOS_SANDBOX_ID"),
            .deploymentId = EosModule::getEnvironment("HAYLEN_EOS_DEPLOYMENT_ID"),
            .clientId = EosModule::getEnvironment("HAYLEN_EOS_CLIENT_ID"),
            .clientSecret = EosModule::getEnvironment("HAYLEN_EOS_CLIENT_SECRET"),
        };
    } else {
        settings = readStored(failure);
    }

    if (!settings) {
        return std::nullopt;
    }

    const std::optional<std::string> missing = settings->findMissing();
    if (missing) {
        failure = "The parameter \"" + *missing + "\" of the plugin \"eos\" is empty. Give it the value that the Developer Portal of Epic shows in \"haylen.json\".";
        return std::nullopt;
    }

    return settings;
}

std::optional<std::string> EosSettings::findMissing() const {
    if (productName.empty()) {
        return "productName";
    }
    if (productId.empty()) {
        return "productId";
    }
    if (sandboxId.empty()) {
        return "sandboxId";
    }
    if (deploymentId.empty()) {
        return "deploymentId";
    }
    if (clientId.empty()) {
        return "clientId";
    }
    if (clientSecret.empty()) {
        return "clientSecret";
    }

    return std::nullopt;
}

} // namespace eos
