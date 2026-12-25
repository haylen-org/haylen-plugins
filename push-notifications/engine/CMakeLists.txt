# The engine part of the Push Notifications plugin, a plugin of the engine contract that the apps of the plugin on Windows link in and that the desktop player loads as a library. The tooling builds the target `haylen-plugin-push-notifications` against the SDK of the engine, whose target `haylen::native` gives it the headers of the contract and nlohmann/json. It opens the push channel of the app through `Windows.Networking.PushNotifications` with C++/WinRT, whose headers come with the Windows SDK.
cmake_minimum_required(VERSION 3.28...4.4)
project(push-notifications-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)

add_library(haylen-plugin-push-notifications PushNotificationsBridge.cpp PushNotificationsEngine.cpp PushNotificationsLink.cpp PushNotificationsReplies.cpp PushNotificationsWorker.cpp WindowsPushNotifications.cpp)
target_link_libraries(haylen-plugin-push-notifications PRIVATE haylen::native windowsapp user32)
target_compile_features(haylen-plugin-push-notifications PRIVATE cxx_std_20)
target_compile_definitions(haylen-plugin-push-notifications PRIVATE NOMINMAX)
set_target_properties(haylen-plugin-push-notifications PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
