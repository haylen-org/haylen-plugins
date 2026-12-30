#include "EosModule.hpp"

#include <cstdlib>
#include <string>

#include <dlfcn.h>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace epic_online_services_plugin {

// Android loads the library by its name, since the Android part of the plugin loaded it from the libraries of the app before the engine started, the iOS simulator has none, and the other systems load it from the folders of the app.
std::unique_ptr<EosModule> EosModule::load(std::string& failure) {
#if defined(__ANDROID__)
    void* opened = open("libEOSSDK.so");
    if (opened != nullptr) {
        return std::unique_ptr<EosModule>(new EosModule(opened));
    }

    failure = "The library of Epic Online Services did not load, since the SDK has no library for the processor of this device.";
    return nullptr;
#elif defined(__APPLE__) && TARGET_OS_SIMULATOR
    failure = "Epic ships no SDK for the iOS simulator. Run the app on an iPhone or an iPad.";
    return nullptr;
#else
#if defined(__APPLE__) && TARGET_OS_IPHONE
    const std::filesystem::path name = std::filesystem::path("EOSSDK.framework") / "EOSSDK";
#elif defined(__APPLE__)
    const std::filesystem::path name = "libEOSSDK-Mac-Shipping.dylib";
#elif defined(__aarch64__)
    const std::filesystem::path name = "libEOSSDK-LinuxArm64-Shipping.so";
#else
    const std::filesystem::path name = "libEOSSDK-Linux-Shipping.so";
#endif
    for (const std::filesystem::path& folder : getFolders()) {
        void* opened = open(folder / name);
        if (opened != nullptr) {
            return std::unique_ptr<EosModule>(new EosModule(opened));
        }
    }

    failure = "The library of Epic Online Services \"" + name.string() + "\" is not with the app. Build the app with \"haylen app build\", which places it from the SDK that the variable \"EOS_SDK_DIR\" names.";
    return nullptr;
#endif
}

// An iOS app keeps its frameworks in the folder `Frameworks` of its bundle, and a macOS app keeps its libraries in the folder `Frameworks` next to the folder of its executable.
std::vector<std::filesystem::path> EosModule::getFolders() {
    const std::filesystem::path binary = getBinaryFolder();
#if defined(__APPLE__) && TARGET_OS_IPHONE
    return {binary / "Frameworks"};
#elif defined(__APPLE__)
    return {binary, binary.parent_path() / "Frameworks"};
#else
    return {binary};
#endif
}

std::string EosModule::getEnvironment(const std::string& name) {
    const char* value = std::getenv(name.c_str());
    return value == nullptr ? std::string() : std::string(value);
}

void* EosModule::find(std::string_view name) const {
    const std::string symbol(name);
    return dlsym(handle, symbol.c_str());
}

// The binary that holds this code is the executable of an app, the library of the app on Android, or the library of the engine part that the desktop player loads.
std::filesystem::path EosModule::getBinaryFolder() {
    Dl_info info{};
    if (dladdr(reinterpret_cast<const void*>(&EosModule::getBinaryFolder), &info) == 0 || info.dli_fname == nullptr) {
        return {};
    }

    return std::filesystem::weakly_canonical(std::filesystem::path(info.dli_fname)).parent_path();
}

void* EosModule::open(const std::filesystem::path& path) {
    return dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
}

} // namespace epic_online_services_plugin
