# The engine part of the Haptic Feedback plugin, a plugin of the engine contract that the apps of the plugin on macOS, Windows and Linux link in and that the desktop player loads as a library. The tooling builds the target `haylen-plugin-haptic-feedback` against the SDK of the engine, whose target `haylen::native` gives it the headers of the contract and nlohmann/json. A Mac plays the feedback of its trackpad through AppKit in Objective-C++.
cmake_minimum_required(VERSION 3.28...4.4)
project(haptic-feedback-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)

add_library(haylen-plugin-haptic-feedback HapticFeedbackBridge.cpp HapticFeedbackEngine.cpp HapticFeedbackPlugin.cpp HapticFeedbackReplies.cpp)
target_link_libraries(haylen-plugin-haptic-feedback PRIVATE haylen::native)
target_compile_features(haylen-plugin-haptic-feedback PRIVATE cxx_std_20)
if(APPLE)
  enable_language(OBJCXX)
  target_sources(haylen-plugin-haptic-feedback PRIVATE MacTrackpad.mm)
  set_source_files_properties(MacTrackpad.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
  target_link_libraries(haylen-plugin-haptic-feedback PRIVATE "-framework AppKit")
endif()
set_target_properties(haylen-plugin-haptic-feedback PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden OBJCXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
