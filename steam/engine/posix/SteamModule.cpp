#include "../SteamModule.hpp"

#include <cstdlib>
#include <string>

#include <dlfcn.h>

namespace steam {

std::unique_ptr<SteamModule> SteamModule::load(std::string& failure) {
#if defined(__APPLE__)
    constexpr std::string_view name = kMacName;
#else
    constexpr std::string_view name = kLinuxName;
#endif
    for (const std::filesystem::path& folder : getFolders()) {
        void* opened = open(folder / name);
        if (opened != nullptr) {
            return std::unique_ptr<SteamModule>(new SteamModule(opened));
        }
    }

    failure = "The Steam API library \"" + std::string(name) + "\" is not with the app. Build the app with \"haylen app build\", which copies it from the Steamworks SDK.";
    return nullptr;
}

// A macOS app keeps its libraries in the folder `Frameworks` and its files in `Resources` of its bundle, next to the folder of its executable.
std::vector<std::filesystem::path> SteamModule::getFolders() {
    const std::filesystem::path binary = getBinaryFolder();
#if defined(__APPLE__)
    return {binary, binary.parent_path() / "Frameworks", binary.parent_path() / "Resources"};
#else
    return {binary};
#endif
}

std::string SteamModule::getEnvironment(const std::string& name) {
    const char* value = std::getenv(name.c_str());
    return value == nullptr ? std::string() : std::string(value);
}

void SteamModule::setEnvironment(const std::string& name, const std::string& value) {
    setenv(name.c_str(), value.c_str(), 1);
}

void* SteamModule::find(std::string_view name) const {
    const std::string symbol(name);
    return dlsym(handle, symbol.c_str());
}

// The binary that holds this code is the executable of an app, or the library of the engine part that the desktop player loads.
std::filesystem::path SteamModule::getBinaryFolder() {
    Dl_info info{};
    if (dladdr(reinterpret_cast<const void*>(&SteamModule::getBinaryFolder), &info) == 0 || info.dli_fname == nullptr) {
        return {};
    }

    return std::filesystem::weakly_canonical(std::filesystem::path(info.dli_fname)).parent_path();
}

void* SteamModule::open(const std::filesystem::path& path) {
    return dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
}

} // namespace steam
