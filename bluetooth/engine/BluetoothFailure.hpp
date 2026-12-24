#pragma once

#include <string>

namespace bluetooth_plugin {

// A failure that answers a call with its code and its sentence, which the plugin throws where a call cannot go on.
struct BluetoothFailure {
    std::string code;
    std::string message;
};

} // namespace bluetooth_plugin
