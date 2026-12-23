# The tests of the engine part of the Audio SOFA plugin, which "haylen plugin test" builds against the desktop SDK of this machine and runs from this folder, so they find their files in "data". They run the engine part through its definition with the fakes of the services of the plugin contract in place of the engine, from the test kit "haylen::test", which links GoogleTest.
cmake_minimum_required(VERSION 3.28...4.4)
project(audio-sofa-tests LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)
add_subdirectory(../engine engine)

add_executable(haylen-plugin-audio-sofa-tests AudioSofaEngineTests.cpp)
target_link_libraries(haylen-plugin-audio-sofa-tests PRIVATE haylen-plugin-audio-sofa haylen::test)
target_compile_features(haylen-plugin-audio-sofa-tests PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-audio-sofa-tests PROPERTIES CXX_EXTENSIONS OFF)
