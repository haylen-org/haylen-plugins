#pragma once

#include <haylen/contract/HaylenContract.h>

namespace epic_online_services {

// A callback of the engine that the plugin owns from the call that handed it over, which releases it exactly once as it ends.
class HeldCallback final {
  public:
    HeldCallback() noexcept = default;
    explicit HeldCallback(HaylenCallback value) noexcept : callback(value) {}
    HeldCallback(HeldCallback&& other) noexcept;
    HeldCallback& operator=(HeldCallback&& other) noexcept;
    HeldCallback(const HeldCallback&) = delete;
    HeldCallback& operator=(const HeldCallback&) = delete;
    ~HeldCallback();

    void invoke(const HaylenStruct& arguments) const;

  private:
    void reset() noexcept;

    HaylenCallback callback{};
};

} // namespace epic_online_services
