# The tests of the engine part of the Steam plugin, which "haylen plugin test" builds against the desktop SDK of this machine and runs. They run the engine part through its definition with the fakes of the services of the plugin contract in place of the engine, from the test kit "haylen::test", which links GoogleTest, and they compile against the headers of the Steamworks SDK that the engine part takes from the environment variable "STEAMWORKS_SDK_DIR".
cmake_minimum_required(VERSION 3.28...4.4)
project(steam-tests LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)
add_subdirectory(../engine engine)

add_executable(haylen-plugin-steam-tests SteamEngineTests.cpp)
target_include_directories(haylen-plugin-steam-tests SYSTEM PRIVATE "$ENV{STEAMWORKS_SDK_DIR}/public")
target_link_libraries(haylen-plugin-steam-tests PRIVATE haylen-plugin-steam haylen::native haylen::test)
target_compile_features(haylen-plugin-steam-tests PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-steam-tests PROPERTIES CXX_EXTENSIONS OFF)
