#pragma once

#include "game/visual/GdpRenderData.hpp"
#include "render/Mesh.hpp"
#include "render/Texture.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace gdp::game::visual {

enum class WeaponMaterial : std::size_t {
    CoatedSteel,
    BareSteel,
    Polymer,
    Recess,
    Sight,
    AccentPaint,
    Count,
};

inline constexpr std::size_t weaponMaterialCount
    = static_cast<std::size_t>(WeaponMaterial::Count);
// Every playable weapon has its own geometry; materials remain shared.
inline constexpr std::size_t weaponRoleCount = 6U;
inline constexpr std::uint32_t weaponGripSemanticRegion = 1U;
enum class WeaponPart : std::size_t { Body, Magazine, Mechanism, Count };
inline constexpr std::size_t weaponPartCount = static_cast<std::size_t>(WeaponPart::Count);
using WeaponPartMeshes = std::array<
    std::array<wkc::render::MeshData, weaponMaterialCount>, weaponPartCount>;

struct WeaponMaterialImages {
    wkc::render::ImageData albedo;
    wkc::render::ImageData normal;
    wkc::render::ImageData properties;
};

[[nodiscard]] std::array<wkc::render::MeshData, weaponMaterialCount>
makeWeaponViewmodelMeshes(HudWeaponRole role);
[[nodiscard]] wkc::core::Aabb weaponViewmodelBounds(
    const std::array<wkc::render::MeshData, weaponMaterialCount>& meshes) noexcept;
[[nodiscard]] WeaponPartMeshes makeWeaponViewmodelParts(HudWeaponRole role);
[[nodiscard]] WeaponMaterialImages makeUsedWeaponMaterialImages(
    WeaponMaterial material);
[[nodiscard]] WeaponMaterialImages makeMachinedWeaponMaterialImages(
    WeaponMaterial material, bool stealthFinish = false);

} // namespace gdp::game::visual
