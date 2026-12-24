#pragma once

#include <string>

namespace augmented_reality_plugin {

// A question to the system that may take several frames, such as a prompt that waits for the person, whose answer the runtime reads on the frame thread.
class ArInquiry {
  public:
    enum class State { Waiting, Granted, Prompt, Denied, Unsupported, Failed };

    // The state and, for one that refuses, the sentence that says why.
    struct Answer {
        State state = State::Waiting;
        std::string message;
    };

    ArInquiry() = default;
    ArInquiry(const ArInquiry&) = delete;
    ArInquiry& operator=(const ArInquiry&) = delete;
    virtual ~ArInquiry() = default;

    [[nodiscard]] virtual Answer poll() = 0;
};

} // namespace augmented_reality_plugin
