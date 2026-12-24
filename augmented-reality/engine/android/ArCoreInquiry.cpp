#include "ArCoreInquiry.hpp"

namespace augmented_reality_plugin {

ArCoreInquiry::~ArCoreInquiry() {
    if (answer != nullptr) {
        java->release(answer);
    }
}

// The states of `ArCoreAnswer` have the order of the states of an inquiry.
ArInquiry::Answer ArCoreInquiry::poll() {
    if (answer == nullptr) {
        return {.state = State::Unsupported, .message = "No activity shows the app, so it has no room to look into."};
    }

    const State state{java->getState(answer)};
    return state == State::Waiting ? Answer{} : Answer{.state = state, .message = java->getMessage(answer)};
}

} // namespace augmented_reality_plugin
