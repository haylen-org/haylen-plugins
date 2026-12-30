#include "EosSystem.hpp"

#include <memory>

#include <Android/eos_Android.h>

#include "EosModule.hpp"

namespace epic_online_services_plugin {

// The Android part of the plugin names the cache of the SDK in the environment last, once it handed the SDK the first activity of the app.
bool EosSystem::isReady(std::string& failure) {
    if (!EosModule::getEnvironment("HAYLEN_EOS_CACHE_DIRECTORY").empty()) {
        return true;
    }

    failure = "The Android part of the plugin \"epic-online-services\" did not hand Epic Online Services an activity of the app yet, since no activity of the app was created or the library of Epic Online Services did not load. The log of the app says why.";
    return false;
}

// The Android part of the plugin names the internal and external folders of the app in the environment before the SDK starts, and the cache of the SDK lives in the internal one.
void EosSystem::prepare() {
    internalDirectory = EosModule::getEnvironment("HAYLEN_EOS_INTERNAL_DIRECTORY");
    externalDirectory = EosModule::getEnvironment("HAYLEN_EOS_EXTERNAL_DIRECTORY");
    cacheDirectory = EosModule::getEnvironment("HAYLEN_EOS_CACHE_DIRECTORY");
    auto options = std::make_shared<EOS_Android_InitializeOptions>();
    options->ApiVersion = EOS_ANDROID_INITIALIZEOPTIONS_API_LATEST;
    options->Reserved = nullptr;
    options->OptionalInternalDirectory = internalDirectory.empty() ? nullptr : internalDirectory.c_str();
    options->OptionalExternalDirectory = externalDirectory.empty() ? nullptr : externalDirectory.c_str();
    initializeOptions = options;
    mobile = true;
}

} // namespace epic_online_services_plugin
