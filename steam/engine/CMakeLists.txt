# The engine part of the Steam plugin, a plugin of the process that the Windows, Linux and macOS apps of the plugin link in and that the desktop player loads as a library. The tooling builds the target `haylen-plugin-steam` against the SDK of the engine, whose target `haylen::native` gives it the headers of the contract and nlohmann/json. It compiles against the headers of the Steamworks SDK in the folder that the environment variable `STEAMWORKS_SDK_DIR` names, since Valve hands the SDK only to the partners that sign in to Steamworks, and it links no library of the SDK: the part loads the Steam API library at run time, which the build step of the plugin puts next to it.
cmake_minimum_required(VERSION 3.28...4.4)
project(steam-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)

set(STEAMWORKS_SDK_DIR "$ENV{STEAMWORKS_SDK_DIR}")
if(STEAMWORKS_SDK_DIR STREQUAL "" OR NOT EXISTS "${STEAMWORKS_SDK_DIR}/public/steam/steam_api.h")
  message(FATAL_ERROR "The Steam plugin needs the Steamworks SDK. Download it from https://partner.steamgames.com/downloads/list, unpack it and set the environment variable \"STEAMWORKS_SDK_DIR\" to its folder \"sdk\", which holds the folders \"public\" and \"redistributable_bin\".")
endif()

set(STEAM_MODULE_SOURCE posix/SteamModule.cpp)
if(WIN32)
  set(STEAM_MODULE_SOURCE windows/SteamModule.cpp)
endif()

add_library(
  haylen-plugin-steam
  Contract.cpp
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
