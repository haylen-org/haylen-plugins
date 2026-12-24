#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#import <ARKit/ARKit.h>
#import <UIKit/UIKit.h>

#include "../ArFeatures.hpp"
#include "../ArTracker.hpp"
#import "HaylenArSessionDelegate.h"

namespace augmented_reality_plugin {

// Follows the device and the room, and the body or the face of a person, with ARKit on the main thread, which runs the frames of the app. The system itself takes the camera from the session in the background and gives it back.
class ArKitTracker final : public ArTracker {
  public:
    ArKitTracker(HaylenObject windowHandles, ArFeatures& asked);
    ~ArKitTracker() override;

    [[nodiscard]] std::optional<Sight> read(HaylenVec2 size) override;
    [[nodiscard]] std::optional<float> getFloor() const override;
    void publish(ArPublisher& publisher, bool everything) override;
    void cast(HaylenVec3 origin, HaylenVec3 direction, std::uint32_t kinds, std::vector<Hit>& hits) override;
    [[nodiscard]] std::uint64_t addAnchor(const ArPose& pose) override;
    [[nodiscard]] bool removeAnchor(std::uint64_t anchor) override;
    void pause() override {}
    void resume() override {}
    [[nodiscard]] std::uint64_t getNative(std::string_view name) const noexcept override;

  private:
    // An anchor of ARKit under the number that the engine knows it by.
    struct Known {
        std::uint64_t id = 0;
        ARAnchor* anchor = nil;
    };

    // The joints of the skeleton of ARKit that the body of the engine takes, in the order of `ArPublisher::setBody`. Three of the seven joints of the spine stand for its lower end, its middle and the one that the shoulders and the neck hang on.
    // clang-format off
    static constexpr std::array<std::string_view, ArPublisher::kJoints> kJointNames{
        "hips_joint", "spine_1_joint", "spine_4_joint", "spine_7_joint", "neck_1_joint", "head_joint",
        "left_shoulder_1_joint", "left_arm_joint", "left_forearm_joint", "left_hand_joint",
        "right_shoulder_1_joint", "right_arm_joint", "right_forearm_joint", "right_hand_joint",
        "left_upLeg_joint", "left_leg_joint", "left_foot_joint", "left_toes_joint",
        "right_upLeg_joint", "right_leg_joint", "right_foot_joint", "right_toes_joint",
    };
    // clang-format on

    // A joint of the skeleton of ARKit: its place in the list of joints and its pose in the T of that skeleton.
    struct Bone {
        std::size_t index = 0;
        ArPose rest;
    };

    [[nodiscard]] static ARConfiguration* configure(ArFeatures& asked);
    [[nodiscard]] static ARBodyTrackingConfiguration* makeBody();
    [[nodiscard]] static ARFaceTrackingConfiguration* makeFace();
    [[nodiscard]] static ARWorldTrackingConfiguration* makeRoom(ArFeatures& asked);

    // Whether the session shows the front camera, which is where a session that asks for a face and for nothing of the room sees it.
    [[nodiscard]] static bool facesPerson(const ArFeatures& asked) noexcept;
    [[nodiscard]] static std::array<Bone, ArPublisher::kJoints> readSkeleton();
    [[nodiscard]] static ArPose toPose(simd_float4x4 matrix) noexcept;
    [[nodiscard]] static simd_float4x4 toMatrix(const ArPose& pose) noexcept;
    [[nodiscard]] static std::array<float, 16> toColumns(simd_float4x4 matrix) noexcept;
    [[nodiscard]] static std::string_view getLabel(ARPlaneClassification classification) noexcept;
    [[nodiscard]] static std::uint32_t getMatrix(CVPixelBufferRef image) noexcept;
    [[nodiscard]] static HaylenVec2 toImage(CGAffineTransform fromView, CGFloat x, CGFloat y) noexcept;

    [[nodiscard]] UIInterfaceOrientation getOrientation() const;
    [[nodiscard]] Known* find(NSUUID* identifier) noexcept;
    void checkFailure() const;
    void takeAnchors(ArPublisher& publisher);
    void publishAnchor(ArPublisher& publisher, const Known& known);
    void publishPlane(ArPublisher& publisher, std::uint64_t id, ARPlaneAnchor* plane);
    void publishMesh(ArPublisher& publisher, std::uint64_t id, ARMeshAnchor* mesh);
    void publishBody(ArPublisher& publisher) const;
    void publishFace(ArPublisher& publisher) const;
    void publishCamera(ArPublisher& publisher, ARFrame* frame) const;
    void publishDepth(ArPublisher& publisher, ARFrame* frame) const;
    void castInto(HaylenVec3 origin, HaylenVec3 direction, ARRaycastTarget target, std::uint32_t kind, std::vector<Hit>& hits);

    static void letGo(void* image) noexcept;
    static HaylenResult ignore(void* user, const HaylenStruct* arguments, HaylenError* error) noexcept;

    HaylenObject handles;
    ArFeatures features;
    ARSession* session = nil;
    HaylenArSessionDelegate* delegate = nil;
    ARFrame* newest = nil;
    Sight sight;
    bool fresh = false;
    UIInterfaceOrientation seenOrientation = UIInterfaceOrientationUnknown;
    HaylenVec2 seenSize{};
    ArPublisher::Terms terms;
    std::vector<Known> anchors;
    std::vector<std::uint64_t> placed;
    ARBodyAnchor* body = nil;
    ARFaceAnchor* face = nil;
    std::array<Bone, ArPublisher::kJoints> skeleton{};
    std::uint64_t nextId = 1;
    std::vector<HaylenVec2> outline;
    std::vector<HaylenVec3> vertices;
    std::vector<std::uint32_t> indices;
};

} // namespace augmented_reality_plugin
