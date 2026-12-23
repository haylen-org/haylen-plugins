#include "ArCoreTracker.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <utility>

#include <haylen/contract/c/HaylenGpu.h>

#include "../ArFailure.hpp"
#include "../ArLight.hpp"
#include "../ArYuvImage.hpp"

namespace augmented_reality {

ArCoreTracker::ArCoreTracker(std::shared_ptr<ArCoreJava> module, ArFeatures& asked) : java(std::move(module)) {
    jobject activity = java->getActivity();
    if (activity == nullptr) {
        throw ArFailure(HAYLEN_RESULT_FAILED, "No activity shows the app, so ARCore does not start.");
    }

    ArSession* made = nullptr;
    check(ArSession_create(&java->getEnv(), activity, &made));
    session.reset(made);
    configure(asked);
    features = asked;

    const auto own = [this](auto& holder, auto create) {
        typename std::remove_reference_t<decltype(holder)>::pointer object = nullptr;
        create(session.get(), &object);
        holder.reset(object);
    };
    own(frame, &ArFrame_create);
    own(updated, &ArTrackableList_create);
    own(results, &ArHitResultList_create);
    own(result, &ArHitResult_create);
    own(estimate, &ArLightEstimate_create);
    own(place, [](const ArSession* owner, ::ArPose** pose) { ArPose_create(owner, nullptr, pose); });
    resume();
}

ArCoreTracker::~ArCoreTracker() {
    ArSession_pause(session.get());
}

// The planes are found for every session, since the spaces on the floor and the hit tests need them, and reach the app only with their feature.
void ArCoreTracker::configure(ArFeatures& asked) {
    if (asked.has(ArFeatures::kMeshes)) {
        asked.refuse(ArFeatures::kMeshes, "ARCore builds no meshes of the room.");
    }

    if (asked.has(ArFeatures::kBody)) {
        asked.refuse(ArFeatures::kBody, "ARCore follows no body of a person.");
    }

    if (asked.has(ArFeatures::kFace)) {
        asked.refuse(ArFeatures::kFace, "ARCore reads no expressions of a face.");
    }

    if (asked.has(ArFeatures::kDepth)) {
        std::int32_t supported = 0;
        ArSession_isDepthModeSupported(session.get(), AR_DEPTH_MODE_AUTOMATIC, &supported);
        if (supported == 0) {
            asked.refuse(ArFeatures::kDepth, "This device measures no depth of the room. The page of the devices of ARCore lists the ones that support the Depth API.");
        }
    }

    ArConfig* made = nullptr;
    ArConfig_create(session.get(), &made);
    const Config config(made);
    ArConfig_setUpdateMode(session.get(), made, AR_UPDATE_MODE_LATEST_CAMERA_IMAGE);
    ArConfig_setTextureUpdateMode(session.get(), made, AR_TEXTURE_UPDATE_MODE_EXPOSE_HARDWARE_BUFFER);
    ArConfig_setFocusMode(session.get(), made, AR_FOCUS_MODE_AUTO);
    ArConfig_setPlaneFindingMode(session.get(), made, AR_PLANE_FINDING_MODE_HORIZONTAL_AND_VERTICAL);
    ArConfig_setLightEstimationMode(session.get(), made, asked.has(ArFeatures::kLight) ? AR_LIGHT_ESTIMATION_MODE_ENVIRONMENTAL_HDR : AR_LIGHT_ESTIMATION_MODE_DISABLED);
    ArConfig_setDepthMode(session.get(), made, asked.has(ArFeatures::kDepth) ? AR_DEPTH_MODE_AUTOMATIC : AR_DEPTH_MODE_DISABLED);
    check(ArSession_configure(session.get(), made));
}

// ARCore hands out frames without an image and the time 0 until the camera runs. A device that it lost keeps the place it had last.
std::optional<ArTracker::Sight> ArCoreTracker::read(HaylenVec2 size) {
    turn(size);
    check(ArSession_update(session.get(), frame.get()));
    std::int64_t time = 0;
    ArFrame_getTimestamp(session.get(), frame.get(), &time);
    if (time == 0) {
        return std::nullopt;
    }

    ArCamera* held = nullptr;
    ArFrame_acquireCamera(session.get(), frame.get(), &held);
    const Camera camera(held);
    ArTrackingState state = AR_TRACKING_STATE_PAUSED;
    ArCamera_getTrackingState(session.get(), held, &state);
    sight.tracked = state == AR_TRACKING_STATE_TRACKING;
    if (sight.tracked) {
        ArCamera_getDisplayOrientedPose(session.get(), held, place.get());
        sight.viewer = toPose(*place);
    }

    std::array<float, 16> projection{};
    ArCamera_getProjectionMatrix(session.get(), held, 0.1F, 100.0F, projection.data());
    sight.lens = ArLens::fromProjection(projection);
    sight.time = static_cast<double>(time) / 1.0e9;
    fresh = fresh || time != seenTime;
    seenTime = time;
    return sight;
}

// The image of the camera is cropped and turned to the window, so a window that changed shows the same image in another way.
void ArCoreTracker::turn(HaylenVec2 size) {
    const int now = java->getRotation();
    if (now == rotation && size.x == seenSize.x && size.y == seenSize.y) {
        return;
    }

    rotation = now;
    seenSize = size;
    fresh = true;
    ArSession_setDisplayGeometry(session.get(), rotation, std::max(static_cast<std::int32_t>(size.x), 1), std::max(static_cast<std::int32_t>(size.y), 1));
}

// ARCore does not name its planes, so the lowest one that faces up is the floor.
std::optional<float> ArCoreTracker::getFloor() const {
    std::optional<float> lowest;
    for (const Plane& plane : planes) {
        ArPlaneType type = AR_PLANE_VERTICAL;
        ArPlane_getType(session.get(), ArAsPlane(plane.trackable.get()), &type);
        if (type == AR_PLANE_HORIZONTAL_UPWARD_FACING && getState(*plane.trackable) == AR_TRACKING_STATE_TRACKING) {
            const float height = getMiddle(*plane.trackable).getPosition().y;
            lowest = std::min(lowest.value_or(height), height);
        }
    }

    return lowest;
}

// A display that shows more frames than the camera takes sees each of them more than once, and the engine gets it once.
void ArCoreTracker::publish(ArPublisher& publisher, bool everything) {
    takePlanes(publisher);
    if (features.has(ArFeatures::kPlanes)) {
        for (Plane& plane : planes) {
            if (everything || plane.changed) {
                publishPlane(publisher, plane);
            }

            plane.changed = false;
        }
    }

    for (const Placed& entry : placed) {
        ArTrackingState state = AR_TRACKING_STATE_STOPPED;
        ArAnchor_getTrackingState(session.get(), entry.anchor.get(), &state);
        ArAnchor_getPose(session.get(), entry.anchor.get(), place.get());
        publisher.setAnchor(entry.id, toPose(*place), sight.tracked && state == AR_TRACKING_STATE_TRACKING);
    }

    if (everything || fresh) {
        publishLight(publisher);
    }

    if (std::exchange(fresh, false)) {
        publishCamera(publisher);
        publishDepth(publisher);
    }
}

// A plane that ARCore merged into another one or gave up leaves, and one that it does not see now stays where it was.
void ArCoreTracker::takePlanes(ArPublisher& publisher) {
    ArFrame_getUpdatedTrackables(session.get(), frame.get(), AR_TRACKABLE_PLANE, updated.get());
    std::int32_t count = 0;
    ArTrackableList_getSize(session.get(), updated.get(), &count);
    for (std::int32_t index = 0; index < count; ++index) {
        ArTrackable* held = nullptr;
        ArTrackableList_acquireItem(session.get(), updated.get(), index, &held);
        Trackable trackable(held);
        const auto known = std::ranges::find_if(planes, [held](const Plane& entry) { return entry.trackable.get() == held; });
        if (known != planes.end()) {
            known->changed = true;
        } else {
            planes.push_back({.id = nextId++, .trackable = std::move(trackable), .changed = true});
        }
    }

    // clang-format off
    std::erase_if(planes, [&](const Plane& plane) {
        ArPlane* larger = nullptr;
        ArPlane_acquireSubsumedBy(session.get(), ArAsPlane(plane.trackable.get()), &larger);
        const Trackable merged(larger == nullptr ? nullptr : ArAsTrackable(larger));
        if (merged == nullptr && getState(*plane.trackable) != AR_TRACKING_STATE_STOPPED) {
            return false;
        }

        publisher.removePlane(plane.id);
        return true;
    });
    // clang-format on
}

void ArCoreTracker::publishPlane(ArPublisher& publisher, const Plane& plane) {
    const ArPlane* surface = ArAsPlane(plane.trackable.get());
    std::int32_t size = 0;
    ArPlane_getPolygonSize(session.get(), surface, &size);
    if (size < 6) {
        return;
    }

    polygon.resize(static_cast<std::size_t>(size));
    ArPlane_getPolygon(session.get(), surface, polygon.data());
    outline.clear();
    for (std::size_t index = 0; index + 1 < polygon.size(); index += 2) {
        outline.push_back({polygon[index], polygon[index + 1]});
    }

    ArPlaneType type = AR_PLANE_VERTICAL;
    ArPlane_getType(session.get(), surface, &type);
    const std::uint32_t alignment = type == AR_PLANE_VERTICAL ? HAYLEN_XR_TRACKING_PLANE_ALIGNMENT_VERTICAL : HAYLEN_XR_TRACKING_PLANE_ALIGNMENT_HORIZONTAL;
    publisher.setPlane(plane.id, getMiddle(*plane.trackable), alignment, {}, outline);
}

void ArCoreTracker::publishCamera(ArPublisher& publisher) {
    if (!copies && shareCamera(publisher)) {
        return;
    }

    copies = true;
    copyCamera(publisher);
}

// Hands the buffer of the camera to the engine, and answers whether its graphics API takes the buffer. Vulkan imports the layout of video that Android names, while a camera may give a layout of its own, and OpenGL ES takes none.
bool ArCoreTracker::shareCamera(ArPublisher& publisher) const {
    void* handle = nullptr;
    const ArStatus status = ArFrame_getHardwareBuffer(session.get(), frame.get(), &handle);
    if (status == AR_ERROR_NOT_YET_AVAILABLE) {
        return true;
    }

    check(status);
    auto* buffer = static_cast<AHardwareBuffer*>(handle);
    AHardwareBuffer_Desc description{};
    AHardwareBuffer_describe(buffer, &description);
    if (description.format != AHARDWAREBUFFER_FORMAT_Y8Cb8Cr8_420 || description.layers != 1 || (description.usage & AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE) == 0) {
        return false;
    }

    HaylenGpuPlatformFrame shared{};
    shared.header.type = HAYLEN_GPU_PLATFORM_FRAME_TYPE;
    shared.kind = HAYLEN_GPU_FRAME_KIND_HARDWARE_BUFFER;
    shared.handle = reinterpret_cast<std::uint64_t>(buffer);
    shared.width = description.width;
    shared.height = description.height;
    shared.format = HAYLEN_GPU_FRAME_FORMAT_NV12;
    shared.matrix = HAYLEN_GPU_COLOR_MATRIX_BT601;
    shared.range = HAYLEN_GPU_COLOR_RANGE_FULL;
    shared.chromaHandle = -1;
    shared.fence = -1;
    AHardwareBuffer_acquire(buffer);
    return publisher.setCamera(getTerms(AR_COORDINATES_2D_TEXTURE_NORMALIZED), shared, sight.time, {.invoke = &ArCoreTracker::ignore, .user = buffer, .release = &ArCoreTracker::letGo});
}

// The image for the processor comes from another stream of the camera, which may lag a frame behind.
void ArCoreTracker::copyCamera(ArPublisher& publisher) {
    ArImage* held = nullptr;
    const ArStatus status = ArFrame_acquireCameraImage(session.get(), frame.get(), &held);
    if (status == AR_ERROR_NOT_YET_AVAILABLE || status == AR_ERROR_DEADLINE_EXCEEDED) {
        return;
    }

    check(status);
    const Image image(held);
    std::int32_t width = 0;
    std::int32_t height = 0;
    ArImage_getWidth(session.get(), held, &width);
    ArImage_getHeight(session.get(), held, &height);

    // clang-format off
    const auto readPlane = [&](std::int32_t index) {
        const std::uint8_t* data = nullptr;
        std::int32_t length = 0;
        std::int32_t stride = 0;
        std::int32_t step = 0;
        ArImage_getPlaneData(session.get(), held, index, &data, &length);
        ArImage_getPlaneRowStride(session.get(), held, index, &stride);
        ArImage_getPlanePixelStride(session.get(), held, index, &step);
        return ArYuvImage::Plane{.bytes = std::span(data, static_cast<std::size_t>(length)), .stride = static_cast<std::size_t>(stride), .step = static_cast<std::size_t>(step)};
    };
    // clang-format on
    const ArYuvImage colors{.width = static_cast<std::uint32_t>(width), .height = static_cast<std::uint32_t>(height), .luma = readPlane(0), .blue = readPlane(1), .red = readPlane(2)};
    colors.toRgba(pixels);
    publisher.setCameraPixels(getTerms(AR_COORDINATES_2D_IMAGE_NORMALIZED), {.bytes = pixels, .width = colors.width, .height = colors.height, .stride = colors.width * 4}, sight.time);
}

void ArCoreTracker::publishLight(ArPublisher& publisher) {
    if (!features.has(ArFeatures::kLight)) {
        return;
    }

    ArFrame_getLightEstimate(session.get(), frame.get(), estimate.get());
    ArLightEstimateState state = AR_LIGHT_ESTIMATE_STATE_NOT_VALID;
    ArLightEstimate_getState(session.get(), estimate.get(), &state);
    if (state != AR_LIGHT_ESTIMATE_STATE_VALID) {
        return;
    }

    std::array<float, 3> direction{};
    std::array<float, 3> intensity{};
    std::array<float, 27> harmonics{};
    ArLightEstimate_getEnvironmentalHdrMainLightDirection(session.get(), estimate.get(), direction.data());
    ArLightEstimate_getEnvironmentalHdrMainLightIntensity(session.get(), estimate.get(), intensity.data());
    ArLightEstimate_getEnvironmentalHdrAmbientSphericalHarmonics(session.get(), estimate.get(), harmonics.data());
    publisher.setLight(ArLight::fromHarmonics({direction[0], direction[1], direction[2]}, {intensity[0], intensity[1], intensity[2]}, harmonics));
}

// ARCore measures the depth from the motion of the device, so there is none until it moved.
void ArCoreTracker::publishDepth(ArPublisher& publisher) const {
    if (!features.has(ArFeatures::kDepth) || !sight.tracked) {
        return;
    }

    ArImage* held = nullptr;
    const ArStatus status = ArFrame_acquireDepthImage16Bits(session.get(), frame.get(), &held);
    if (status == AR_ERROR_NOT_YET_AVAILABLE || status == AR_ERROR_NOT_TRACKING || status == AR_ERROR_DEADLINE_EXCEEDED) {
        return;
    }

    check(status);
    const Image image(held);
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::int32_t stride = 0;
    std::int32_t length = 0;
    const std::uint8_t* data = nullptr;
    ArImage_getWidth(session.get(), held, &width);
    ArImage_getHeight(session.get(), held, &height);
    ArImage_getPlaneRowStride(session.get(), held, 0, &stride);
    ArImage_getPlaneData(session.get(), held, 0, &data, &length);
    const std::span bytes(data, static_cast<std::size_t>(length));
    publisher.setDepth(getTerms(AR_COORDINATES_2D_TEXTURE_NORMALIZED), {.bytes = bytes, .width = static_cast<std::uint32_t>(width), .height = static_cast<std::uint32_t>(height), .stride = static_cast<std::uint32_t>(stride)}, HAYLEN_XR_TRACKING_DEPTH_UNIT_MILLIMETERS);
}

// ARCore meets the plane beyond its outline too, which is no surface of the room, so a hit counts only within it.
void ArCoreTracker::cast(HaylenVec3 origin, HaylenVec3 direction, std::uint32_t kinds, std::vector<Hit>& hits) {
    const std::array<float, 3> start{origin.x, origin.y, origin.z};
    const std::array<float, 3> along{direction.x, direction.y, direction.z};
    ArFrame_hitTestRay(session.get(), frame.get(), start.data(), along.data(), results.get());
    std::int32_t count = 0;
    ArHitResultList_getSize(session.get(), results.get(), &count);
    for (std::int32_t index = 0; index < count; ++index) {
        ArHitResultList_getItem(session.get(), results.get(), index, result.get());
        ArTrackable* held = nullptr;
        ArHitResult_acquireTrackable(session.get(), result.get(), &held);
        const Trackable trackable(held);
        ArTrackableType type = AR_TRACKABLE_NOT_VALID;
        ArTrackable_getType(session.get(), held, &type);
        ArHitResult_getHitPose(session.get(), result.get(), place.get());
        const ArPose met = toPose(*place);

        Hit hit{.pose = ArPose::onSurface(met.getPosition(), met.rotate({0.0F, 1.0F, 0.0F}), direction)};
        if (type == AR_TRACKABLE_PLANE) {
            hit.kind = HAYLEN_XR_SESSION_HIT_KIND_PLANE;
            hit.plane = findPlane(*held, *place);
        } else if (type == AR_TRACKABLE_POINT && hasNormal(*held)) {
            hit.kind = HAYLEN_XR_SESSION_HIT_KIND_POINT;
        } else if (type == AR_TRACKABLE_DEPTH_POINT) {
            hit.kind = HAYLEN_XR_SESSION_HIT_KIND_DEPTH;
        } else {
            continue;
        }

        const bool outside = type == AR_TRACKABLE_PLANE && hit.plane == 0;
        if (!outside && asksFor(kinds, hit.kind)) {
            hits.push_back(hit);
        }
    }
}

std::uint64_t ArCoreTracker::addAnchor(const ArPose& pose) {
    const HaylenVec3 point = pose.getPosition();
    const HaylenQuat turned = pose.getOrientation();
    const std::array<float, 7> raw{turned.x, turned.y, turned.z, turned.w, point.x, point.y, point.z};
    ::ArPose* made = nullptr;
    ArPose_create(session.get(), raw.data(), &made);
    const Place wanted(made);
    ArAnchor* anchor = nullptr;
    const ArStatus status = ArSession_acquireNewAnchor(session.get(), made, &anchor);
    if (status == AR_ERROR_NOT_TRACKING) {
        throw ArFailure(HAYLEN_RESULT_FAILED, "ARCore does not know where the device is now, so it places no anchor. Add the anchor once \"session:locate('viewer', 'local')\" tells that it is tracked.");
    }

    check(status);
    placed.push_back({.id = nextId, .anchor = Anchor(anchor)});
    return nextId++;
}

bool ArCoreTracker::removeAnchor(std::uint64_t anchor) {
    const auto known = std::ranges::find(placed, anchor, &Placed::id);
    if (known == placed.end()) {
        return false;
    }

    ArAnchor_detach(session.get(), known->anchor.get());
    placed.erase(known);
    return true;
}

void ArCoreTracker::pause() {
    check(ArSession_pause(session.get()));
}

void ArCoreTracker::resume() {
    check(ArSession_resume(session.get()));
}

std::uint64_t ArCoreTracker::getNative(std::string_view name) const noexcept {
    if (name == "session") {
        return reinterpret_cast<std::uint64_t>(session.get());
    }

    return name == "frame" ? reinterpret_cast<std::uint64_t>(frame.get()) : 0;
}

ArPose ArCoreTracker::toPose(const ::ArPose& value) const {
    std::array<float, 7> raw{};
    ArPose_getPoseRaw(session.get(), &value, raw.data());
    return {{raw[4], raw[5], raw[6]}, {raw[0], raw[1], raw[2], raw[3]}};
}

ArTrackingState ArCoreTracker::getState(const ArTrackable& trackable) const {
    ArTrackingState state = AR_TRACKING_STATE_STOPPED;
    ArTrackable_getTrackingState(session.get(), &trackable, &state);
    return state;
}

ArPose ArCoreTracker::getMiddle(ArTrackable& plane) const {
    ArPlane_getCenterPose(session.get(), ArAsPlane(&plane), place.get());
    return toPose(*place);
}

ArPublisher::Terms ArCoreTracker::getTerms(ArCoordinates2dType image) const {
    constexpr std::array<float, 6> kCorners{0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F};
    std::array<float, 6> places{};
    ArFrame_transformCoordinates2d(session.get(), frame.get(), AR_COORDINATES_2D_VIEW_NORMALIZED, 3, kCorners.data(), image, places.data());
    return ArPublisher::Terms::fromCorners({places[0], places[1]}, {places[2], places[3]}, {places[4], places[5]});
}

// The number of the plane that holds the pose within its outline, or 0.
std::uint64_t ArCoreTracker::findPlane(ArTrackable& trackable, const ::ArPose& pose) const {
    std::int32_t inside = 0;
    ArPlane_isPoseInPolygon(session.get(), ArAsPlane(&trackable), &pose, &inside);
    const auto known = std::ranges::find_if(planes, [&trackable](const Plane& plane) { return plane.trackable.get() == &trackable; });
    return inside == 0 || known == planes.end() ? 0 : known->id;
}

// A feature point stands on a surface whose slope ARCore may not know, and a hit names the normal of its surface.
bool ArCoreTracker::hasNormal(ArTrackable& point) const {
    ArPointOrientationMode mode = AR_POINT_ORIENTATION_INITIALIZED_TO_IDENTITY;
    ArPoint_getOrientationMode(session.get(), ArAsPoint(&point), &mode);
    return mode == AR_POINT_ORIENTATION_ESTIMATED_SURFACE_NORMAL;
}

// Throws the sentence of a status that is no success. The number of a status that has none leads to the page of its meaning.
void ArCoreTracker::check(ArStatus status) {
    switch (status) {
    case AR_SUCCESS:
        return;
    case AR_ERROR_CAMERA_PERMISSION_NOT_GRANTED:
        throw ArFailure(HAYLEN_RESULT_DENIED, "The person keeps the camera from the app. Ask for it with \"deviceCamera.requestPermission('camera')\".");
    case AR_ERROR_CAMERA_NOT_AVAILABLE:
        throw ArFailure(HAYLEN_RESULT_FAILED, "Another app or another part of this app uses the camera, so ARCore does not get it.");
    case AR_UNAVAILABLE_ARCORE_NOT_INSTALLED:
    case AR_UNAVAILABLE_APK_TOO_OLD:
        throw ArFailure(HAYLEN_RESULT_UNSUPPORTED, "The device lacks the Google Play Services for AR that this app needs, which the Play Store installs.");
    case AR_UNAVAILABLE_SDK_TOO_OLD:
        throw ArFailure(HAYLEN_RESULT_UNSUPPORTED, "The Google Play Services for AR of the device no longer serve this version of the app. Update the plugin \"augmented-reality\".");
    case AR_UNAVAILABLE_DEVICE_NOT_COMPATIBLE:
    case AR_ERROR_UNSUPPORTED_CONFIGURATION:
        throw ArFailure(HAYLEN_RESULT_UNSUPPORTED, "This device does not run ARCore the way that the session asks for.");
    default:
        throw ArFailure(HAYLEN_RESULT_FAILED, "ARCore stopped with the status " + std::to_string(status) + ". The log of the device, which \"adb logcat\" shows, tells why.");
    }
}

void ArCoreTracker::letGo(void* buffer) noexcept {
    AHardwareBuffer_release(static_cast<AHardwareBuffer*>(buffer));
}

// The release that follows lets go of the buffer, so the plugin has nothing to do once the GPU read it.
void ArCoreTracker::ignore(void*, const HaylenStruct*) noexcept {}

} // namespace augmented_reality
