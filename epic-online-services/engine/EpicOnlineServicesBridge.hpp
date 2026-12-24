#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace epic_online_services_plugin {

// The way back to the app through the services of the process, which outlive every engine, so every method may run on any thread.
class EpicOnlineServicesBridge final {
  public:
    // The services of the process that the engine part hands the bridge once.
    struct Services {
        HaylenObject replies{};
    };

    // How the app receives an event: on its own, or kept for the next app while no app runs, such as a join that launched the app.
    enum class Delivery { Single, Retained };

    explicit EpicOnlineServicesBridge(const Services& value);

    // Answers a call of the app once, with JSON text.
    void resolve(std::uint64_t call, bool ok, std::string_view json) const;
    void emit(std::string_view event, std::string_view json, Delivery delivery = Delivery::Single) const;

  private:
    [[nodiscard]] static HaylenString text(std::string_view value);

    Services services;
};

} // namespace epic_online_services_plugin
