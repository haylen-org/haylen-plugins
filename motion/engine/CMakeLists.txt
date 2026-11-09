# The engine part of the Motion plugin, a plugin of the engine contract that the apps of the plugin on macOS, Windows and Linux link in and that the desktop player loads as a library. The tooling builds the target `haylen-plugin-motion` against the SDK of the engine, whose target `haylen::native` gives it the headers of the contract and nlohmann/json. Windows reads the sensors of tablets and convertibles through `Windows.Devices.Sensors` with C++/WinRT, whose headers come with the Windows SDK, while macOS and Linux give apps no readings of motion sensors, which the plugin answers.
cmake_minimum_required(VERSION 3.28...4.4)
project(motion-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)

add_library(haylen-plugin-motion MotionBridge.cpp MotionEngine.cpp MotionPlugin.cpp)
target_link_libraries(haylen-plugin-motion PRIVATE haylen::native)
target_compile_features(haylen-plugin-motion PRIVATE cxx_std_20)
if(WIN32)
  target_sources(haylen-plugin-motion PRIVATE MotionDeviceWindows.cpp)
  target_link_libraries(haylen-plugin-motion PRIVATE windowsapp user32)
else()
  target_sources(haylen-plugin-motion PRIVATE MotionDevice.cpp)
endif()
set_target_properties(haylen-plugin-motion PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
