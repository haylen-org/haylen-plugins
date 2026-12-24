#pragma once

#include "../engine/ArInquiry.hpp"

namespace augmented_reality_plugin {

// A question whose answer a test holds and changes.
class FakeArInquiry final : public ArInquiry {
  public:
    explicit FakeArInquiry(const Answer& held) noexcept : value(held) {}

    [[nodiscard]] Answer poll() override {
        return value;
    }

  private:
    const Answer& value;
};

} // namespace augmented_reality_plugin
