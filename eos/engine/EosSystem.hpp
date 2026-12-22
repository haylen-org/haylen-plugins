#pragma once

#include <memory>
#include <string>

namespace eos {

// What the platform hands the SDK besides the settings of the product: the options of the system that the start of the SDK and the sign-in through the account portal take, the folder of its cache and whether the app tells the SDK when it goes to the background and loses the network, which the SDK asks of the apps of phones and tablets.
class EosSystem final {
  public:
    // Answers whether the SDK starts as the process starts, before the window of the app opens. On Android it starts with the first engine instead, since the Android part hands the SDK the first activity of the app before the SDK may start.
    [[nodiscard]] static bool startsWithProcess();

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

} // namespace eos
