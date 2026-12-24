#pragma once

#include <memory>
#include <string>

namespace epic_online_services_plugin {

// What the platform hands the SDK besides the settings of the product: the options of the system that the start of the SDK and the sign-in through the account portal take, the folder of its cache and whether the app tells the SDK when it goes to the background and loses the network, which the SDK asks of the apps of phones and tablets.
class EosSystem final {
  public:
    // Answers whether the SDK may start now, or answers false with the reason in `failure`. The desktops and iOS start it as the process starts, before the window of the app opens, and Android once the Android part handed the SDK the first activity of the app.
    [[nodiscard]] static bool isReady(std::string& failure);

    // Prepares the options of the platform once, before the SDK starts.
    void prepare();

    [[nodiscard]] const void* getInitializeOptions() const {
        return initializeOptions.get();
    }

    [[nodiscard]] void* getAuthOptions() const {
        return authOptions.get();
    }

    [[nodiscard]] const std::string& getCacheDirectory() const {
        return cacheDirectory;
    }

    [[nodiscard]] bool reportsStatus() const {
        return mobile;
    }

  private:
    std::string cacheDirectory;
    std::string internalDirectory;
    std::string externalDirectory;
    std::shared_ptr<void> initializeOptions;
    std::shared_ptr<void> authOptions;
    bool mobile = false;
};

} // namespace epic_online_services_plugin
