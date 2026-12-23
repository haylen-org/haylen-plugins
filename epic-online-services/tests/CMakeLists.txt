# The tests of the engine part of the plugin of Epic Online Services, which "haylen plugin test" builds against the desktop SDK of this machine and runs. They run the engine part through its definition with the fakes of the services of the plugin contract in place of the engine, from the test kit "haylen::test", which links GoogleTest, and they compile against the headers of the SDK of Epic Online Services that the engine part takes from the environment variable "EOS_SDK_DIR".
cmake_minimum_required(VERSION 3.28...4.4)
project(epic-online-services-tests LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)
add_subdirectory(../engine engine)

add_executable(haylen-plugin-epic-online-services-tests EpicOnlineServicesEngineTests.cpp)
target_include_directories(haylen-plugin-epic-online-services-tests SYSTEM PRIVATE "$ENV{EOS_SDK_DIR}/Include")
target_link_libraries(haylen-plugin-epic-online-services-tests PRIVATE haylen-plugin-epic-online-services haylen::native haylen::test)
target_compile_features(haylen-plugin-epic-online-services-tests PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-epic-online-services-tests PROPERTIES CXX_EXTENSIONS OFF)
