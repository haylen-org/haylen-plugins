#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "../engine/ArPlatform.hpp"
#include "FakeArInquiry.hpp"
#include "FakeArTracker.hpp"

namespace augmented_reality_plugin {

// The augmented reality of a system that a test makes up, which the engine part takes in place of the one of the platform.
class FakeArPlatform final : public ArPlatform {
  public:
    // What the system answers, which a test changes at any time and which starts afresh with each test.
    struct System {
        ArInquiry::Answer support{.state = ArInquiry::State::Granted, .message = {}};
        ArInquiry::Answer access{.state = ArInquiry::State::Granted, .message = {}};
        FakeArTracker::Scene scene;
        std::string lacked;
    };

    [[nodiscard]] static System& getSystem() {
        static System system;
        return system;
    }

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "fakeAr";
    }

    [[nodiscard]] std::unique_ptr<ArInquiry> askSupport() override {
        return std::make_unique<FakeArInquiry>(getSystem().support);
    }

    [[nodiscard]] std::unique_ptr<ArInquiry> askAccess() override {
        return std::make_unique<FakeArInquiry>(getSystem().access);
    }

    [[nodiscard]] std::unique_ptr<ArTracker> start(ArFeatures& features) override {
        if (!getSystem().lacked.empty()) {
            features.refuse(getSystem().lacked, "This device lacks \"" + getSystem().lacked + "\".");
        }

        return std::make_unique<FakeArTracker>(getSystem().scene);
    }
};

} // namespace augmented_reality_plugin
