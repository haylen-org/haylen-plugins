#pragma once

#include <optional>
#include <string>

namespace eos {

// The settings of the product that the SDK starts with, from the parameters of the plugin. A Debug run on a desktop and every run on Android name them in the environment of the process, and a built app on Windows, Linux, macOS and iOS carries them: next to its executable on Windows and Linux and in its `Info.plist` on Apple platforms.
struct EosSettings {
    std::string productName;
    std::string productId;
    std::string sandboxId;
    std::string deploymentId;
    std::string clientId;
    std::string clientSecret;

    // Reads the settings of the process, or answers nothing with the reason in `failure`.
    [[nodiscard]] static std::optional<EosSettings> read(std::string& failure);

    // Reads the settings that the build of the app placed for the platform.
    [[nodiscard]] static std::optional<EosSettings> readStored(std::string& failure);

    // Answers the first setting that is empty, or nothing when every one holds a value.
    [[nodiscard]] std::optional<std::string> findMissing() const;
};

} // namespace eos
