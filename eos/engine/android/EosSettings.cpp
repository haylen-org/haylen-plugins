#include "EosSettings.hpp"

namespace eos {

// The Android part of the plugin names the settings in the environment of the process once it handed the SDK the first activity of the app, so an Android app keeps no copy of them.
std::optional<EosSettings> EosSettings::readStored(std::string& failure) {
    failure = "The Android part of the plugin \"eos\" did not hand the engine part its settings yet, since no activity of the app was created or the library of Epic Online Services did not load. The log of the app says why.";
    return std::nullopt;
}

} // namespace eos
