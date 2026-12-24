#include "EosModule.hpp"

#include <array>
#include <string>

#include <windows.h>

namespace epic_online_services_plugin {

std::unique_ptr<EosModule> EosModule::load(std::string& failure) {
    for (const std::filesystem::path& folder : getFolders()) {
        void* opened = open(folder / "EOSSDK-Win64-Shipping.dll");
        if (opened != nullptr) {
            return std::unique_ptr<EosModule>(new EosModule(opened));
        }
    }

    failure = "The library of Epic Online Services \"EOSSDK-Win64-Shipping.dll\" is not next to the executable of the app. Build the app with \"haylen app build\", which places it from the SDK that the variable \"EOS_SDK_DIR\" names.";
    return nullptr;
}

std::vector<std::filesystem::path> EosModule::getFolders() {
    return {getBinaryFolder()};
}

std::string EosModule::getEnvironment(const std::string& name) {
    const DWORD length = GetEnvironmentVariableA(name.c_str(), nullptr, 0);
    if (length == 0) {
        return {};
    }

    std::string value(length, '\0');
    const DWORD written = GetEnvironmentVariableA(name.c_str(), value.data(), length);
    value.resize(written);
    return value;
}

void* EosModule::find(std::string_view name) const {
    const std::string symbol(name);
    return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(handle), symbol.c_str()));
}

// The binary that holds this code is the executable of an app, or the library of the engine part that the desktop player loads.
std::filesystem::path EosModule::getBinaryFolder() {
    HMODULE module = nullptr;
    const auto address = reinterpret_cast<LPCWSTR>(&EosModule::getBinaryFolder);
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, address, &module) == 0) {
        return {};
    }

    std::array<wchar_t, 32768> path{};
    const DWORD length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
    return std::filesystem::path(std::wstring(path.data(), length)).parent_path();
}

void* EosModule::open(const std::filesystem::path& path) {
    return LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
}

} // namespace epic_online_services_plugin
