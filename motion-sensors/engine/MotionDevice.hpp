#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "MotionSensorsBridge.hpp"

namespace motion_sensors_plugin {

// The motion sensors of the system, which the file of each system implements: `MotionDeviceWindows.cpp` with `Windows.Devices.Sensors` of C++/WinRT, and `MotionDevice.cpp` on macOS and Linux, which give apps no readings of motion sensors. Its methods run on the frame thread and answer each call once through the bridge. The call of `watch` lasts while the sensors of its session run, until the app gives it up, and the end of the device stops the sensors and joins its thread.
class MotionDevice final {
  public:
    explicit MotionDevice(MotionSensorsBridge bridge);
    ~MotionDevice();
    MotionDevice(const MotionDevice&) = delete;
    MotionDevice& operator=(const MotionDevice&) = delete;

    void permission(std::uint64_t call);
    void watch(std::uint64_t call, std::int64_t session);
    void cancelWatch(std::uint64_t call);
    // The window is the handle of the window of the app, or 0 while no window is open.
    void start(std::uint64_t call, std::int64_t session, double rate, std::vector<std::string> sensors, std::uint64_t window);

  private:
    // The sensors and the thread of the system, which the file of each system defines.
    struct System;

    std::unique_ptr<System> system;
};

} // namespace motion_sensors_plugin
