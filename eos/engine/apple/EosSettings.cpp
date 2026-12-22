#include "EosSettings.hpp"

#include <vector>

#include <CoreFoundation/CoreFoundation.h>

namespace eos {

// The settings are keys of the `Info.plist` of the app, which the plugin adds to every build of iOS and macOS.
std::optional<EosSettings> EosSettings::readStored(std::string& failure) {
    CFBundleRef bundle = CFBundleGetMainBundle();
    // clang-format off
    const auto read = [bundle](CFStringRef key) -> std::string {
        const CFTypeRef value = bundle == nullptr ? nullptr : CFBundleGetValueForInfoDictionaryKey(bundle, key);
        if (value == nullptr || CFGetTypeID(value) != CFStringGetTypeID()) {
            return {};
        }

        const auto text = static_cast<CFStringRef>(value);
        const CFIndex size = CFStringGetMaximumSizeForEncoding(CFStringGetLength(text), kCFStringEncodingUTF8) + 1;
        std::vector<char> buffer(static_cast<std::size_t>(size));
        return CFStringGetCString(text, buffer.data(), size, kCFStringEncodingUTF8) ? std::string(buffer.data()) : std::string();
    };
    // clang-format on

    EosSettings settings{
        .productName = read(CFSTR("HaylenEosProductName")),
        .productId = read(CFSTR("HaylenEosProductId")),
        .sandboxId = read(CFSTR("HaylenEosSandboxId")),
        .deploymentId = read(CFSTR("HaylenEosDeploymentId")),
        .clientId = read(CFSTR("HaylenEosClientId")),
        .clientSecret = read(CFSTR("HaylenEosClientSecret")),
    };
    if (settings.productId.empty()) {
        failure = "The settings of Epic Online Services are not in the \"Info.plist\" of the app. Run it with \"haylen app run\", or build it with \"haylen app build\", which adds them.";
        return std::nullopt;
    }

    return settings;
}

} // namespace eos
