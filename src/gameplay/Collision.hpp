#pragma once

#include "core/Math.hpp"

#include <vector>

namespace gdp::gameplay {

struct CharacterCollider {
    float radius{0.3F};
    float height{1.8F};
};

struct CharacterMotionResult {
    wkc::core::Vec3 position{};
    wkc::core::Vec3 velocity{};
    bool grounded{false};
    bool collided{false};
};

class CollisionWorld {
public:
    CollisionWorld(wkc::core::Aabb roomBounds, std::vector<wkc::core::Aabb> solids = {});
    [[nodiscard]] static CollisionWorld fromWalkableVolumes(
        std::vector<wkc::core::Aabb> walkableVolumes,
        std::vector<wkc::core::Aabb> solids = {},
        std::vector<wkc::core::Vec2> walkableOutline = {},
        std::vector<std::vector<wkc::core::Vec2>> volumeOutlines = {},
        std::vector<wkc::core::Aabb> octagonalSolids = {});

    [[nodiscard]] static CollisionWorld fixedRoom(
        wkc::core::Vec3 worldOrigin = {},
        wkc::core::QuarterTurn rotation = wkc::core::QuarterTurn::Degrees0);
    [[nodiscard]] CharacterMotionResult moveCharacter(
        wkc::core::Vec3 position,
        wkc::core::Vec3 velocity,
        float fixedStepSeconds,
        CharacterCollider collider) const noexcept;

    [[nodiscard]] const wkc::core::Aabb& roomBounds() const noexcept;
    [[nodiscard]] const std::vector<wkc::core::Aabb>& walkableVolumes() const noexcept;
    [[nodiscard]] const std::vector<wkc::core::Vec2>& walkableOutline() const noexcept;
    [[nodiscard]] const std::vector<std::vector<wkc::core::Vec2>>& volumeOutlines() const noexcept;
    [[nodiscard]] const std::vector<wkc::core::Aabb>& solids() const noexcept;
    [[nodiscard]] const std::vector<wkc::core::Aabb>& octagonalSolids() const noexcept;
    [[nodiscard]] bool projectileSolidContains(wkc::core::Vec3 point) const noexcept;
    [[nodiscard]] bool canOccupy(
        wkc::core::Vec3 feetPosition,
        CharacterCollider collider = {}) const noexcept;
    [[nodiscard]] bool navigationSegmentClear(
        wkc::core::Vec3 start, wkc::core::Vec3 end,
        CharacterCollider collider) const noexcept;

private:
    struct WalkableVolumesTag {
    };

    CollisionWorld(
        WalkableVolumesTag,
        std::vector<wkc::core::Aabb> walkableVolumes,
        std::vector<wkc::core::Aabb> solids,
        std::vector<wkc::core::Vec2> walkableOutline,
        std::vector<std::vector<wkc::core::Vec2>> volumeOutlines,
        std::vector<wkc::core::Aabb> octagonalSolids);

    [[nodiscard]] bool insideWalkable(
        wkc::core::Vec3 feetPosition,
        CharacterCollider collider) const noexcept;
    [[nodiscard]] bool overlapsSolid(
        wkc::core::Vec3 feetPosition,
        CharacterCollider collider) const noexcept;

    wkc::core::Aabb roomBounds_;
    std::vector<wkc::core::Aabb> walkableVolumes_;
    std::vector<wkc::core::Vec2> walkableOutline_;
    std::vector<std::vector<wkc::core::Vec2>> volumeOutlines_;
    std::vector<wkc::core::Aabb> solids_;
    std::vector<wkc::core::Aabb> octagonalSolids_;
};

} // namespace gdp::gameplay
