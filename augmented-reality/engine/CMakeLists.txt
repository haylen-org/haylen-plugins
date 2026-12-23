# The engine part of the plugin of augmented reality, which the iOS and Android apps of the plugin link in. The tooling builds the target `haylen-plugin-augmented-reality` against the SDK of the engine, whose target `haylen::native` gives it the headers of the contract. The part for iOS and iPadOS calls ARKit, and the part for Android calls ARCore through its C interface: the library comes from the archive that Google publishes in its Maven repository, which the Android module of the plugin also brings into the app, and the header from the repository of the SDK of the same release, each checked by its SHA-256.
cmake_minimum_required(VERSION 3.28...4.4)
project(augmented-reality-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)
include("${CMAKE_CURRENT_SOURCE_DIR}/shared.cmake")

if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  enable_language(OBJCXX)
  add_library(haylen-plugin-augmented-reality ${AUGMENTED_REALITY_SHARED} ios/ArKitAccess.mm ios/ArKitPlatform.mm ios/ArKitTracker.mm ios/HaylenArSessionDelegate.mm)
  target_compile_options(haylen-plugin-augmented-reality PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
  target_link_libraries(haylen-plugin-augmented-reality PRIVATE "-framework ARKit" "-framework AVFoundation" "-framework CoreGraphics" "-framework CoreVideo" "-framework Foundation" "-framework UIKit")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Android")
  include(FetchContent)
  set(ARCORE_VERSION "1.58.0")
  FetchContent_Declare(augmented-reality-arcore URL "https://dl.google.com/dl/android/maven2/com/google/ar/core/${ARCORE_VERSION}/core-${ARCORE_VERSION}.aar" URL_HASH SHA256=250533f8e8a3190db715bdb704ae6c757d3fe9dac094690c35351d98ddc4a567 DOWNLOAD_NAME arcore.zip SOURCE_SUBDIR none)
  FetchContent_Declare(augmented-reality-arcore-header URL "https://raw.githubusercontent.com/google-ar/arcore-android-sdk/v${ARCORE_VERSION}/libraries/include/arcore_c_api.h" URL_HASH SHA256=aa21558d0ffe73e99d06cbf67a399841e3d9b5fdfec286fc91dcb948c3e3cd3d DOWNLOAD_NO_EXTRACT TRUE SOURCE_SUBDIR none)
  FetchContent_MakeAvailable(augmented-reality-arcore augmented-reality-arcore-header)

  add_library(haylen-plugin-augmented-reality ${AUGMENTED_REALITY_SHARED} android/ArCoreInquiry.cpp android/ArCoreJava.cpp android/ArCorePlatform.cpp android/ArCoreTracker.cpp)
  target_include_directories(haylen-plugin-augmented-reality SYSTEM PRIVATE "${augmented-reality-arcore-header_SOURCE_DIR}")
  target_link_libraries(haylen-plugin-augmented-reality PRIVATE "${augmented-reality-arcore_SOURCE_DIR}/jni/${CMAKE_ANDROID_ARCH_ABI}/libarcore_sdk_c.so" android)
else()
  message(FATAL_ERROR "The plugin of augmented reality has no engine part for the system \"${CMAKE_SYSTEM_NAME}\", only for iOS and Android.")
endif()

target_link_libraries(haylen-plugin-augmented-reality PRIVATE haylen::native)
target_compile_features(haylen-plugin-augmented-reality PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-augmented-reality PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden OBJCXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
