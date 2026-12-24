#include "../SteamModule.hpp"

#include <array>
#include <string>

#include <windows.h>

namespace steam_plugin {

std::unique_ptr<SteamModule> SteamModule::load(std::string& failure) {
    for (const std::filesystem::path& folder : getFolders()) {
        void* opened = open(folder / kWindowsName);
        if (opened != nullptr) {
            return std::unique_ptr<SteamModule>(new SteamModule(opened));
        }
    }

    failure = "The Steam API library \"steam_api64.dll\" is not next to the executable of the app. Build the app with \"haylen app build\", which copies it from the Steamworks SDK.";
    return nullptr;
}

std::vector<std::filesystem::path> SteamModule::getFolders() {
    return {getBinaryFolder()};
}

std::string SteamModule::getEnvironment(const std::string& name) {
    std::array<char, 256> value{};
    const DWORD length = GetEnvironmentVariableA(name.c_str(), value.data(), static_cast<DWORD>(value.size()));
    return length == 0 || length >= value.size() ? std::string() : std::string(value.data(), length);
}

void SteamModule::setEnvironment(const std::string& name, const std::string& value) {
    SetEnvironmentVariableA(name.c_str(), value.c_str());
}

void* SteamModule::find(std::string_view name) const {
    const std::string symbol(name);
    return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(handle), symbol.c_str()));
}

// The binary that holds this code is the executable of an app, or the library of the engine part that the desktop player loads.
std::filesystem::path SteamModule::getBinaryFolder() {
    HMODULE module = nullptr;
    const auto address = reinterpret_cast<LPCWSTR>(&SteamModule::getBinaryFolder);
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, address, &module) == 0) {
        return {};
    }

    std::array<wchar_t, 32768> path{};
    const DWORD length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
    return std::filesystem::path(std::wstring(path.data(), length)).parent_path();
}

void* SteamModule::open(const std::filesystem::path& path) {
    return LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
}

} // namespace steam_plugin
