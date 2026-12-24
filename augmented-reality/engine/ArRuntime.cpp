#include "ArRuntime.hpp"

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <utility>

#include <haylen/contract/c/HaylenCore.h>
#include <haylen/contract/c/HaylenPlatform.h>

#include "ArFailure.hpp"
#include "Contract.hpp"

namespace augmented_reality_plugin {

const HaylenXrRuntimeTable ArRuntime::kTable{&ArRuntime::getName, &ArRuntime::getSupport, &ArRuntime::open};

void ArRuntime::start(std::unique_ptr<ArPlatform> system, const Services& engine) {
    platform = std::move(system);
    services = engine;
}

void ArRuntime::stop() noexcept {
    questions.clear();
}

// The engine releases a session that ended only after this returns, so the list keeps its size while it runs.
void ArRuntime::update() {
    answerQuestions();
    for (std::size_t index = 0; index < sessions.size(); ++index) {
        sessions[index]->update();
    }
}

void ArRuntime::setActive(bool value) {
    for (std::size_t index = 0; index < sessions.size(); ++index) {
        sessions[index]->setActive(value);
    }
}

HaylenVec2 ArRuntime::getWindowSize() const {
    return static_cast<const HaylenPlatformWindowTable*>(services.window.table)->getFramebufferSize(services.window.self);
}

void ArRuntime::logError(std::string_view message) const {
    HaylenCoreLogRecord record{};
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.level = HAYLEN_CORE_LOG_LEVEL_ERROR;
    record.message = Contract::text(message);
    static_cast<const HaylenCoreLogTable*>(services.log.table)->write(services.log.self, &record, nullptr);
}

void ArRuntime::forget(const ArSession& session) noexcept {
    std::erase_if(sessions, [&session](const std::unique_ptr<ArSession>& entry) { return entry.get() == &session; });
}

HaylenString ArRuntime::getName(void* self) noexcept {
    return Contract::text(static_cast<ArRuntime*>(self)->platform->getName());
}

HaylenResult ArRuntime::getSupport(void* self, std::uint32_t mode, HaylenCallback done, HaylenError* error) noexcept {
    haylen::core::ContractCallback held(done);
    auto* runtime = static_cast<ArRuntime*>(self);
    // clang-format off
    return Contract::guard(error, [&] {
        if (mode != HAYLEN_XR_RUNTIME_MODE_IMMERSIVE_AR) {
            answer(held, {.state = ArInquiry::State::Unsupported, .message = "The plugin \"augmented-reality\" opens only sessions of the mode \"immersiveAr\"."});
            return HAYLEN_RESULT_OK;
        }

        if (runtime->services.window.table == nullptr) {
            answer(held, {.state = ArInquiry::State::Unsupported, .message = kNoWindow});
            return HAYLEN_RESULT_OK;
        }

        runtime->questions.push_back({.inquiry = runtime->platform->askSupport(), .done = std::move(held)});
        return HAYLEN_RESULT_OK;
    });
    // clang-format on
}

// The callback may ask the engine for more, such as the session that the app opens once it knows the answer, so a question leaves the list before its answer goes out.
void ArRuntime::answerQuestions() {
    for (std::size_t index = 0; index < questions.size();) {
        const ArInquiry::Answer value = questions[index].inquiry->poll();
        if (value.state == ArInquiry::State::Waiting) {
            ++index;
            continue;
        }

        const Question question = std::move(questions[index]);
        questions.erase(questions.begin() + static_cast<std::ptrdiff_t>(index));
        answer(question.done, value);
    }
}

void ArRuntime::answer(const haylen::core::ContractCallback& done, const ArInquiry::Answer& value) {
    HaylenXrRuntimeSupport support{};
    support.header.type = HAYLEN_XR_RUNTIME_SUPPORT_TYPE;
    support.reason = Contract::text(value.message);
    switch (value.state) {
    case ArInquiry::State::Granted:
        support.state = HAYLEN_XR_RUNTIME_SUPPORT_STATE_GRANTED;
        break;
    case ArInquiry::State::Prompt:
        support.state = HAYLEN_XR_RUNTIME_SUPPORT_STATE_PROMPT;
        break;
    case ArInquiry::State::Denied:
        support.state = HAYLEN_XR_RUNTIME_SUPPORT_STATE_DENIED;
        break;
    case ArInquiry::State::Waiting:
    case ArInquiry::State::Unsupported:
    case ArInquiry::State::Failed:
        support.state = HAYLEN_XR_RUNTIME_SUPPORT_STATE_UNSUPPORTED;
        break;
    }

    done.invoke(support.header);
}

HaylenResult ArRuntime::open(void* self, const HaylenXrRuntimeRequest* request, HaylenCallback events, HaylenObject tracking, HaylenObject* result, HaylenError* error) noexcept {
    // clang-format off
    return Contract::guard(error, [&] {
        static_cast<ArRuntime*>(self)->openSession(*request, events, tracking, *result);
        return HAYLEN_RESULT_OK;
    });
    // clang-format on
}

// A room has no bounds that a person set up and the views of a phone are not fixed to its screen, so a session takes the spaces that stand in the room.
void ArRuntime::openSession(const HaylenXrRuntimeRequest& request, HaylenCallback events, HaylenObject tracking, HaylenObject& result) {
    haylen::core::ContractCallback reports(events);
    if (request.mode != HAYLEN_XR_RUNTIME_MODE_IMMERSIVE_AR) {
        throw ArFailure(HAYLEN_RESULT_UNSUPPORTED, "The plugin \"augmented-reality\" opens only sessions of the mode \"immersiveAr\".");
    }

    if (services.window.table == nullptr) {
        throw ArFailure(HAYLEN_RESULT_UNSUPPORTED, kNoWindow);
    }

    if (request.space == HAYLEN_XR_SESSION_SPACE_STAGE || request.space == HAYLEN_XR_SESSION_SPACE_VIEWER) {
        throw ArFailure(HAYLEN_RESULT_UNSUPPORTED, "A session of the plugin \"augmented-reality\" takes the space \"local\", \"localFloor\" or \"unbounded\", since a phone in a room has no space \"stage\" and the space \"viewer\" moves with it.");
    }

    ArFeatures features;
    for (const HaylenString name : std::span(request.required, request.requiredCount)) {
        features.add(Contract::view(name), true);
    }

    for (const HaylenString name : std::span(request.optional, request.optionalCount)) {
        features.add(Contract::view(name), false);
    }

    sessions.push_back(std::make_unique<ArSession>(*this, std::move(reports), tracking, request.space, std::move(features)));
    result = sessions.back()->getObject();
}

} // namespace augmented_reality_plugin
