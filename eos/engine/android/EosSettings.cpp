#include "EosSettings.hpp"

namespace eos {

// The Android part of the plugin names the settings in the environment of the process as the app starts, before the engine part starts, so an Android app keeps no copy of them.
std::optional<EosSettings> EosSettings::readStored(std::string& failure) {
    failure = "The Android part of the plugin \"eos\" did not hand the engine part its settings, since the library of Epic Online Services did not load as the app started. The log of the app says why.";
    return std::nullopt;
}

} // namespace eos
