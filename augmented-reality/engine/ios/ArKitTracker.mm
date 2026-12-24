#include "ArKitTracker.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <span>
#include <string>

#import <CoreVideo/CoreVideo.h>
#import <UIKit/UIKit.h>
#include <haylen/contract/c/HaylenGpu.h>
#include <haylen/contract/c/HaylenPlatform.h>

#include "../ArFailure.hpp"
#include "../ArLight.hpp"

namespace augmented_reality_plugin {

ArKitTracker::ArKitTracker(HaylenObject windowHandles, ArFeatures& asked) : handles(windowHandles) {
    ARConfiguration* configuration = configure(asked);
    features = asked;
    if (features.has(ArFeatures::kBody)) {
        skeleton = readSkeleton();
    }

    delegate = [[HaylenArSessionDelegate alloc] init];
    session = [[ARSession alloc] init];
    session.delegate = delegate;
    [session runWithConfiguration:configuration];
}

ArKitTracker::~ArKitTracker() {
    session.delegate = nil;
    [session pause];
}

// ARKit follows a body, a face before the front camera or the room, each with a configuration of its own, so the features that the chosen one lacks leave the session.
ARConfiguration* ArKitTracker::configure(ArFeatures& asked) {
    if (asked.has(ArFeatures::kBody) && !ARBodyTrackingConfiguration.isSupported) {
        asked.refuse(ArFeatures::kBody, "This device follows no body of a person, which takes an iPhone or an iPad with an A12 processor or a later one.");
    }

    asked.separate(ArFeatures::kBody, ArFeatures::kFace, "ARKit follows the body of a person or a face in one session, not both.");
    asked.separate(ArFeatures::kBody, ArFeatures::kMeshes, "ARKit builds no meshes of the room in a session that follows the body of a person.");
    if (![ARBodyTrackingConfiguration supportsFrameSemantics:ARFrameSemanticBodyDetection | ARFrameSemanticSmoothedSceneDepth]) {
        asked.separate(ArFeatures::kBody, ArFeatures::kDepth, "This device measures no depth of the room in a session that follows the body of a person.");
    }

    if (facesPerson(asked) && !ARFaceTrackingConfiguration.isSupported) {
        asked.refuse(ArFeatures::kFace, "This device follows no face, which takes an iPhone or an iPad with the Apple Neural Engine.");
    } else if (asked.has(ArFeatures::kFace) && !facesPerson(asked) && !ARWorldTrackingConfiguration.supportsUserFaceTracking) {
        asked.refuse(ArFeatures::kFace, "This device does not follow the face of the person while it shows the room. A session that asks for \"faceTracking\" without hit tests, planes, meshes and depth shows the front camera instead.");
    }

    ARConfiguration* configuration = nil;
    if (asked.has(ArFeatures::kBody)) {
        configuration = makeBody();
    } else if (facesPerson(asked)) {
        configuration = makeFace();
    } else {
        configuration = makeRoom(asked);
    }

    configuration.worldAlignment = ARWorldAlignmentGravity;
    configuration.lightEstimationEnabled = asked.has(ArFeatures::kLight);
    if (asked.has(ArFeatures::kDepth)) {
        const ARFrameSemantics semantics = configuration.frameSemantics | ARFrameSemanticSmoothedSceneDepth;
        if ([configuration.class supportsFrameSemantics:semantics]) {
            configuration.frameSemantics = semantics;
        } else {
            asked.refuse(ArFeatures::kDepth, "This device measures no depth of the room, which takes an iPhone or an iPad with a LiDAR scanner.");
        }
    }

    return configuration;
}

bool ArKitTracker::facesPerson(const ArFeatures& asked) noexcept {
    const bool room = asked.has(ArFeatures::kHitTest) || asked.has(ArFeatures::kPlanes) || asked.has(ArFeatures::kMeshes) || asked.has(ArFeatures::kDepth);
    return asked.has(ArFeatures::kFace) && !room;
}

// The size of the person tells how far away they stand, which ARKit otherwise reads as if every person were as tall as its skeleton.
ARBodyTrackingConfiguration* ArKitTracker::makeBody() {
    ARBodyTrackingConfiguration* configuration = [[ARBodyTrackingConfiguration alloc] init];
    configuration.planeDetection = ARPlaneDetectionHorizontal | ARPlaneDetectionVertical;
    configuration.environmentTexturing = AREnvironmentTexturingNone;
    configuration.automaticSkeletonScaleEstimationEnabled = YES;
    return configuration;
}

// The back camera follows the device in the room where it runs next to the front one, so the anchors of the app stay in their place.
ARFaceTrackingConfiguration* ArKitTracker::makeFace() {
    ARFaceTrackingConfiguration* configuration = [[ARFaceTrackingConfiguration alloc] init];
    configuration.worldTrackingEnabled = ARFaceTrackingConfiguration.supportsWorldTracking;
    return configuration;
}

// The planes are found for every session, since the spaces on the floor and the hit tests need them, and reach the app only with their feature.
ARWorldTrackingConfiguration* ArKitTracker::makeRoom(ArFeatures& asked) {
    ARWorldTrackingConfiguration* configuration = [[ARWorldTrackingConfiguration alloc] init];
    configuration.planeDetection = ARPlaneDetectionHorizontal | ARPlaneDetectionVertical;
    configuration.environmentTexturing = AREnvironmentTexturingNone;
    configuration.userFaceTrackingEnabled = asked.has(ArFeatures::kFace);

    if (asked.has(ArFeatures::kMeshes)) {
        if ([ARWorldTrackingConfiguration supportsSceneReconstruction:ARSceneReconstructionMesh]) {
            configuration.sceneReconstruction = ARSceneReconstructionMesh;
        } else {
            asked.refuse(ArFeatures::kMeshes, "This device builds no meshes of the room, which takes an iPhone or an iPad with a LiDAR scanner.");
        }
    }

    return configuration;
}

// The skeleton of ARKit rests in a T that looks along the positive z axis.
std::array<ArKitTracker::Bone, ArPublisher::kJoints> ArKitTracker::readSkeleton() {
    ARSkeletonDefinition* definition = ARSkeletonDefinition.defaultBody3DSkeletonDefinition;
    ARSkeleton3D* neutral = definition.neutralBodySkeleton3D;
    std::array<Bone, ArPublisher::kJoints> bones{};
    for (std::size_t joint = 0; joint < bones.size(); ++joint) {
        const std::string name(kJointNames[joint]);
        const NSUInteger index = [definition indexForJointName:@(name.c_str())];
        if (neutral == nil || index == static_cast<NSUInteger>(NSNotFound)) {
            throw ArFailure(HAYLEN_RESULT_FAILED, "The body that ARKit follows on this version of the system has no joint \"" + name + "\". Open the session without the feature \"bodyTracking\".");
        }

        bones[joint] = {.index = index, .rest = toPose(neutral.jointModelTransforms[index])};
    }

    return bones;
}

// The pose of a frame is the one of the sensor, whose x axis runs along the long side of the device, while the matrix of a view turns with the screen.
std::optional<ArTracker::Sight> ArKitTracker::read(HaylenVec2 size) {
    checkFailure();
    newest = session.currentFrame;
    if (newest == nil) {
        return std::nullopt;
    }

    const UIInterfaceOrientation orientation = getOrientation();
    const CGSize viewport = CGSizeMake(std::max(size.x, 1.0F), std::max(size.y, 1.0F));
    ARCamera* camera = newest.camera;
    const bool uncertain = camera.trackingState == ARTrackingStateLimited && (camera.trackingStateReason == ARTrackingStateReasonExcessiveMotion || camera.trackingStateReason == ARTrackingStateReasonInsufficientFeatures);
    sight.tracked = camera.trackingState == ARTrackingStateNormal || uncertain;
    sight.viewer = toPose(simd_inverse([camera viewMatrixForOrientation:orientation]));
    sight.lens = ArLens::fromProjection(toColumns([camera projectionMatrixForOrientation:orientation viewportSize:viewport zNear:0.1 zFar:100.0]));
    fresh = newest.timestamp != sight.time || orientation != seenOrientation || size.x != seenSize.x || size.y != seenSize.y;
    seenOrientation = orientation;
    seenSize = size;
    sight.time = newest.timestamp;

    const CGAffineTransform toView = [newest displayTransformForOrientation:orientation viewportSize:viewport];
    const CGAffineTransform fromView = CGAffineTransformInvert(toView);
    terms = ArPublisher::Terms::fromCorners(toImage(fromView, 0.0, 0.0), toImage(fromView, 1.0, 0.0), toImage(fromView, 0.0, 1.0));
    return sight;
}

// A plane that ARKit knows as the floor comes before every other level one, which may be the ground below a balcony.
std::optional<float> ArKitTracker::getFloor() const {
    std::optional<float> known;
    std::optional<float> lowest;
    for (const Known& entry : anchors) {
        if (![entry.anchor isKindOfClass:ARPlaneAnchor.class]) {
            continue;
        }

        ARPlaneAnchor* plane = static_cast<ARPlaneAnchor*>(entry.anchor);
        if (plane.alignment != ARPlaneAnchorAlignmentHorizontal) {
            continue;
        }

        const float height = simd_mul(plane.transform, simd_make_float4(plane.center, 1.0F)).y;
        lowest = std::min(lowest.value_or(height), height);
        if (plane.classification == ARPlaneClassificationFloor) {
            known = std::min(known.value_or(height), height);
        }
    }

    return known ? known : lowest;
}

// A display that shows more frames than the camera takes sees each of them more than once, and the engine gets it once. The frame leaves the tracker right after it went out, since ARKit stops handing out images once an app holds several frames.
void ArKitTracker::publish(ArPublisher& publisher, bool everything) {
    takeAnchors(publisher);
    if (everything) {
        for (const Known& known : anchors) {
            publishAnchor(publisher, known);
        }

        publishBody(publisher);
        publishFace(publisher);
    }

    for (const std::uint64_t id : placed) {
        const auto known = std::ranges::find(anchors, id, &Known::id);
        publisher.setAnchor(id, toPose(known->anchor.transform), sight.tracked);
    }

    ARFrame* frame = newest;
    newest = nil;
    if (!fresh) {
        return;
    }

    publishCamera(publisher, frame);
    if (features.has(ArFeatures::kDepth)) {
        publishDepth(publisher, frame);
    }

    ARLightEstimate* light = frame.lightEstimate;
    if (features.has(ArFeatures::kLight) && light != nil) {
        publisher.setLight(ArLight::fromExposure(static_cast<float>(light.ambientIntensity), static_cast<float>(light.ambientColorTemperature)));
    }
}

// The anchors that the app places in its session of ARKit through `getNative`, such as the ones of images, stay its own.
void ArKitTracker::takeAnchors(ArPublisher& publisher) {
    for (NSUUID* identifier in [delegate takeRemoved]) {
        if ([body.identifier isEqual:identifier]) {
            body = nil;
            publishBody(publisher);
        } else if ([face.identifier isEqual:identifier]) {
            face = nil;
            publishFace(publisher);
        }

        const Known* known = find(identifier);
        if (known == nullptr || std::ranges::find(placed, known->id) != placed.end()) {
            continue;
        }

        const std::uint64_t id = known->id;
        publisher.removePlane(id);
        publisher.removeMesh(id);
        std::erase_if(anchors, [id](const Known& entry) { return entry.id == id; });
    }

    for (ARAnchor* anchor in [delegate takeChanged].allValues) {
        if ([anchor isKindOfClass:ARBodyAnchor.class]) {
            body = static_cast<ARBodyAnchor*>(anchor);
            publishBody(publisher);
            continue;
        }

        if ([anchor isKindOfClass:ARFaceAnchor.class]) {
            face = static_cast<ARFaceAnchor*>(anchor);
            publishFace(publisher);
            continue;
        }

        Known* known = find(anchor.identifier);
        if (known == nullptr) {
            if (![anchor isKindOfClass:ARPlaneAnchor.class] && ![anchor isKindOfClass:ARMeshAnchor.class]) {
                continue;
            }

            known = &anchors.emplace_back(Known{.id = nextId++, .anchor = anchor});
        }

        known->anchor = anchor;
        publishAnchor(publisher, *known);
    }
}

void ArKitTracker::publishAnchor(ArPublisher& publisher, const Known& known) {
    if ([known.anchor isKindOfClass:ARPlaneAnchor.class] && features.has(ArFeatures::kPlanes)) {
        publishPlane(publisher, known.id, static_cast<ARPlaneAnchor*>(known.anchor));
    } else if ([known.anchor isKindOfClass:ARMeshAnchor.class] && features.has(ArFeatures::kMeshes)) {
        publishMesh(publisher, known.id, static_cast<ARMeshAnchor*>(known.anchor));
    }
}

// The outline of ARKit lies around the anchor of the plane, and the one of the engine around its middle.
void ArKitTracker::publishPlane(ArPublisher& publisher, std::uint64_t id, ARPlaneAnchor* plane) {
    const std::span<const simd_float3> boundary(plane.geometry.boundaryVertices, plane.geometry.boundaryVertexCount);
    if (boundary.size() < 3) {
        return;
    }

    const simd_float3 middle = plane.center;
    outline.clear();
    for (const simd_float3 point : boundary) {
        outline.push_back({point.x - middle.x, point.z - middle.z});
    }

    const ArPose pose = toPose(plane.transform).compose({{middle.x, middle.y, middle.z}, {0.0F, 0.0F, 0.0F, 1.0F}});
    const std::uint32_t alignment = plane.alignment == ARPlaneAnchorAlignmentVertical ? HAYLEN_XR_TRACKING_PLANE_ALIGNMENT_VERTICAL : HAYLEN_XR_TRACKING_PLANE_ALIGNMENT_HORIZONTAL;
    publisher.setPlane(id, pose, alignment, getLabel(plane.classification), outline);
}

// The buffers of a mesh are shared with the processor, whose vertices are three floats and whose indices are 32 bits wide.
void ArKitTracker::publishMesh(ArPublisher& publisher, std::uint64_t id, ARMeshAnchor* mesh) {
    ARGeometrySource* points = mesh.geometry.vertices;
    ARGeometryElement* faces = mesh.geometry.faces;
    if (points.format != MTLVertexFormatFloat3 || faces.primitiveType != ARGeometryPrimitiveTypeTriangle || faces.bytesPerIndex != sizeof(std::uint32_t)) {
        throw ArFailure(HAYLEN_RESULT_FAILED, "ARKit handed out a mesh of the room in a form that the plugin \"augmented-reality\" does not read. Open the session without the feature \"meshDetection\".");
    }

    vertices.resize(static_cast<std::size_t>(points.count));
    const auto* point = static_cast<const std::byte*>(points.buffer.contents) + points.offset;
    for (HaylenVec3& vertex : vertices) {
        std::memcpy(&vertex, point, sizeof(vertex));
        point += points.stride;
    }

    indices.resize(static_cast<std::size_t>(faces.count * faces.indexCountPerPrimitive));
    if (!indices.empty()) {
        std::memcpy(indices.data(), faces.buffer.contents, indices.size() * sizeof(std::uint32_t));
    }

    publisher.setMesh(id, toPose(mesh.transform), vertices, indices);
}

// The skeleton has the size of its own person, so its joints move out from the hips by the size that ARKit estimates of the one it sees.
void ArKitTracker::publishBody(ArPublisher& publisher) const {
    if (body == nil || !body.isTracked) {
        publisher.removeBody();
        return;
    }

    const ArPose hips = toPose(body.transform);
    const auto size = static_cast<float>(body.estimatedScaleFactor);
    ARSkeleton3D* seen = body.skeleton;
    std::array<ArPublisher::Joint, ArPublisher::kJoints> joints{};
    for (std::size_t joint = 0; joint < joints.size(); ++joint) {
        const Bone& bone = skeleton[joint];
        const ArPose place = toPose(seen.jointModelTransforms[bone.index]);
        const ArPose scaled(ArPose::scale(place.getPosition(), size), place.getOrientation());
        joints[joint] = {.pose = hips.compose(scaled).turnFrom(bone.rest).turnAround(), .tracked = static_cast<bool>([seen isJointTracked:static_cast<NSInteger>(bone.index)])};
    }

    publisher.setBody(joints);
}

// The face of ARKit looks along the positive z axis.
void ArKitTracker::publishFace(ArPublisher& publisher) const {
    if (face == nil || !face.isTracked) {
        publisher.removeFace();
        return;
    }

    // clang-format off
    const std::array<ARBlendShapeLocation, ArPublisher::kExpressions> names{
        ARBlendShapeLocationEyeBlinkLeft, ARBlendShapeLocationEyeLookDownLeft, ARBlendShapeLocationEyeLookInLeft, ARBlendShapeLocationEyeLookOutLeft,
        ARBlendShapeLocationEyeLookUpLeft, ARBlendShapeLocationEyeSquintLeft, ARBlendShapeLocationEyeWideLeft,
        ARBlendShapeLocationEyeBlinkRight, ARBlendShapeLocationEyeLookDownRight, ARBlendShapeLocationEyeLookInRight, ARBlendShapeLocationEyeLookOutRight,
        ARBlendShapeLocationEyeLookUpRight, ARBlendShapeLocationEyeSquintRight, ARBlendShapeLocationEyeWideRight,
        ARBlendShapeLocationJawForward, ARBlendShapeLocationJawLeft, ARBlendShapeLocationJawRight, ARBlendShapeLocationJawOpen,
        ARBlendShapeLocationMouthClose, ARBlendShapeLocationMouthFunnel, ARBlendShapeLocationMouthPucker, ARBlendShapeLocationMouthLeft, ARBlendShapeLocationMouthRight,
        ARBlendShapeLocationMouthSmileLeft, ARBlendShapeLocationMouthSmileRight, ARBlendShapeLocationMouthFrownLeft, ARBlendShapeLocationMouthFrownRight,
        ARBlendShapeLocationMouthDimpleLeft, ARBlendShapeLocationMouthDimpleRight, ARBlendShapeLocationMouthStretchLeft, ARBlendShapeLocationMouthStretchRight,
        ARBlendShapeLocationMouthRollLower, ARBlendShapeLocationMouthRollUpper, ARBlendShapeLocationMouthShrugLower, ARBlendShapeLocationMouthShrugUpper,
        ARBlendShapeLocationMouthPressLeft, ARBlendShapeLocationMouthPressRight, ARBlendShapeLocationMouthLowerDownLeft, ARBlendShapeLocationMouthLowerDownRight,
        ARBlendShapeLocationMouthUpperUpLeft, ARBlendShapeLocationMouthUpperUpRight,
        ARBlendShapeLocationBrowDownLeft, ARBlendShapeLocationBrowDownRight, ARBlendShapeLocationBrowInnerUp, ARBlendShapeLocationBrowOuterUpLeft, ARBlendShapeLocationBrowOuterUpRight,
        ARBlendShapeLocationCheekPuff, ARBlendShapeLocationCheekSquintLeft, ARBlendShapeLocationCheekSquintRight,
        ARBlendShapeLocationNoseSneerLeft, ARBlendShapeLocationNoseSneerRight, ARBlendShapeLocationTongueOut,
    };
    // clang-format on

    NSDictionary<ARBlendShapeLocation, NSNumber*>* shapes = face.blendShapes;
    std::array<float, ArPublisher::kExpressions> weights{};
    for (std::size_t expression = 0; expression < weights.size(); ++expression) {
        weights[expression] = shapes[names[expression]].floatValue;
    }

    publisher.setFace(toPose(face.transform).turnAround(), weights);
}

// The engine reads the image on the GPU, and ARKit gets it back once that is done.
void ArKitTracker::publishCamera(ArPublisher& publisher, ARFrame* frame) const {
    CVPixelBufferRef image = frame.capturedImage;
    const OSType layout = CVPixelBufferGetPixelFormatType(image);
    const bool deep = layout == kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange || layout == kCVPixelFormatType_420YpCbCr10BiPlanarFullRange;
    const bool full = layout == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange || layout == kCVPixelFormatType_420YpCbCr10BiPlanarFullRange;

    HaylenGpuPlatformFrame shared{};
    shared.header.type = HAYLEN_GPU_PLATFORM_FRAME_TYPE;
    shared.kind = HAYLEN_GPU_FRAME_KIND_PIXEL_BUFFER;
    shared.handle = reinterpret_cast<std::uint64_t>(CVPixelBufferRetain(image));
    shared.width = static_cast<std::uint32_t>(CVPixelBufferGetWidth(image));
    shared.height = static_cast<std::uint32_t>(CVPixelBufferGetHeight(image));
    shared.format = deep ? HAYLEN_GPU_FRAME_FORMAT_P010 : HAYLEN_GPU_FRAME_FORMAT_NV12;
    shared.matrix = getMatrix(image);
    shared.range = full ? HAYLEN_GPU_COLOR_RANGE_FULL : HAYLEN_GPU_COLOR_RANGE_VIDEO;
    shared.chromaHandle = -1;
    shared.fence = -1;
    if (!publisher.setCamera(terms, shared, frame.timestamp, {.invoke = &ArKitTracker::ignore, .user = image, .release = &ArKitTracker::letGo})) {
        throw ArFailure(HAYLEN_RESULT_UNSUPPORTED, "The graphics API of the app takes no image of the camera of ARKit.");
    }
}

// The depth comes in the frame of the image that it belongs to, at a part of its size, and leaves the room of the frames without one as it was.
void ArKitTracker::publishDepth(ArPublisher& publisher, ARFrame* frame) const {
    ARDepthData* depth = frame.smoothedSceneDepth;
    if (depth == nil) {
        return;
    }

    CVPixelBufferRef map = depth.depthMap;
    if (CVPixelBufferLockBaseAddress(map, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess) {
        throw ArFailure(HAYLEN_RESULT_FAILED, "ARKit did not hand out the depth of the room.");
    }

    const std::size_t stride = CVPixelBufferGetBytesPerRow(map);
    const std::size_t height = CVPixelBufferGetHeight(map);
    const std::span bytes(static_cast<const std::uint8_t*>(CVPixelBufferGetBaseAddress(map)), stride * height);
    try {
        publisher.setDepth(terms, {.bytes = bytes, .width = static_cast<std::uint32_t>(CVPixelBufferGetWidth(map)), .height = static_cast<std::uint32_t>(height), .stride = static_cast<std::uint32_t>(stride)}, HAYLEN_XR_TRACKING_DEPTH_UNIT_METERS);
    } catch (...) {
        CVPixelBufferUnlockBaseAddress(map, kCVPixelBufferLock_ReadOnly);
        throw;
    }

    CVPixelBufferUnlockBaseAddress(map, kCVPixelBufferLock_ReadOnly);
}

// ARKit meets a surface that it has no plane of yet through its estimate, which the scanner of the device measures where it has one.
void ArKitTracker::cast(HaylenVec3 origin, HaylenVec3 direction, std::uint32_t kinds, std::vector<Hit>& hits) {
    if (asksFor(kinds, HAYLEN_XR_SESSION_HIT_KIND_PLANE)) {
        castInto(origin, direction, ARRaycastTargetExistingPlaneGeometry, HAYLEN_XR_SESSION_HIT_KIND_PLANE, hits);
    }

    if (asksFor(kinds, HAYLEN_XR_SESSION_HIT_KIND_DEPTH)) {
        castInto(origin, direction, ARRaycastTargetEstimatedPlane, HAYLEN_XR_SESSION_HIT_KIND_DEPTH, hits);
    }
}

void ArKitTracker::castInto(HaylenVec3 origin, HaylenVec3 direction, ARRaycastTarget target, std::uint32_t kind, std::vector<Hit>& hits) {
    ARRaycastQuery* query = [[ARRaycastQuery alloc] initWithOrigin:simd_make_float3(origin.x, origin.y, origin.z) direction:simd_make_float3(direction.x, direction.y, direction.z) allowingTarget:target alignment:ARRaycastTargetAlignmentAny];
    for (ARRaycastResult* result in [session raycast:query]) {
        const simd_float4x4 place = result.worldTransform;
        const HaylenVec3 point{place.columns[3].x, place.columns[3].y, place.columns[3].z};
        const HaylenVec3 normal = ArPose::normalize({place.columns[1].x, place.columns[1].y, place.columns[1].z});
        const Known* plane = kind == HAYLEN_XR_SESSION_HIT_KIND_PLANE && result.anchor != nil ? find(result.anchor.identifier) : nullptr;
        hits.push_back({.pose = ArPose::onSurface(point, normal, direction), .kind = kind, .plane = plane == nullptr ? 0 : plane->id});
    }
}

std::uint64_t ArKitTracker::addAnchor(const ArPose& pose) {
    ARAnchor* anchor = [[ARAnchor alloc] initWithName:@"haylen" transform:toMatrix(pose)];
    [session addAnchor:anchor];
    anchors.push_back({.id = nextId, .anchor = anchor});
    placed.push_back(nextId);
    return nextId++;
}

bool ArKitTracker::removeAnchor(std::uint64_t anchor) {
    if (std::erase(placed, anchor) == 0) {
        return false;
    }

    const auto known = std::ranges::find(anchors, anchor, &Known::id);
    [session removeAnchor:known->anchor];
    anchors.erase(known);
    return true;
}

std::uint64_t ArKitTracker::getNative(std::string_view name) const noexcept {
    return name == "session" ? reinterpret_cast<std::uint64_t>((__bridge void*)session) : 0;
}

void ArKitTracker::checkFailure() const {
    NSError* failure = delegate.failure;
    if (failure == nil) {
        return;
    }

    if ([failure.domain isEqualToString:ARErrorDomain] && failure.code == ARErrorCodeCameraUnauthorized) {
        throw ArFailure(HAYLEN_RESULT_DENIED, "The person keeps the camera from the app. They let the app use it in the Settings app of the device, in the page of the app.");
    }

    throw ArFailure(HAYLEN_RESULT_FAILED, "ARKit stopped following the room: " + std::string(failure.localizedDescription.UTF8String));
}

ArKitTracker::Known* ArKitTracker::find(NSUUID* identifier) noexcept {
    const auto known = std::ranges::find_if(anchors, [identifier](const Known& entry) { return [entry.anchor.identifier isEqual:identifier]; });
    return known == anchors.end() ? nullptr : &*known;
}

UIInterfaceOrientation ArKitTracker::getOrientation() const {
    HaylenPlatformNativeHandlesHandles current{};
    current.header.type = HAYLEN_PLATFORM_NATIVE_HANDLES_HANDLES_TYPE;
    static_cast<const HaylenPlatformNativeHandlesTable*>(handles.table)->get(handles.self, &current);
    UIWindowScene* scene = (__bridge UIWindowScene*)reinterpret_cast<void*>(current.scene);
    const UIInterfaceOrientation orientation = scene.effectiveGeometry.interfaceOrientation;
    return orientation == UIInterfaceOrientationUnknown ? UIInterfaceOrientationPortrait : orientation;
}

ArPose ArKitTracker::toPose(simd_float4x4 matrix) noexcept {
    return ArPose::fromColumns(toColumns(matrix));
}

simd_float4x4 ArKitTracker::toMatrix(const ArPose& pose) noexcept {
    const HaylenQuat turn = pose.getOrientation();
    const HaylenVec3 place = pose.getPosition();
    simd_float4x4 matrix = simd_matrix4x4(simd_quaternion(turn.x, turn.y, turn.z, turn.w));
    matrix.columns[3] = simd_make_float4(place.x, place.y, place.z, 1.0F);
    return matrix;
}

std::array<float, 16> ArKitTracker::toColumns(simd_float4x4 matrix) noexcept {
    std::array<float, 16> columns{};
    static_assert(sizeof(columns) == sizeof(matrix));
    std::memcpy(columns.data(), &matrix, sizeof(columns));
    return columns;
}

std::string_view ArKitTracker::getLabel(ARPlaneClassification classification) noexcept {
    switch (classification) {
    case ARPlaneClassificationWall:
        return "wall";
    case ARPlaneClassificationFloor:
        return "floor";
    case ARPlaneClassificationCeiling:
        return "ceiling";
    case ARPlaneClassificationTable:
        return "table";
    case ARPlaneClassificationSeat:
        return "seat";
    case ARPlaneClassificationWindow:
        return "window";
    case ARPlaneClassificationDoor:
        return "door";
    case ARPlaneClassificationNone:
        return {};
    }

    return {};
}

std::uint32_t ArKitTracker::getMatrix(CVPixelBufferRef image) noexcept {
    CFTypeRef matrix = CVBufferCopyAttachment(image, kCVImageBufferYCbCrMatrixKey, nullptr);
    if (matrix == nullptr) {
        return HAYLEN_GPU_COLOR_MATRIX_BT601;
    }

    const bool wide = CFEqual(matrix, kCVImageBufferYCbCrMatrix_ITU_R_2020) != 0;
    const bool high = CFEqual(matrix, kCVImageBufferYCbCrMatrix_ITU_R_709_2) != 0;
    CFRelease(matrix);
    return wide ? HAYLEN_GPU_COLOR_MATRIX_BT2020 : high ? HAYLEN_GPU_COLOR_MATRIX_BT709 : HAYLEN_GPU_COLOR_MATRIX_BT601;
}

HaylenVec2 ArKitTracker::toImage(CGAffineTransform fromView, CGFloat x, CGFloat y) noexcept {
    const CGPoint point = CGPointApplyAffineTransform(CGPointMake(x, y), fromView);
    return {static_cast<float>(point.x), static_cast<float>(point.y)};
}

void ArKitTracker::letGo(void* image) noexcept {
    CVPixelBufferRelease(static_cast<CVPixelBufferRef>(image));
}

// The release that follows lets go of the image, so the plugin has nothing to do once the GPU read it.
HaylenResult ArKitTracker::ignore(void*, const HaylenStruct*, HaylenError*) noexcept {
    return HAYLEN_RESULT_OK;
}

} // namespace augmented_reality_plugin
