#include "EosSettings.hpp"

#include <array>
#include <string_view>
#include <utility>

#include "Contract.hpp"

namespace epic_online_services_plugin {

// The tooling hands every parameter that applies to the platform, so a setting without a value is an empty text of `haylen.json` or a secret whose variable the build lacked.
std::optional<EosSettings> EosSettings::read(const HaylenVariant& parameters, std::string& failure) {
    EosSettings settings;
    const std::array<std::pair<std::string_view, std::string*>, 7> fields{{
        {"productName", &settings.productName},
        {"productVersion", &settings.productVersion},
        {"productId", &settings.productId},
        {"sandboxId", &settings.sandboxId},
        {"deploymentId", &settings.deploymentId},
        {"clientId", &settings.clientId},
        {"clientSecret", &settings.clientSecret},
    }};
    if (parameters.kind == HAYLEN_VARIANT_MAP) {
        const HaylenVariantMap& map = parameters.value.map;
        for (std::size_t index = 0; index < map.count; ++index) {
            const HaylenVariant& value = map.values[index];
            const std::string_view key = Contract::view(map.keys[index]);
            for (const auto& [name, field] : fields) {
                if (key == name && value.kind == HAYLEN_VARIANT_STRING) {
                    field->assign(Contract::view(value.value.string));
                }
            }
        }
    }

    const std::optional<std::string> missing = settings.findMissing();
    if (missing == "clientSecret") {
        failure = "The secret parameter \"clientSecret\" of the plugin \"epic-online-services\" has no value. Set the environment variable that it names in \"haylen.json\", or \"EOS_CLIENT_SECRET\" without one, to the secret of the client that the Developer Portal of Epic shows, then build the app again.";
        return std::nullopt;
    }
    if (missing == "productVersion") {
        failure = "The parameter \"productVersion\" of the plugin \"epic-online-services\" has no value. Give it the version of the app, such as 1.0.0, in \"haylen.json\".";
        return std::nullopt;
    }
    if (missing) {
        failure = "The parameter \"" + *missing + "\" of the plugin \"epic-online-services\" has no value. Give it the value that the Developer Portal of Epic shows in \"haylen.json\".";
        return std::nullopt;
    }

    return settings;
}

std::optional<std::string> EosSettings::findMissing() const {
    if (productName.empty()) {
        return "productName";
    }
    if (productVersion.empty()) {
        return "productVersion";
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

} // namespace epic_online_services_plugin
