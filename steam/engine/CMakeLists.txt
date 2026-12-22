# The engine part of the Steam plugin, a plugin of the process that the Windows, Linux and macOS apps of the plugin link in and that the desktop player loads as a library. The tooling builds the target `haylen-plugin-steam` against the SDK of the engine, whose target `haylen::native` gives it the headers of the contract and nlohmann/json. It compiles against the headers of the Steamworks SDK in the folder that the environment variable `STEAMWORKS_SDK_DIR` names, since Valve hands the SDK only to the partners that sign in to Steamworks, and it links no library of the SDK: the part loads the Steam API library at run time, which the build of the app copies next to it.
cmake_minimum_required(VERSION 3.28...4.4)
project(steam-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)

set(STEAMWORKS_SDK_DIR "$ENV{STEAMWORKS_SDK_DIR}")
if(STEAMWORKS_SDK_DIR STREQUAL "" OR NOT EXISTS "${STEAMWORKS_SDK_DIR}/public/steam/steam_api.h")
  message(FATAL_ERROR "The Steam plugin needs the Steamworks SDK. Download it from https://partner.steamgames.com/downloads/list, unpack it and set the environment variable \"STEAMWORKS_SDK_DIR\" to its folder \"sdk\", which holds the folders \"public\" and \"redistributable_bin\".")
endif()

if(WIN32)
  set(STEAM_API_LIBRARY "${STEAMWORKS_SDK_DIR}/redistributable_bin/win64/steam_api64.dll")
  set(STEAM_MODULE_SOURCE windows/SteamModule.cpp)
elseif(APPLE)
  set(STEAM_API_LIBRARY "${STEAMWORKS_SDK_DIR}/redistributable_bin/osx/libsteam_api.dylib")
  set(STEAM_MODULE_SOURCE posix/SteamModule.cpp)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
  set(STEAM_API_LIBRARY "${STEAMWORKS_SDK_DIR}/redistributable_bin/linuxarm64/libsteam_api.so")
  set(STEAM_MODULE_SOURCE posix/SteamModule.cpp)
else()
  set(STEAM_API_LIBRARY "${STEAMWORKS_SDK_DIR}/redistributable_bin/linux64/libsteam_api.so")
  set(STEAM_MODULE_SOURCE posix/SteamModule.cpp)
endif()
if(NOT EXISTS "${STEAM_API_LIBRARY}")
  message(FATAL_ERROR "The Steamworks SDK in \"${STEAMWORKS_SDK_DIR}\" has no Steam API library for this system and processor, \"${STEAM_API_LIBRARY}\". Download the newest SDK from https://partner.steamgames.com/downloads/list.")
endif()

add_library(
  haylen-plugin-steam
  Contract.cpp
  FolderPackage.cpp
  FolderReader.cpp
  HeldCallback.cpp
  LobbyData.cpp
  SteamAccount.cpp
  SteamApps.cpp
  SteamBridge.cpp
  SteamClient.cpp
  SteamCloud.cpp
  SteamEngine.cpp
  SteamInput.cpp
  SteamKeyboard.cpp
  SteamLobbies.cpp
  SteamLobby.cpp
  SteamNetwork.cpp
  SteamOverlay.cpp
  SteamPeer.cpp
  SteamReply.cpp
  SteamSession.cpp
  SteamStats.cpp
  SteamWorkshop.cpp
  ${STEAM_MODULE_SOURCE})
target_include_directories(haylen-plugin-steam SYSTEM PRIVATE "${STEAMWORKS_SDK_DIR}/public")
target_link_libraries(haylen-plugin-steam PRIVATE haylen::native ${CMAKE_DL_LIBS})
target_compile_features(haylen-plugin-steam PRIVATE cxx_std_20)
if(WIN32)
  target_compile_definitions(haylen-plugin-steam PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
endif()
set_target_properties(haylen-plugin-steam PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)

# The desktop player loads the part as a library, which finds the Steam API library in its own folder, while a built app takes it from the build step of the plugin.
get_target_property(STEAM_TARGET_TYPE haylen-plugin-steam TYPE)
if(STEAM_TARGET_TYPE STREQUAL "SHARED_LIBRARY")
  add_custom_command(TARGET haylen-plugin-steam POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${STEAM_API_LIBRARY}" "$<TARGET_FILE_DIR:haylen-plugin-steam>")
endif()
