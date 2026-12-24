#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenXr.h>
#include <haylen/core/ContractCallback.hpp>

#include "ArInquiry.hpp"
#include "ArPlatform.hpp"
#include "ArSession.hpp"

namespace augmented_reality_plugin {

// The runtime of XR of one engine, which opens sessions of the mode `immersiveAr` over the augmented reality of the system and leaves every other mode to the other runtimes. The engine may release a session after the plugin stopped, so the runtime lives until the engine releases the plugin.
class ArRuntime final {
  public:
    // The services of the engine that a session reads: the window, whose shape its view takes and which an app that runs inside another one lacks, and the log.
    struct Services {
        HaylenObject window{};
        HaylenObject log{};
    };

    ArRuntime() = default;
    ArRuntime(const ArRuntime&) = delete;
    ArRuntime& operator=(const ArRuntime&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&kTable, this};
    }

    [[nodiscard]] ArPlatform& getPlatform() const noexcept {
        return *platform;
    }

    // Serves an engine that starts, over the augmented reality of the system.
    void start(std::unique_ptr<ArPlatform> system, const Services& engine);

    // Drops the questions of an engine that stops, which releases its sessions itself, after this when it stops later.
    void stop() noexcept;

    // Answers what the engine asked once the system told, and moves every session one step on, before the engine reads the sessions in the same frame.
    void update();

    // Tells every session that the app went to the background or came back.
    void setActive(bool value);

    // The size of the framebuffer of the window in pixels.
    [[nodiscard]] HaylenVec2 getWindowSize() const;

    void logError(std::string_view message) const;
    void forget(const ArSession& session) noexcept;

  private:
    static constexpr const char* kNoWindow = "The plugin \"augmented-reality\" opens no session in an app that runs inside another app, since such an app has no window of its own.";

    // A question of the engine about the support, which waits for the answer of the system.
    struct Question {
        std::unique_ptr<ArInquiry> inquiry;
        haylen::core::ContractCallback done;
    };

    static HaylenString getName(void* self) noexcept;
    static HaylenResult getSupport(void* self, std::uint32_t mode, HaylenCallback done, HaylenError* error) noexcept;
    static HaylenResult open(void* self, const HaylenXrRuntimeRequest* request, HaylenCallback events, HaylenObject tracking, HaylenObject* result, HaylenError* error) noexcept;
    static void answer(const haylen::core::ContractCallback& done, const ArInquiry::Answer& value);

    void openSession(const HaylenXrRuntimeRequest& request, HaylenCallback events, HaylenObject tracking, HaylenObject& result);
    void answerQuestions();

    static const HaylenXrRuntimeTable kTable;

    std::unique_ptr<ArPlatform> platform;
    Services services;
    std::vector<Question> questions;
    std::vector<std::unique_ptr<ArSession>> sessions;
};

} // namespace augmented_reality_plugin
