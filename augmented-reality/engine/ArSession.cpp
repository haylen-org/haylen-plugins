#include "ArSession.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <optional>
#include <utility>

#include "ArRuntime.hpp"
#include "Contract.hpp"

namespace augmented_reality_plugin {

const HaylenXrSessionTable ArSession::kTable{
    &ArSession::getState, &ArSession::beginFrame, &ArSession::getView, &ArSession::getTarget, &ArSession::addLayer, &ArSession::updateLayer, &ArSession::getLayerTarget, &ArSession::removeLayer, &ArSession::locate, &ArSession::getBoundsCount, &ArSession::getBoundsPoint, &ArSession::getInputCount, &ArSession::getInputSource, &ArSession::getInputProfile, &ArSession::pulse, &ArSession::requestModels, &ArSession::getModelCount, &ArSession::getModel, &ArSession::getModelData, &ArSession::getModelNodeName, &ArSession::getModelNode, &ArSession::getActionCount, &ArSession::getActionName, &ArSession::getActionState, &ArSession::getFeatureCount, &ArSession::getFeature, &ArSession::getBlendModeCount, &ArSession::getOfferedBlendMode, &ArSession::getBlendMode, &ArSession::setBlendMode, &ArSession::addAnchor, &ArSession::removeAnchor, &ArSession::addHitTest, &ArSession::removeHitTest, &ArSession::getNative, &ArSession::endFrame, &ArSession::getFrameRateCount, &ArSession::getOfferedFrameRate, &ArSession::getFrameRate, &ArSession::requestFrameRate, &ArSession::requestViewScale, &ArSession::getFoveation, &ArSession::setFoveation, &ArSession::setDepthRange, &ArSession::close, &ArSession::release,
};

ArSession::ArSession(ArRuntime& owner, haylen::core::ContractCallback reports, HaylenObject published, std::uint32_t frame, ArFeatures asked) : runtime(owner), events(std::move(reports)), publisher(published), sessionSpace(frame), features(std::move(asked)), access(owner.getPlatform().askAccess()) {}

// A session that failed tells the engine why instead of throwing into its frame.
void ArSession::update() {
    try {
        advance();
    } catch (const ArFailure& failure) {
        lose(failure);
    } catch (const std::exception& failure) {
        lose(ArFailure(HAYLEN_RESULT_FAILED, failure.what()));
    }
}

void ArSession::setActive(bool value) {
    if (active == value) {
        return;
    }

    active = value;
    if (!tracker) {
        return;
    }

    try {
        value ? tracker->resume() : tracker->pause();
    } catch (const ArFailure& failure) {
        lose(failure);
    }
}

// The session tells the engine one state in each frame: it stops in one frame and ends in the next, and it is ready in the frame that the tracker starts and focused in the first one after it that has an image of the camera.
void ArSession::advance() {
    if (state == HAYLEN_XR_SESSION_STATE_ENDED) {
        return;
    }

    if (state == HAYLEN_XR_SESSION_STATE_STOPPING || state == HAYLEN_XR_SESSION_STATE_LOST) {
        report(HAYLEN_XR_SESSION_STATE_ENDED);
        return;
    }

    if (closing) {
        tracker.reset();
        report(HAYLEN_XR_SESSION_STATE_STOPPING);
        return;
    }

    if (!active) {
        return;
    }

    if (!tracker) {
        open();
        return;
    }

    const bool shows = follow();
    if (shows && !isRunning()) {
        report(HAYLEN_XR_SESSION_STATE_FOCUSED);
    }
}

void ArSession::open() {
    const ArInquiry::Answer answer = access->poll();
    switch (answer.state) {
    case ArInquiry::State::Waiting:
        return;
    case ArInquiry::State::Granted:
        access.reset();
        tracker = runtime.getPlatform().start(features);
        report(HAYLEN_XR_SESSION_STATE_READY);
        return;
    case ArInquiry::State::Prompt:
    case ArInquiry::State::Denied:
        refuse(HAYLEN_XR_SESSION_EVENT_KIND_DENIED, answer.message);
        return;
    case ArInquiry::State::Unsupported:
        refuse(HAYLEN_XR_SESSION_EVENT_KIND_UNSUPPORTED, answer.message);
        return;
    case ArInquiry::State::Failed:
        refuse(HAYLEN_XR_SESSION_EVENT_KIND_FAILED, answer.message);
        return;
    }
}

// Answers whether the camera handed out a frame, since the session shows nothing before its first one. What the tracker published before lies in the old space once the spaces move, so it publishes everything again.
bool ArSession::follow() {
    const std::optional<ArTracker::Sight> newest = tracker->read(runtime.getWindowSize());
    if (!newest) {
        return false;
    }

    sight = *newest;
    const bool moved = settleSpaces();
    publisher.place(getSpace(sessionSpace).inverse());
    tracker->publish(publisher, moved);
    publishHits();
    return true;
}

// The spaces start where the device is in the first frame that the system tracks, upright and looking the way the device looks, and the ones on the floor go down to it once the system finds it, or to where the floor lies under a person who stands. Until then they follow the device, so the image of the camera shows at once. Answers whether a space moved.
bool ArSession::settleSpaces() {
    const bool settling = !settled;
    if (settling) {
        origin = sight.viewer.upright();
        floor = origin.getPosition().y - kEyeHeight;
        settled = sight.tracked;
    }

    const std::optional<float> found = tracker->getFloor();
    if (!found || *found > origin.getPosition().y - kFloorDepth || std::abs(*found - floor) < kFloorStep) {
        return settling;
    }

    floor = *found;
    return true;
}

// The hits of each ray go out nearest first, with their distance along the ray, and a device that lost its place in the room meets nothing.
void ArSession::publishHits() {
    const ArPose toSession = getSpace(sessionSpace).inverse();
    for (const HitTest& test : hitTests) {
        const ArPose from = getSpace(test.space);
        const HaylenVec3 start = from.apply(test.origin);
        met.clear();
        if (sight.tracked) {
            tracker->cast(start, ArPose::normalize(from.rotate(test.direction)), test.kinds, met);
        }

        hits.clear();
        for (const ArTracker::Hit& each : met) {
            HaylenXrTrackingHit hit{};
            hit.header.type = HAYLEN_XR_TRACKING_HIT_TYPE;
            hit.pose = toSession.compose(each.pose).toPose();
            hit.distance = ArPose::getLength(ArPose::add(each.pose.getPosition(), ArPose::scale(start, -1.0F)));
            hit.kind = each.kind;
            hit.plane = each.plane;
            hits.push_back(hit);
        }

        std::ranges::sort(hits, {}, &HaylenXrTrackingHit::distance);
        publisher.setHits(test.id, hits);
    }
}

void ArSession::report(std::uint32_t value) {
    state = value;
    HaylenXrSessionEvent event{};
    event.header.type = HAYLEN_XR_SESSION_EVENT_TYPE;
    event.kind = HAYLEN_XR_SESSION_EVENT_KIND_STATE_CHANGED;
    event.state = value;
    send(event);
}

// Answers the request of the app with the reason why the session does not open, which ends it.
void ArSession::refuse(std::uint32_t kind, const std::string& message) {
    state = HAYLEN_XR_SESSION_STATE_ENDED;
    HaylenXrSessionEvent event{};
    event.header.type = HAYLEN_XR_SESSION_EVENT_TYPE;
    event.kind = kind;
    event.state = state;
    event.message = Contract::text(message);
    send(event);
}

// A listener that fails ends no session, so its failure goes to the log.
void ArSession::send(const HaylenXrSessionEvent& event) const {
    try {
        events.invoke(event.header);
    } catch (const std::exception& failure) {
        runtime.logError(failure.what());
    }
}

// A failure before the session is ready answers the request, and one after that ends a session that the app already shows, whose reason the log tells.
void ArSession::lose(const ArFailure& failure) {
    tracker.reset();
    if (state == HAYLEN_XR_SESSION_STATE_IDLE) {
        const HaylenResult code = failure.getCode();
        const std::uint32_t kind = code == HAYLEN_RESULT_DENIED ? HAYLEN_XR_SESSION_EVENT_KIND_DENIED : code == HAYLEN_RESULT_UNSUPPORTED ? HAYLEN_XR_SESSION_EVENT_KIND_UNSUPPORTED : HAYLEN_XR_SESSION_EVENT_KIND_FAILED;
        refuse(kind, failure.what());
        return;
    }

    runtime.logError(failure.what());
    report(HAYLEN_XR_SESSION_STATE_LOST);
}

// Where each space lies in the world of the system.
ArPose ArSession::getSpace(std::uint32_t space) const noexcept {
    const HaylenVec3 start = origin.getPosition();
    switch (space) {
    case HAYLEN_XR_SESSION_SPACE_LOCAL:
        return origin;
    case HAYLEN_XR_SESSION_SPACE_VIEWER:
        return sight.viewer;
    default:
        return {{start.x, floor, start.z}, origin.getOrientation()};
    }
}

const ArSession& ArSession::requireView(std::uint32_t index) const {
    if (index != 0) {
        throw ArFailure(HAYLEN_RESULT_INVALID, "A session of the plugin \"augmented-reality\" has one view, the view 0.");
    }

    return *this;
}

ArTracker& ArSession::requireTracker() const {
    if (!tracker) {
        throw ArFailure(HAYLEN_RESULT_FAILED, "The session of the plugin \"augmented-reality\" does not run. Wait until its state is \"focused\".");
    }

    return *tracker;
}

std::uint32_t ArSession::getState(void* self) noexcept {
    return static_cast<ArSession*>(self)->state;
}

// The update of the session took the frame already, before the engine asks for it.
HaylenResult ArSession::beginFrame(void* self, HaylenXrSessionFrame* result, HaylenError* error) noexcept {
    const auto* session = static_cast<ArSession*>(self);
    if (!session->isRunning()) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, "The session of the plugin \"augmented-reality\" does not run, so it has no frame.");
    }

    result->displayTime = session->sight.time;
    result->shouldRender = session->active;
    result->viewCount = 1;
    return HAYLEN_RESULT_OK;
}

HaylenResult ArSession::getView(void* self, std::uint32_t index, HaylenXrSessionView* result, HaylenError* error) noexcept {
    // clang-format off
    return Contract::guard(error, [&] {
        const ArSession& session = static_cast<const ArSession*>(self)->requireView(index);
        const HaylenVec2 size = session.runtime.getWindowSize();
        const ArLens& lens = session.sight.lens;
        result->pose = session.getSpace(session.sessionSpace).inverse().compose(session.sight.viewer).toPose();
        result->fov = {std::atan(lens.left), std::atan(lens.right), std::atan(lens.top), std::atan(lens.bottom)};
        result->width = static_cast<std::uint32_t>(std::max(size.x, 0.0F));
        result->height = static_cast<std::uint32_t>(std::max(size.y, 0.0F));
        result->scale = 1.0F;
        return HAYLEN_RESULT_OK;
    });
    // clang-format on
}

// The one view draws into the whole window.
HaylenResult ArSession::getTarget(void* self, std::uint32_t index, HaylenXrSessionTarget* result, HaylenError* error) noexcept {
    // clang-format off
    return Contract::guard(error, [&] {
        const HaylenVec2 size = static_cast<const ArSession*>(self)->requireView(index).runtime.getWindowSize();
        result->kind = HAYLEN_XR_SESSION_TARGET_KIND_WINDOW;
        result->width = static_cast<std::int32_t>(std::max(size.x, 0.0F));
        result->height = static_cast<std::int32_t>(std::max(size.y, 0.0F));
        result->layer = 0;
        result->layers = 1;
        result->viewport = {0.0F, 0.0F, size.x, size.y};
        return HAYLEN_RESULT_OK;
    });
    // clang-format on
}

HaylenResult ArSession::addLayer(void*, const HaylenXrSessionLayerShape*, std::uint64_t*, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The plugin \"augmented-reality\" composes no layers, so the 3D renderer draws them into its view.");
}

HaylenResult ArSession::updateLayer(void*, std::uint64_t, const HaylenXrSessionLayerShape*, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The plugin \"augmented-reality\" holds no layers.");
}

HaylenResult ArSession::getLayerTarget(void*, std::uint64_t, std::uint32_t, HaylenXrSessionTarget*, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The plugin \"augmented-reality\" holds no layers.");
}

HaylenResult ArSession::removeLayer(void*, std::uint64_t, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The plugin \"augmented-reality\" holds no layers.");
}

// The spaces of the room keep their places among each other, and the device is in them while the system knows where it is.
HaylenResult ArSession::locate(void* self, std::uint32_t space, std::uint32_t base, HaylenXrSessionLocation* result, HaylenError* error) noexcept {
    const auto* session = static_cast<const ArSession*>(self);
    if (space == HAYLEN_XR_SESSION_SPACE_STAGE || base == HAYLEN_XR_SESSION_SPACE_STAGE) {
        return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "A session of the plugin \"augmented-reality\" knows no bounds of the room, so it has no space \"stage\".");
    }

    result->tracked = session->sight.tracked;
    result->pose = session->getSpace(base).inverse().compose(session->getSpace(space)).toPose();
    return HAYLEN_RESULT_OK;
}

std::uint32_t ArSession::getBoundsCount(void*) noexcept {
    return 0;
}

HaylenResult ArSession::getBoundsPoint(void*, std::uint32_t, HaylenVec2*, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The plugin \"augmented-reality\" has no bounds.");
}

// The person touches the screen of the phone, which reaches the app as touches of the window, so the session has no sources of input of its own.
std::uint32_t ArSession::getInputCount(void*) noexcept {
    return 0;
}

HaylenResult ArSession::getInputSource(void*, std::uint32_t, HaylenXrSessionInputSource*, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The plugin \"augmented-reality\" has no sources of input.");
}

HaylenResult ArSession::getInputProfile(void*, std::uint32_t, HaylenString*, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The plugin \"augmented-reality\" has no sources of input.");
}

HaylenResult ArSession::pulse(void*, std::uint64_t, float, float, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The plugin \"augmented-reality\" has no sources of input.");
}

// The session has no controllers, so it draws no models of them.
HaylenResult ArSession::requestModels(void*, const HaylenString*, std::size_t, HaylenError*) noexcept {
    return HAYLEN_RESULT_OK;
}

std::uint32_t ArSession::getModelCount(void*) noexcept {
    return 0;
}

HaylenResult ArSession::getModel(void*, std::uint32_t, HaylenXrSessionModel*, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The plugin \"augmented-reality\" has no models of controllers.");
}

HaylenResult ArSession::getModelData(void*, std::uint64_t, HaylenBytes*, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The plugin \"augmented-reality\" has no models of controllers.");
}

HaylenResult ArSession::getModelNodeName(void*, std::uint64_t, std::uint32_t, HaylenString*, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The plugin \"augmented-reality\" has no models of controllers.");
}

HaylenResult ArSession::getModelNode(void*, std::uint64_t, std::uint32_t, HaylenXrSessionModelNode*, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The plugin \"augmented-reality\" has no models of controllers.");
}

// The session has no controllers, so the action map reads no action through it.
std::uint32_t ArSession::getActionCount(void*) noexcept {
    return 0;
}

HaylenResult ArSession::getActionName(void*, std::uint32_t, HaylenString*, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The plugin \"augmented-reality\" reads no actions of the app itself.");
}

HaylenResult ArSession::getActionState(void*, std::uint32_t, HaylenXrSessionActionState*, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The plugin \"augmented-reality\" reads no actions of the app itself.");
}

std::uint32_t ArSession::getFeatureCount(void* self) noexcept {
    return static_cast<std::uint32_t>(static_cast<const ArSession*>(self)->features.getEnabled().size());
}

HaylenResult ArSession::getFeature(void* self, std::uint32_t index, HaylenString* result, HaylenError* error) noexcept {
    const std::vector<std::string_view>& enabled = static_cast<const ArSession*>(self)->features.getEnabled();
    if (index >= enabled.size()) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The session of the plugin \"augmented-reality\" enabled fewer features.");
    }

    *result = Contract::text(enabled[index]);
    return HAYLEN_RESULT_OK;
}

// The engine draws the image of the camera into the view behind the world, so the screen shows the view as it is drawn.
std::uint32_t ArSession::getBlendModeCount(void*) noexcept {
    return 1;
}

HaylenResult ArSession::getOfferedBlendMode(void*, std::uint32_t index, std::uint32_t* result, HaylenError* error) noexcept {
    if (index != 0) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The plugin \"augmented-reality\" offers one blend mode, \"opaque\".");
    }

    *result = HAYLEN_XR_SESSION_BLEND_MODE_OPAQUE;
    return HAYLEN_RESULT_OK;
}

std::uint32_t ArSession::getBlendMode(void*) noexcept {
    return HAYLEN_XR_SESSION_BLEND_MODE_OPAQUE;
}

HaylenResult ArSession::setBlendMode(void*, std::uint32_t mode, HaylenError* error) noexcept {
    if (mode != HAYLEN_XR_SESSION_BLEND_MODE_OPAQUE) {
        return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The plugin \"augmented-reality\" shows the image of its camera in the view, so its blend mode is \"opaque\".");
    }

    return HAYLEN_RESULT_OK;
}

HaylenResult ArSession::addAnchor(void* self, const HaylenXrSessionPose* pose, std::uint64_t* result, HaylenError* error) noexcept {
    const auto* session = static_cast<const ArSession*>(self);
    // clang-format off
    return Contract::guard(error, [&] {
        const ArPose place(pose->position, pose->orientation);
        *result = session->requireTracker().addAnchor(session->getSpace(session->sessionSpace).compose(place));
        return HAYLEN_RESULT_OK;
    });
    // clang-format on
}

HaylenResult ArSession::removeAnchor(void* self, std::uint64_t anchor, HaylenError* error) noexcept {
    // clang-format off
    return Contract::guard(error, [&] {
        if (!static_cast<const ArSession*>(self)->requireTracker().removeAnchor(anchor)) {
            throw ArFailure(HAYLEN_RESULT_INVALID, "The session of the plugin \"augmented-reality\" holds no such anchor.");
        }

        return HAYLEN_RESULT_OK;
    });
    // clang-format on
}

HaylenResult ArSession::addHitTest(void* self, const HaylenXrSessionHitTest* test, std::uint64_t* result, HaylenError* error) noexcept {
    auto* session = static_cast<ArSession*>(self);
    // clang-format off
    return Contract::guard(error, [&] {
        if (!session->features.has(ArFeatures::kHitTest)) {
            throw ArFailure(HAYLEN_RESULT_UNSUPPORTED, "The session takes no hit tests, since it was opened without the feature \"hitTest\". Add it to \"required\" or \"optional\" of \"xr.requestSessionAsync\".");
        }

        if (test->space == HAYLEN_XR_SESSION_SPACE_STAGE) {
            throw ArFailure(HAYLEN_RESULT_UNSUPPORTED, "A session of the plugin \"augmented-reality\" knows no bounds of the room, so it has no space \"stage\".");
        }

        *result = session->nextHitTest++;
        session->hitTests.push_back({.id = *result, .space = test->space, .origin = test->origin, .direction = test->direction, .kinds = test->kinds});
        return HAYLEN_RESULT_OK;
    });
    // clang-format on
}

HaylenResult ArSession::removeHitTest(void* self, std::uint64_t test, HaylenError* error) noexcept {
    auto* session = static_cast<ArSession*>(self);
    if (std::erase_if(session->hitTests, [test](const HitTest& each) { return each.id == test; }) == 0) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The session of the plugin \"augmented-reality\" holds no such hit test.");
    }

    return HAYLEN_RESULT_OK;
}

HaylenResult ArSession::getNative(void* self, HaylenString name, std::uint64_t* result, HaylenError* error) noexcept {
    const auto* session = static_cast<const ArSession*>(self);
    const std::uint64_t handle = session->tracker ? session->tracker->getNative(Contract::view(name)) : 0;
    if (handle == 0) {
        return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The session of the plugin \"augmented-reality\" has no object of the system of that name now.");
    }

    *result = handle;
    return HAYLEN_RESULT_OK;
}

// The window shows the frame as the engine drew it.
HaylenResult ArSession::endFrame(void*, HaylenError*) noexcept {
    return HAYLEN_RESULT_OK;
}

// The window paces the session, as it paces every frame of the app.
std::uint32_t ArSession::getFrameRateCount(void*) noexcept {
    return 0;
}

HaylenResult ArSession::getOfferedFrameRate(void*, std::uint32_t, float*, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The plugin \"augmented-reality\" offers no frame rates, since the window paces its sessions.");
}

float ArSession::getFrameRate(void*) noexcept {
    return 0.0F;
}

HaylenResult ArSession::requestFrameRate(void*, float, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The plugin \"augmented-reality\" takes no frame rate, since the window paces its sessions. Set the frame rate of the window instead.");
}

HaylenResult ArSession::requestViewScale(void*, float, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The plugin \"augmented-reality\" draws its view at the size of the window. Set the pixel density of the window instead.");
}

float ArSession::getFoveation(void*) noexcept {
    return 0.0F;
}

HaylenResult ArSession::setFoveation(void*, float, HaylenError* error) noexcept {
    return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The plugin \"augmented-reality\" draws into the window, which no lens blurs, so it has no foveation.");
}

// The window shows the view as it is drawn, so the session takes no depth of it.
void ArSession::setDepthRange(void*, float, float) noexcept {}

void ArSession::close(void* self) noexcept {
    static_cast<ArSession*>(self)->closing = true;
}

void ArSession::release(void* self) noexcept {
    auto* session = static_cast<ArSession*>(self);
    session->runtime.forget(*session);
}

} // namespace augmented_reality_plugin
