#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace epic_online_services_plugin {

// The library of the SDK of Epic Online Services, which the plugin loads at run time, so an app whose build lacks it, such as a build for a store that needs none of it, reports why the services are not there instead of failing to start. The library stays loaded until the process ends, since the SDK keeps threads in it.
class EosModule final {
  public:
    // Loads the library and answers nothing when no folder holds it, with the reason in `failure`.
    [[nodiscard]] static std::unique_ptr<EosModule> load(std::string& failure);

    // Reads a variable of the environment of the process, or answers an empty text without it.
    [[nodiscard]] static std::string getEnvironment(const std::string& name);

    EosModule(const EosModule&) = delete;
    EosModule& operator=(const EosModule&) = delete;

    // Finds an exported function of the library, or answers null when it lacks it.
    [[nodiscard]] void* find(std::string_view name) const;

  private:
    explicit EosModule(void* value) : handle(value) {}

    // The folders where the library lies, the folder of the binary that holds the engine part first.
    [[nodiscard]] static std::vector<std::filesystem::path> getFolders();
    [[nodiscard]] static std::filesystem::path getBinaryFolder();
    [[nodiscard]] static void* open(const std::filesystem::path& path);

    void* handle = nullptr;
};

} // namespace epic_online_services_plugin
