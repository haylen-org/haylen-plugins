# The tests of the engine part of the plugin of augmented reality, which "haylen plugin test" builds against the desktop SDK of this machine. They compile the parts that every platform shares, the runtime, its sessions and what they compute, over a system that the tests make up, since the parts that call ARKit and ARCore build only for iOS and Android. They run the engine part through its definition with the fakes of the services of the plugin contract in place of the engine, from the test kit "haylen::test", which links GoogleTest.
cmake_minimum_required(VERSION 3.28...4.4)
project(augmented-reality-tests LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)
include("${CMAKE_CURRENT_SOURCE_DIR}/../engine/shared.cmake")

add_executable(haylen-plugin-augmented-reality-tests ${AUGMENTED_REALITY_SHARED} ArFeaturesTests.cpp ArLightTests.cpp ArPoseTests.cpp ArYuvImageTests.cpp AugmentedRealityEngineTests.cpp FakeArPlatform.cpp)
target_link_libraries(haylen-plugin-augmented-reality-tests PRIVATE haylen::native haylen::test)
target_compile_features(haylen-plugin-augmented-reality-tests PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-augmented-reality-tests PROPERTIES CXX_EXTENSIONS OFF)
