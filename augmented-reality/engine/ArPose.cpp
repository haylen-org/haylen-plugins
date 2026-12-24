#include "ArPose.hpp"

#include <cmath>

namespace augmented_reality_plugin {

// The turn of the three axes takes the largest of the four parts of the quaternion first, so the division never loses the others.
ArPose ArPose::fromColumns(const std::array<float, 16>& columns) noexcept {
    const float xx = columns[0];
    const float yy = columns[5];
    const float zz = columns[10];
    HaylenQuat turn{};
    if (xx + yy + zz > 0.0F) {
        const float twice = std::sqrt(1.0F + xx + yy + zz) * 2.0F;
        turn = {(columns[6] - columns[9]) / twice, (columns[8] - columns[2]) / twice, (columns[1] - columns[4]) / twice, twice * 0.25F};
    } else if (xx > yy && xx > zz) {
        const float twice = std::sqrt(1.0F + xx - yy - zz) * 2.0F;
        turn = {twice * 0.25F, (columns[4] + columns[1]) / twice, (columns[8] + columns[2]) / twice, (columns[6] - columns[9]) / twice};
    } else if (yy > zz) {
        const float twice = std::sqrt(1.0F + yy - xx - zz) * 2.0F;
        turn = {(columns[4] + columns[1]) / twice, twice * 0.25F, (columns[9] + columns[6]) / twice, (columns[8] - columns[2]) / twice};
    } else {
        const float twice = std::sqrt(1.0F + zz - xx - yy) * 2.0F;
        turn = {(columns[8] + columns[2]) / twice, (columns[9] + columns[6]) / twice, twice * 0.25F, (columns[1] - columns[4]) / twice};
    }

    return {{columns[12], columns[13], columns[14]}, turn};
}

// A ray that meets a surface head on points along no side of it, so the pose then takes the side that lies nearest to an axis of the world.
ArPose ArPose::onSurface(HaylenVec3 point, HaylenVec3 normal, HaylenVec3 ray) noexcept {
    constexpr float kHeadOn = 0.001F;
    HaylenVec3 back = add(scale(ray, -1.0F), scale(normal, dot(ray, normal)));
    if (getLength(back) < kHeadOn) {
        const HaylenVec3 axis = std::abs(normal.z) < 0.9F ? HaylenVec3{0.0F, 0.0F, 1.0F} : HaylenVec3{0.0F, 1.0F, 0.0F};
        back = add(axis, scale(normal, -dot(axis, normal)));
    }

    const HaylenVec3 z = normalize(back);
    const HaylenVec3 x = cross(normal, z);
    return fromColumns({x.x, x.y, x.z, 0.0F, normal.x, normal.y, normal.z, 0.0F, z.x, z.y, z.z, 0.0F, point.x, point.y, point.z, 1.0F});
}

// A device that looks almost straight down or up, such as one that lies on a table, looks along the ground where its upper edge points.
ArPose ArPose::upright() const noexcept {
    constexpr float kSteep = 0.25F;
    HaylenVec3 ahead = rotate({0.0F, 0.0F, -1.0F});
    if (std::hypot(ahead.x, ahead.z) < kSteep) {
        const HaylenVec3 upper = rotate({0.0F, 1.0F, 0.0F});
        ahead = scale(upper, ahead.y < 0.0F ? 1.0F : -1.0F);
    }

    const float yaw = std::atan2(-ahead.x, -ahead.z);
    return {position, {0.0F, std::sin(yaw * 0.5F), 0.0F, std::cos(yaw * 0.5F)}};
}

ArPose ArPose::turnFrom(const ArPose& rest) const noexcept {
    return {position, multiply(orientation, conjugate(rest.orientation))};
}

ArPose ArPose::turnAround() const noexcept {
    return {position, multiply(orientation, {0.0F, 1.0F, 0.0F, 0.0F})};
}

ArPose ArPose::compose(const ArPose& child) const noexcept {
    return {apply(child.position), multiply(orientation, child.orientation)};
}

ArPose ArPose::inverse() const noexcept {
    const HaylenQuat turn = conjugate(orientation);
    const ArPose turned({0.0F, 0.0F, 0.0F}, turn);
    return {scale(turned.rotate(position), -1.0F), turn};
}

HaylenVec3 ArPose::apply(HaylenVec3 point) const noexcept {
    return add(rotate(point), position);
}

// The rotation of a vector by a quaternion of length 1, as `v + 2w (q × v) + 2 q × (q × v)`.
HaylenVec3 ArPose::rotate(HaylenVec3 vector) const noexcept {
    const HaylenQuat& q = orientation;
    const HaylenVec3 axis{q.x, q.y, q.z};
    const HaylenVec3 once = cross(axis, vector);
    const HaylenVec3 twice = cross(axis, once);
    return add(vector, scale(add(scale(once, q.w), twice), 2.0F));
}

HaylenXrSessionPose ArPose::toPose() const noexcept {
    HaylenXrSessionPose pose{};
    pose.header.type = HAYLEN_XR_SESSION_POSE_TYPE;
    pose.position = position;
    pose.orientation = orientation;
    return pose;
}

HaylenVec3 ArPose::add(HaylenVec3 first, HaylenVec3 second) noexcept {
    return {first.x + second.x, first.y + second.y, first.z + second.z};
}

HaylenVec3 ArPose::scale(HaylenVec3 vector, float factor) noexcept {
    return {vector.x * factor, vector.y * factor, vector.z * factor};
}

float ArPose::dot(HaylenVec3 first, HaylenVec3 second) noexcept {
    return first.x * second.x + first.y * second.y + first.z * second.z;
}

float ArPose::getLength(HaylenVec3 vector) noexcept {
    return std::sqrt(dot(vector, vector));
}

HaylenVec3 ArPose::cross(HaylenVec3 first, HaylenVec3 second) noexcept {
    return {first.y * second.z - first.z * second.y, first.z * second.x - first.x * second.z, first.x * second.y - first.y * second.x};
}

HaylenVec3 ArPose::normalize(HaylenVec3 vector) noexcept {
    const float length = getLength(vector);
    return length > 0.0F ? scale(vector, 1.0F / length) : vector;
}

HaylenQuat ArPose::multiply(HaylenQuat first, HaylenQuat second) noexcept {
    return {
        first.w * second.x + first.x * second.w + first.y * second.z - first.z * second.y,
        first.w * second.y - first.x * second.z + first.y * second.w + first.z * second.x,
        first.w * second.z + first.x * second.y - first.y * second.x + first.z * second.w,
        first.w * second.w - first.x * second.x - first.y * second.y - first.z * second.z,
    };
}

HaylenQuat ArPose::conjugate(HaylenQuat value) noexcept {
    return {-value.x, -value.y, -value.z, value.w};
}

} // namespace augmented_reality_plugin
