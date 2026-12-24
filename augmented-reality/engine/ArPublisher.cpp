#include "ArPublisher.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "ArFailure.hpp"
#include "Contract.hpp"

namespace augmented_reality_plugin {

// Runs a function of the engine and keeps the sentence that it writes, which an `ArFailure` carries on for a result that the caller does not accept.
template <typename Call> HaylenResult ArPublisher::ask(std::initializer_list<HaylenResult> accepted, Call&& call) const {
    std::string message;
    // clang-format off
    HaylenError error{&message, [](void* user, HaylenString text, HaylenString) {
        static_cast<std::string*>(user)->assign(text.data, text.size);
    }};
    // clang-format on
    const HaylenResult result = call(&error);
    if (std::ranges::find(accepted, result) == accepted.end()) {
        throw ArFailure(result, message);
    }

    return result;
}

void ArPublisher::setPlane(std::uint64_t id, const ArPose& pose, std::uint32_t alignment, std::string_view label, std::span<const HaylenVec2> outline) {
    HaylenXrTrackingPlane plane{};
    plane.header.type = HAYLEN_XR_TRACKING_PLANE_TYPE;
    plane.id = id;
    plane.pose = toSession.compose(pose).toPose();
    plane.alignment = alignment;
    plane.label = Contract::text(label);
    ask({HAYLEN_RESULT_OK}, [&](HaylenError* error) { return getTable().setPlane(tracking.self, &plane, outline.data(), outline.size(), error); });
    if (std::ranges::find(planes, id) == planes.end()) {
        planes.push_back(id);
    }
}

void ArPublisher::removePlane(std::uint64_t id) {
    if (std::erase(planes, id) > 0) {
        ask({HAYLEN_RESULT_OK}, [&](HaylenError* error) { return getTable().removePlane(tracking.self, id, error); });
    }
}

void ArPublisher::setMesh(std::uint64_t id, const ArPose& pose, std::span<const HaylenVec3> vertices, std::span<const std::uint32_t> indices) {
    HaylenXrTrackingSceneMesh mesh{};
    mesh.header.type = HAYLEN_XR_TRACKING_SCENE_MESH_TYPE;
    mesh.id = id;
    mesh.pose = toSession.compose(pose).toPose();
    mesh.label = Contract::text({});
    ask({HAYLEN_RESULT_OK}, [&](HaylenError* error) { return getTable().setMesh(tracking.self, &mesh, vertices.data(), vertices.size(), indices.data(), indices.size(), error); });
    if (std::ranges::find(meshes, id) == meshes.end()) {
        meshes.push_back(id);
    }
}

void ArPublisher::removeMesh(std::uint64_t id) {
    if (std::erase(meshes, id) > 0) {
        ask({HAYLEN_RESULT_OK}, [&](HaylenError* error) { return getTable().removeMesh(tracking.self, id, error); });
    }
}

void ArPublisher::setAnchor(std::uint64_t id, const ArPose& pose, bool tracked) {
    HaylenXrTrackingAnchor anchor{};
    anchor.header.type = HAYLEN_XR_TRACKING_ANCHOR_TYPE;
    anchor.id = id;
    anchor.location = locate(pose, tracked);
    anchor.persistentId = Contract::text({});
    anchor.label = Contract::text({});
    ask({HAYLEN_RESULT_OK}, [&](HaylenError* error) { return getTable().setAnchor(tracking.self, &anchor, error); });
}

void ArPublisher::setHits(std::uint64_t test, std::span<const HaylenXrTrackingHit> hits) {
    ask({HAYLEN_RESULT_OK}, [&](HaylenError* error) { return getTable().setHits(tracking.self, test, hits.data(), hits.size(), error); });
}

bool ArPublisher::setCamera(const Terms& terms, const HaylenGpuPlatformFrame& frame, double timestamp, HaylenCallback released) {
    HaylenXrTrackingCameraImage image{};
    image.header.type = HAYLEN_XR_TRACKING_CAMERA_IMAGE_TYPE;
    image.u = terms.u;
    image.v = terms.v;
    return ask({HAYLEN_RESULT_OK, HAYLEN_RESULT_UNSUPPORTED}, [&](HaylenError* error) { return getTable().setCamera(tracking.self, &image, &frame, timestamp, released, error); }) == HAYLEN_RESULT_OK;
}

void ArPublisher::setCameraPixels(const Terms& terms, const Pixels& pixels, double timestamp) {
    HaylenXrTrackingCameraImage image{};
    image.header.type = HAYLEN_XR_TRACKING_CAMERA_IMAGE_TYPE;
    image.u = terms.u;
    image.v = terms.v;
    HaylenXrTrackingCameraPixels frame{};
    frame.header.type = HAYLEN_XR_TRACKING_CAMERA_PIXELS_TYPE;
    frame.pixels = {pixels.bytes.data(), pixels.bytes.size()};
    frame.width = pixels.width;
    frame.height = pixels.height;
    frame.stride = pixels.stride;
    frame.timestamp = timestamp;
    ask({HAYLEN_RESULT_OK}, [&](HaylenError* error) { return getTable().setCameraPixels(tracking.self, &image, &frame, error); });
}

void ArPublisher::setLight(const Light& light) {
    HaylenXrTrackingLight estimate{};
    estimate.header.type = HAYLEN_XR_TRACKING_LIGHT_TYPE;
    estimate.ambientIntensity = light.ambientIntensity;
    estimate.ambientColor = light.ambientColor;
    estimate.mainIntensity = light.mainIntensity;
    estimate.mainColor = light.mainColor;
    estimate.mainDirection = toSession.rotate(light.mainDirection);
    const std::optional<ArHarmonics::Coefficients> harmonics = light.harmonics ? std::optional(ArHarmonics::rotate(*light.harmonics, toSession)) : std::nullopt;
    const HaylenVec3* first = harmonics ? harmonics->data() : nullptr;
    const std::size_t count = harmonics ? harmonics->size() : 0;
    ask({HAYLEN_RESULT_OK}, [&](HaylenError* error) { return getTable().setLight(tracking.self, &estimate, first, count, error); });
    lit = true;
}

void ArPublisher::removeLight() {
    if (std::exchange(lit, false)) {
        ask({HAYLEN_RESULT_OK}, [&](HaylenError* error) { return getTable().removeLight(tracking.self, error); });
    }
}

void ArPublisher::setDepth(const Terms& terms, const Pixels& pixels, std::uint32_t unit) {
    HaylenXrTrackingDepth depth{};
    depth.header.type = HAYLEN_XR_TRACKING_DEPTH_TYPE;
    depth.pixels = {pixels.bytes.data(), pixels.bytes.size()};
    depth.width = pixels.width;
    depth.height = pixels.height;
    depth.stride = pixels.stride;
    depth.unit = unit;
    depth.u = terms.u;
    depth.v = terms.v;
    ask({HAYLEN_RESULT_OK}, [&](HaylenError* error) { return getTable().setDepth(tracking.self, &depth, error); });
    deep = true;
}

void ArPublisher::removeDepth() {
    if (std::exchange(deep, false)) {
        ask({HAYLEN_RESULT_OK}, [&](HaylenError* error) { return getTable().removeDepth(tracking.self, 0, error); });
    }
}

// Neither system tells how sure it is of a joint, so each one that it follows has the confidence 1.
void ArPublisher::setBody(const std::array<Joint, kJoints>& joints) {
    std::array<HaylenXrTrackingBodyJoint, kJoints> body{};
    for (std::size_t index = 0; index < kJoints; ++index) {
        body[index].header.type = HAYLEN_XR_TRACKING_BODY_JOINT_TYPE;
        body[index].location = locate(joints[index].pose, joints[index].tracked);
        body[index].confidence = joints[index].tracked ? 1.0F : 0.0F;
    }

    ask({HAYLEN_RESULT_OK}, [&](HaylenError* error) { return getTable().setBody(tracking.self, body.data(), body.size(), error); });
    embodied = true;
}

void ArPublisher::removeBody() {
    if (std::exchange(embodied, false)) {
        getTable().removeBody(tracking.self);
    }
}

void ArPublisher::setFace(const ArPose& head, const std::array<float, kExpressions>& weights) {
    HaylenXrTrackingFace face{};
    face.header.type = HAYLEN_XR_TRACKING_FACE_TYPE;
    face.location = locate(head, true);
    face.upperConfidence = 1.0F;
    face.lowerConfidence = 1.0F;
    ask({HAYLEN_RESULT_OK}, [&](HaylenError* error) { return getTable().setFace(tracking.self, &face, weights.data(), weights.size(), error); });
    faced = true;
}

void ArPublisher::removeFace() {
    if (std::exchange(faced, false)) {
        getTable().removeFace(tracking.self);
    }
}

HaylenXrSessionLocation ArPublisher::locate(const ArPose& pose, bool tracked) const noexcept {
    HaylenXrSessionLocation location{};
    location.header.type = HAYLEN_XR_SESSION_LOCATION_TYPE;
    location.tracked = tracked;
    location.pose = toSession.compose(pose).toPose();
    return location;
}

} // namespace augmented_reality_plugin
