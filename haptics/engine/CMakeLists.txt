# The engine part of the Haptics plugin, a plugin of the engine contract that the apps of the plugin on macOS, Windows and Linux link in and that the desktop player loads as a library. The tooling builds the target `haylen-plugin-haptics` against the SDK of the engine, whose target `haylen::native` gives it the headers of the contract and nlohmann/json. A Mac plays the feedback of its trackpad through AppKit in Objective-C++.
cmake_minimum_required(VERSION 3.28...4.4)
project(haptics-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)

add_library(haylen-plugin-haptics HapticsBridge.cpp HapticsEngine.cpp HapticsPlugin.cpp)
target_link_libraries(haylen-plugin-haptics PRIVATE haylen::native)
target_compile_features(haylen-plugin-haptics PRIVATE cxx_std_20)
if(APPLE)
  enable_language(OBJCXX)
  target_sources(haylen-plugin-haptics PRIVATE MacTrackpad.mm)
  set_source_files_properties(MacTrackpad.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
  target_link_libraries(haylen-plugin-haptics PRIVATE "-framework AppKit")
endif()
set_target_properties(haylen-plugin-haptics PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden OBJCXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
