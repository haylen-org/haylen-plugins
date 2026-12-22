#include "EosSystem.hpp"

#include <eos_android.h>

#include "EosModule.hpp"

namespace eos {

bool EosSystem::startsWithProcess() {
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

} // namespace eos
