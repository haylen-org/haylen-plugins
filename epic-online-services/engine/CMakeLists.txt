# The engine part of the plugin of Epic Online Services, a plugin of the process that the Windows, Linux, macOS, iOS and Android apps of the plugin link in and that the desktop player loads as a library. The tooling builds the target `haylen-plugin-epic-online-services` against the SDK of the engine, whose target `haylen::native` gives it the headers of the contract and nlohmann/json. It compiles against the headers of the SDK of Epic Online Services in the folder that the environment variable `EOS_SDK_DIR` names, since Epic hands the SDK only to the developers that sign in to its Developer Portal, and it links no library of the SDK: the part loads the library of the SDK at run time, which the build of the app places next to it.
cmake_minimum_required(VERSION 3.28...4.4)
project(epic-online-services-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)

set(EOS_SDK_DIR "$ENV{EOS_SDK_DIR}")
set(EOS_DOWNLOAD "Download the SDK of Epic Online Services for this platform from the Developer Portal of Epic at https://dev.epicgames.com/portal, unpack it and set the environment variable \"EOS_SDK_DIR\" to its folder \"SDK\", which holds the folders \"Include\" and \"Bin\".")
if(EOS_SDK_DIR STREQUAL "")
  message(FATAL_ERROR "The plugin of Epic Online Services needs the SDK of Epic Online Services. ${EOS_DOWNLOAD}")
endif()

set(EOS_SOURCES
    Contract.cpp
    EosAccount.cpp
    EosApi.cpp
    EosAttributes.cpp
    EosClient.cpp
    EosLobbies.cpp
    EosLobby.cpp
    EosNetwork.cpp
    EosOverlay.cpp
    EosPeer.cpp
    EosReply.cpp
    EosSession.cpp
    EosSettings.cpp
    EosStats.cpp
    EpicOnlineServicesBridge.cpp
    EpicOnlineServicesEngine.cpp
    HeldCallback.cpp)
set(EOS_INCLUDE "${EOS_SDK_DIR}/Include")
set(EOS_LIBRARY "")
if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
  list(APPEND EOS_SOURCES windows/EosModule.cpp system/EosSystem.cpp)
  set(EOS_LIBRARY "${EOS_SDK_DIR}/Bin/EOSSDK-Win64-Shipping.dll")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  list(APPEND EOS_SOURCES posix/EosModule.cpp system/EosSystem.cpp)
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
    set(EOS_LIBRARY "${EOS_SDK_DIR}/Bin/libEOSSDK-LinuxArm64-Shipping.so")
  else()
    set(EOS_LIBRARY "${EOS_SDK_DIR}/Bin/libEOSSDK-Linux-Shipping.so")
  endif()
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  list(APPEND EOS_SOURCES posix/EosModule.cpp system/EosSystem.cpp)
  set(EOS_LIBRARY "${EOS_SDK_DIR}/Bin/libEOSSDK-Mac-Shipping.dylib")
elseif(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  enable_language(OBJCXX)
  list(APPEND EOS_SOURCES posix/EosModule.cpp ios/EosSystem.mm ios/HaylenEosPresentation.mm)
  set(EOS_INCLUDE "${EOS_SDK_DIR}/Bin/IOS/EOSSDK.framework/Headers")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Android")
  list(APPEND EOS_SOURCES posix/EosModule.cpp android/EosSystem.cpp)
  set(EOS_INCLUDE "${EOS_SDK_DIR}/Bin/Android/include")
else()
  message(FATAL_ERROR "The plugin of Epic Online Services has no engine part for the system \"${CMAKE_SYSTEM_NAME}\".")
endif()
if(NOT EXISTS "${EOS_INCLUDE}/eos_sdk.h")
  message(FATAL_ERROR "The folder \"${EOS_SDK_DIR}\" holds no headers of the SDK of Epic Online Services for this platform in \"${EOS_INCLUDE}\". ${EOS_DOWNLOAD}")
endif()
if(NOT EOS_LIBRARY STREQUAL "" AND NOT EXISTS "${EOS_LIBRARY}")
  message(FATAL_ERROR "The SDK of Epic Online Services in \"${EOS_SDK_DIR}\" has no library for this system and processor, \"${EOS_LIBRARY}\". ${EOS_DOWNLOAD}")
endif()

add_library(haylen-plugin-epic-online-services ${EOS_SOURCES})
target_include_directories(haylen-plugin-epic-online-services PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(haylen-plugin-epic-online-services SYSTEM PRIVATE "${EOS_INCLUDE}")
target_link_libraries(haylen-plugin-epic-online-services PRIVATE haylen::native ${CMAKE_DL_LIBS})
target_compile_features(haylen-plugin-epic-online-services PRIVATE cxx_std_20)
if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
  target_compile_definitions(haylen-plugin-epic-online-services PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
elseif(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  target_compile_options(haylen-plugin-epic-online-services PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
  target_link_libraries(haylen-plugin-epic-online-services PRIVATE "-framework CoreFoundation" "-framework Foundation" "-framework UIKit" "-framework AuthenticationServices")
endif()
set_target_properties(haylen-plugin-epic-online-services PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden OBJCXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)

# The desktop player loads the part as a library, which finds the library of the SDK in its own folder, while a built app takes it from the build step of the plugin.
get_target_property(EOS_TARGET_TYPE haylen-plugin-epic-online-services TYPE)
if(EOS_TARGET_TYPE STREQUAL "SHARED_LIBRARY" AND NOT EOS_LIBRARY STREQUAL "")
  add_custom_command(TARGET haylen-plugin-epic-online-services POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${EOS_LIBRARY}" "$<TARGET_FILE_DIR:haylen-plugin-epic-online-services>")
endif()
