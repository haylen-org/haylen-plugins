#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "BluetoothBridge.hpp"
#include "BluetoothRequest.hpp"

#if defined(_WIN32)
#include "WindowsBluetooth.hpp"
#else
#include "LinuxBluetooth.hpp"
#endif

namespace bluetooth {

// The desktop half of the Bluetooth plugin on Windows and Linux. It is a central of Bluetooth Low Energy through the API of each system, the Windows Runtime on Windows and BlueZ on Linux, whose class does the work on a thread of its own. The handlers run on the frame thread, read the parameters of each call and hand the call to that thread.
class BluetoothPlugin final {
  public:
    static constexpr std::array<std::string_view, BluetoothRequest::kMethods.size()> kMethods = BluetoothRequest::names();

    // The plugin lives as long as the process, since its thread and its connections outlive the restarts of the app.
    explicit BluetoothPlugin(const BluetoothBridge& value);
    BluetoothPlugin(const BluetoothPlugin&) = delete;
    BluetoothPlugin& operator=(const BluetoothPlugin&) = delete;

    void handle(const HaylenPlatformNativeCallsCall& call);
    // Gives up a scan or a connection whose call the app cancelled or whose timeout passed.
    void cancel(std::uint64_t call);

  private:
#if defined(_WIN32)
    using Central = WindowsBluetooth;
#else
    using Central = LinuxBluetooth;
#endif

    BluetoothBridge bridge;
    Central central;
};

} // namespace bluetooth
