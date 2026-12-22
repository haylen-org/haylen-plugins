#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace steam {

// The Steam API library of the Steamworks SDK, which the plugin loads at run time from the folder of the binary that holds the engine part, or from the folder `Frameworks` of a macOS app, so an app that runs without the library, such as a build for another store, reports that Steam is not there instead of failing to start.
// The library stays loaded until the process ends, since the client of Steam keeps threads in it.
class SteamModule final {
  public:
    // Loads the library and answers nothing when no folder holds it, with the reason in `failure`.
    [[nodiscard]] static std::unique_ptr<SteamModule> load(std::string& failure);

    // The folders where the library and the file of the app id lie, the folder of the binary first.
    [[nodiscard]] static std::vector<std::filesystem::path> getFolders();

    SteamModule(const SteamModule&) = delete;
    SteamModule& operator=(const SteamModule&) = delete;

    // Reads a variable of the environment of the process, or answers an empty text without it.
    [[nodiscard]] static std::string getEnvironment(const std::string& name);

    // Sets a variable of the environment of the process, which the Steam API reads as it starts.
    static void setEnvironment(const std::string& name, const std::string& value);

    // Finds an exported function of the library, or answers null when it lacks it.
    [[nodiscard]] void* find(std::string_view name) const;

    // Finds an exported function of the library with its type.
    template <typename Function> [[nodiscard]] Function* get(std::string_view name) const {
        return reinterpret_cast<Function*>(find(name));
    }

  private:
    static constexpr std::string_view kWindowsName = "steam_api64.dll";
    static constexpr std::string_view kMacName = "libsteam_api.dylib";
    static constexpr std::string_view kLinuxName = "libsteam_api.so";

    explicit SteamModule(void* value) : handle(value) {}

    [[nodiscard]] static std::filesystem::path getBinaryFolder();
    [[nodiscard]] static void* open(const std::filesystem::path& path);

    void* handle = nullptr;
};

} // namespace steam
