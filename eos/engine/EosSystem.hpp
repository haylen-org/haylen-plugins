#pragma once

#include <memory>
#include <string>

namespace eos {

// What the platform hands the SDK besides the settings of the product: the options of the system that the start of the SDK and the sign-in through the account portal take, the folder of its cache and whether the app tells the SDK when it goes to the background and loses the network, which the SDK asks of the apps of phones and tablets.
class EosSystem final {
  public:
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

    // Answers whether the sign-in of an Epic account through a web page of the system works, which on Android needs a scheme of the app that the plugin does not register yet.
    [[nodiscard]] bool hasAccountPortal() const {
        return portal;
    }

  private:
    std::string cacheDirectory;
    std::string internalDirectory;
    std::string externalDirectory;
    std::shared_ptr<void> initializeOptions;
    std::shared_ptr<void> authOptions;
    bool mobile = false;
    bool portal = true;
};

} // namespace eos
