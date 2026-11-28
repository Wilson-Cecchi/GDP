#include "game/visual/GdpRenderData.hpp"

#include "core/Hash.hpp"
#include "gameplay/Weapon.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <numbers>
#include <sstream>
#include <vector>

namespace gdp::game::visual {
ImpactRenderData bulletMarkOnDoor(
    ImpactRenderData mark, const DoorRenderData& door,
    const float lateralOffset) noexcept
{
    const wkc::core::Vec3 transverse = std::abs(door.outwardNormal.x) > 0.5F
        ? wkc::core::Vec3{0.0F, 0.0F, 1.0F}
        : wkc::core::Vec3{1.0F, 0.0F, 0.0F};
    const float panelWidth = std::max(0.05F, door.width * 0.5F - 0.02F);
    const float travel = std::isfinite(door.openFraction)
        ? std::clamp(door.openFraction, 0.0F, 1.0F) : 0.0F;
    const float side = lateralOffset < 0.0F ? -1.0F : 1.0F;
    const float impactHeight = mark.position.y;
    // The raised armoured face sits ahead of the original flat leaf.
    // Keep impacts just outside it while retaining the same sliding travel.
    mark.position = door.position - door.outwardNormal * 0.218F
        + transverse * (lateralOffset + side * (panelWidth + 0.04F) * travel);
    mark.position.y = impactHeight;
    mark.normal = door.outwardNormal * -1.0F;
    return mark;
}

SecurityIndicatorVisual sampleSecurityIndicator(
    const SecurityIndicatorPhase phase, const float elapsedSeconds) noexcept
{
    const float seconds = std::isfinite(elapsedSeconds)
        ? std::max(0.0F, elapsedSeconds) : 0.0F;
    switch (phase) {
    case SecurityIndicatorPhase::Alarm:
        if (std::fmod(seconds, 2.0F) >= 1.0F) {
            return {{0.035F, 0.015F, 0.012F}, 0.0F};
        }
        return {{1.0F, 0.12F, 0.06F}, 1.8F};
    case SecurityIndicatorPhase::Recovery:
        return seconds < 3.0F
            ? SecurityIndicatorVisual{{1.0F, 0.70F, 0.12F}, 1.8F}
            : SecurityIndicatorVisual{{0.17F, 0.82F, 0.14F}, 1.8F};
    case SecurityIndicatorPhase::Nominal:
        return {{0.94F, 0.46F, 0.10F}, 1.8F};
    }
    return {{0.94F, 0.46F, 0.10F}, 1.8F};
}

float fixtureDrivenAmbientIntensity(
    const RoomLightingRenderData& lighting, const float plannedIntensity) noexcept
{
    constexpr float unlitFloor = 0.006F;
    const std::size_t count = std::min<std::size_t>(
        lighting.lightCount, maxRenderedRoomLights);
    if (count == 0U) {
        return unlitFloor;
    }
    float output = 0.0F;
    float totalWeight = 0.0F;
    for (std::size_t index = 0U; index < count; ++index) {
        const float weight = std::isfinite(lighting.lights[index].ambientWeight)
            ? std::clamp(lighting.lights[index].ambientWeight, 0.0F, 2.0F)
            : 0.0F;
        output += weight * std::clamp(
            lighting.lights[index].fixtureEmissionScale, 0.0F, 1.0F);
        totalWeight += weight;
    }
    const float remaining = totalWeight > 0.0F ? output / totalWeight : 0.0F;
    return unlitFloor
        + (std::max(plannedIntensity, unlitFloor) - unlitFloor)
            * remaining * remaining;
}

ListMenuLayout makeListMenuLayout(const int width, const int height, const std::size_t count,
    const bool titleScreen, const std::uint16_t uiScalePercent,
    const std::size_t selectedRow, const bool controlSidebar,
    const bool configurationAnchored)
{
    ListMenuLayout layout;
    if (width < 64 || count == 0U || count > 24U
        || height < 68 + static_cast<int>(count) * 8) return layout;
    const int n = static_cast<int>(count);
    // Do not inflate hit targets on large/ultrawide displays. Dense pages still fit 360p.
    layout.scale = width >= 640 && height >= std::max(360, 136 + n * 16) ? 2 : 1;
    const int scale = layout.scale;
    const int topMargin = configurationAnchored && !titleScreen
        ? std::clamp(height / 20, 8, 36) : 0;
    const int availableHeight = height - 8 - topMargin;
    const float requestedScale = static_cast<float>(scale)
        * static_cast<float>(std::clamp<std::uint16_t>(uiScalePercent, 75U, 200U)) / 100.0F;
    // The title must grow with the same setting as the other menus. Keep all
    // title actions visible by tightening their spacing only when enlarged.
    const float titleRowUnits = 16.0F - 2.0F
        * std::clamp((requestedScale / static_cast<float>(scale) - 1.0F), 0.0F, 1.0F);
    const int margin = width >= 640 ? width / 20 : 8;
    const float titleHeightLimit = static_cast<float>(height - 8)
        / (64.0F + static_cast<float>(n) * titleRowUnits);
    const float titleWidthLimit = static_cast<float>(width - 2 * margin) / 190.0F;
    layout.textScale = titleScreen
        ? std::min(requestedScale, std::max(static_cast<float>(scale),
            std::min(titleHeightLimit, titleWidthLimit)))
        : configurationAnchored
            // A 200% interface cannot fit even one setting under the tabs
            // in a short window; cap it at the largest usable size there.
            ? std::min(requestedScale,
                static_cast<float>(availableHeight)
                    / (72.0F + listMenuTwoLineRowUnits))
            : requestedScale;
    const float uiScale = layout.textScale;
    const int panelWidth = std::min(width - 2 * margin,
        static_cast<int>(std::lround((titleScreen ? 190 : 340) * uiScale)));
    const int rowHeight = titleScreen
        ? std::max(8, std::min(static_cast<int>(std::lround(titleRowUnits * uiScale)),
            (height - static_cast<int>(std::lround(68.0F * uiScale))) / n))
        : std::max(8, static_cast<int>(std::lround(
            listMenuTwoLineRowUnits * uiScale)));
    // The footer needs its own space below the final value line. Keep the
    // title-screen geometry unchanged; settings use a taller two-line row.
    const int headerHeight = static_cast<int>(std::lround(
        (titleScreen ? 64.0F : 72.0F) * uiScale));
    const int visibleCount = titleScreen ? n : std::clamp(
        (availableHeight - headerHeight) / rowHeight, 1, n);
    const int panelHeight = std::min(availableHeight,
        headerHeight + visibleCount * rowHeight);
    const int panelX = width >= 800 && titleScreen ? margin : (width - panelWidth) / 2;
    layout.panel = {panelX,
        configurationAnchored && !titleScreen
            ? height - topMargin - panelHeight
            : (height - panelHeight) / 2,
        panelWidth, panelHeight};
    layout.rows.resize(count);
    const int firstRow = titleScreen ? 0 : std::clamp(
        static_cast<int>(selectedRow) - visibleCount + 1, 0, n - visibleCount);
    const int inset = static_cast<int>(std::lround(8.0F * uiScale));
    const int sidebarWidth = controlSidebar && !titleScreen && width >= 640
        ? std::min(panelWidth / 3,
            static_cast<int>(std::lround(56.0F * uiScale))) : 0;
    if (sidebarWidth > 0) {
        const int tabHeight = static_cast<int>(std::lround(12.0F * uiScale));
        for (std::size_t i = 0U; i < layout.controlTabs.size(); ++i) {
            layout.controlTabs[i] = {layout.panel.x + inset,
                layout.panel.y + panelHeight
                    - static_cast<int>(std::lround(
                        (65.0F + 20.0F * static_cast<float>(i)) * uiScale)),
                sidebarWidth - inset, tabHeight};
        }
    }
    for (int i = 0; i < visibleCount; ++i) {
        layout.rows[static_cast<std::size_t>(firstRow + i)] = {
            layout.panel.x + inset + sidebarWidth,
            layout.panel.y + panelHeight
                - static_cast<int>(std::lround(52.0F * uiScale))
                - (i + 1) * rowHeight,
            panelWidth - 2 * inset - sidebarWidth,
            rowHeight - std::max(1, static_cast<int>(std::lround(uiScale)))};
    }
    return layout;
}
std::optional<std::size_t> listMenuSelectionAt(const int width, const int height,
    const std::size_t count, const float pointerX, const float pointerY,
    const bool titleScreen, const std::uint16_t uiScalePercent,
    const std::size_t selectedRow, const bool controlSidebar,
    const bool configurationAnchored)
{
    if (!std::isfinite(pointerX) || !std::isfinite(pointerY)) return std::nullopt;
    const auto layout = makeListMenuLayout(width, height, count, titleScreen,
        uiScalePercent, selectedRow, controlSidebar, configurationAnchored);
    // SDL pointers have a top-left origin; UI rectangles have a bottom-left origin.
    const float y = static_cast<float>(height) - pointerY;
    for (std::size_t i = 0; i < layout.rows.size(); ++i) {
        const auto r = layout.rows[i];
        if (r.width > 0 && r.height > 0
            && pointerX >= static_cast<float>(r.x) && pointerX < static_cast<float>(r.x + r.width)
            && y >= static_cast<float>(r.y) && y < static_cast<float>(r.y + r.height)) return i;
    }
    return std::nullopt;
}
std::optional<int> listMenuAdjustmentDirectionAt(const int width, const int height,
    const std::size_t count, const float pointerX, const float pointerY,
    const bool titleScreen, const std::uint16_t uiScalePercent,
    const std::size_t selectedRow, const bool controlSidebar,
    const bool configurationAnchored)
{
    const auto selected = listMenuSelectionAt(width, height, count, pointerX,
        pointerY, titleScreen, uiScalePercent, selectedRow, controlSidebar,
        configurationAnchored);
    if (!selected) return std::nullopt;
    const auto layout = makeListMenuLayout(width, height, count, titleScreen,
        uiScalePercent, selectedRow, controlSidebar, configurationAnchored);
    const auto r = layout.rows[*selected];
    const float right = static_cast<float>(r.x + r.width);
    if (pointerX >= right - 40.0F * layout.textScale
        && pointerX < right - 22.0F * layout.textScale) return -1;
    if (pointerX >= right - 20.0F * layout.textScale
        && pointerX < right - 2.0F * layout.textScale) return 1;
    return std::nullopt;
}

std::optional<std::uint8_t> configurationTabAt(const int width,
    const int height, const std::size_t count, const float pointerX,
    const float pointerY, const std::uint16_t uiScalePercent,
    const std::size_t selectedRow)
{
    if (!std::isfinite(pointerX) || !std::isfinite(pointerY)) return std::nullopt;
    const auto layout = makeListMenuLayout(width, height, count, false,
        uiScalePercent, selectedRow, false, true);
    if (layout.panel.width <= 0) return std::nullopt;
    const float scale = layout.textScale;
    const int inset = static_cast<int>(std::lround(8.0F * scale));
    const int tabWidth = (layout.panel.width - 2 * inset) / 4;
    const int tabY = layout.panel.y + layout.panel.height
        - static_cast<int>(std::lround(44.0F * scale));
    const int tabHeight = static_cast<int>(std::lround(12.0F * scale));
    const int y = height - 1 - static_cast<int>(pointerY);
    for (std::uint8_t i = 0U; i < 4U; ++i) {
        const UiRect tab{layout.panel.x + inset + static_cast<int>(i) * tabWidth,
            tabY, tabWidth, tabHeight};
        if (tab.contains(static_cast<int>(pointerX), y)) return i;
    }
    return std::nullopt;
}

UiRect listMenuSliderTrack(const ListMenuLayout& layout,
    const std::size_t rowIndex) noexcept
{
    if (rowIndex >= layout.rows.size()) return {};
    const UiRect row = layout.rows[rowIndex];
    if (row.width <= 0 || row.height <= 0) return {};
    const int left = row.x + static_cast<int>(std::lround(6.0F * layout.textScale));
    const int right = row.x + row.width
        - static_cast<int>(std::lround(80.0F * layout.textScale));
    if (right <= left) return {};
    return {left, row.y + static_cast<int>(std::lround(3.5F * layout.textScale)),
        right - left, std::max(2, static_cast<int>(std::lround(2.0F * layout.textScale)))};
}

std::optional<float> listMenuSliderFractionAt(const int width,
    const int height, const std::size_t count, const std::size_t rowIndex,
    const float pointerX, const float pointerY,
    const std::uint16_t uiScalePercent, const std::size_t selectedRow,
    const bool controlSidebar, const bool configurationAnchored)
{
    if (!std::isfinite(pointerX) || !std::isfinite(pointerY)) return std::nullopt;
    const auto layout = makeListMenuLayout(width, height, count, false,
        uiScalePercent, selectedRow, controlSidebar, configurationAnchored);
    if (rowIndex >= layout.rows.size()) return std::nullopt;
    const auto row = layout.rows[rowIndex];
    const auto track = listMenuSliderTrack(layout, rowIndex);
    const float y = static_cast<float>(height) - pointerY;
    if (track.width <= 0 || pointerX < static_cast<float>(track.x)
        || pointerX > static_cast<float>(track.x + track.width)
        || y < static_cast<float>(row.y)
        || y >= static_cast<float>(row.y + row.height / 2))
        return std::nullopt;
    return std::clamp((pointerX - static_cast<float>(track.x))
        / static_cast<float>(track.width), 0.0F, 1.0F);
}

std::optional<std::uint8_t> configurationControlTabAt(const int width,
    const int height, const std::size_t count, const float pointerX,
    const float pointerY, const std::uint16_t uiScalePercent,
    const std::size_t selectedRow)
{
    if (!std::isfinite(pointerX) || !std::isfinite(pointerY))
        return std::nullopt;
    const auto layout = makeListMenuLayout(width, height, count, false,
        uiScalePercent, selectedRow, true, true);
    const int y = height - 1 - static_cast<int>(pointerY);
    for (std::uint8_t i = 0U; i < layout.controlTabs.size(); ++i)
        if (layout.controlTabs[i].contains(static_cast<int>(pointerX), y))
            return i;
    return std::nullopt;
}
namespace {


struct EnemyMotionProfile {
    std::uint64_t idlePeriod{120U};
    std::uint64_t walkPeriod{30U};
    std::uint64_t attackPeriod{26U};
    float idleHeadYaw{0.8F};
    float leftArmWalk{8.0F};
    float rightArmWalk{8.0F};
    float leftLegWalk{10.0F};
    float rightLegWalk{10.0F};
    float attackArmPitch{-10.0F};
    float attackToolTravel{0.045F};
    float hitTorsoTravel{-0.014F};
    float hitTorsoPitch{-3.5F};
    float hitHeadPitch{4.5F};
    float hitArmPitch{7.0F};
    float hitToolTravel{-0.035F};
};

struct EnemyDeathProfile {
    std::uint32_t durationTicks{48U};
    float rootTilt{88.0F};
    float rootLift{0.18F};
    float articulation{1.0F};
    float settlingAmplitude{10.0F};
};

struct EnemyFallFrame {
    wkc::core::Vec3 direction{};
    float pitchDegrees{0.0F};
    float rollDegrees{0.0F};
    float handedness{1.0F};
};

struct EnemyPartDeathTiming {
    float delay{0.0F};
    float contact{0.78F};
    float settled{0.96F};
};

EnemyMotionProfile motionProfileFor(const EnemyVisualRole role) noexcept
{
    switch (role) {
    case EnemyVisualRole::Worker:
        return {};
    case EnemyVisualRole::Guard:
        return {150U, 34U, 18U, 0.45F,
            5.5F, 5.5F, 7.5F, 7.5F,
            -2.5F, -0.045F, -0.010F, -2.5F, 3.0F, 4.0F, -0.028F};
    case EnemyVisualRole::Officer:
        return {180U, 40U, 20U, 0.35F,
            3.5F, 3.5F, 6.0F, 6.0F,
            -2.0F, -0.035F, -0.008F, -2.0F, 2.5F, 3.0F, -0.024F};
    case EnemyVisualRole::Engineer:
        return {105U, 36U, 24U, 1.0F,
            4.5F, 7.0F, 7.5F, 8.5F,
            -5.5F, -0.030F, -0.011F, -3.0F, 4.0F, 6.0F, -0.032F};
    case EnemyVisualRole::IndustrialRobot:
        return {210U, 48U, 36U, 0.22F,
            3.0F, 3.0F, 5.0F, 5.0F,
            -2.0F, -0.065F, -0.006F, -1.3F, 1.8F, 2.5F, -0.020F};
    }
    return {};
}

EnemyPartPose attackEventPose(const EnemyVisualRole role,
    const EnemyAttackVisualKind kind, const std::uint32_t partIndex,
    const float attackPulse, const bool aiming) noexcept
{
    const float pulse = std::isfinite(attackPulse)
        ? std::clamp(attackPulse, 0.0F, 1.0F) : 0.0F;
    // Ease the short post-impact motion to rest without a snap at the end.
    const float strength = pulse * pulse * (3.0F - 2.0F * pulse);
    if (kind == EnemyAttackVisualKind::Melee) {
        if (partIndex == 2U && role == EnemyVisualRole::Worker) {
            // Part 2 is the free hand; the saw is on the opposite arm.
            return {{0.0F, 0.0F, 0.10F * strength},
                {-52.0F * strength, 0.0F, -7.0F * strength}};
        }
        if (partIndex == 2U && role == EnemyVisualRole::IndustrialRobot) {
            // The heavy claw strikes while the cannon arm stays steady.
            return {{0.0F, 0.0F, 0.08F * strength},
                {-35.0F * strength, 0.0F, -4.0F * strength}};
        }
        return {};
    }
    if (kind != EnemyAttackVisualKind::Ranged) {
        return {};
    }
    switch (role) {
    case EnemyVisualRole::Worker:
        return {};
    case EnemyVisualRole::Guard:
        if (partIndex == 2U) {
            // The left arm reaches across to the receiver's forward support.
            return {{}, {aiming ? -68.7F + 19.94F * strength : 0.0F,
                0.0F, aiming ? -53.2F - 1.79F * strength : 0.0F}};
        }
        if (partIndex == 3U) {
            // Keep the right elbow outside the torso while the trigger hand
            // folds back toward the grip.
            return {{}, {aiming ? -33.0F : 0.0F, 0.0F,
                aiming ? -24.0F : 0.0F}};
        }
        if (partIndex == 8U) {
            return {{}, {aiming ? 26.6F - 11.88F * strength : 0.0F,
                0.0F, aiming ? 14.3F - 25.13F * strength : 0.0F}};
        }
        if (partIndex == 9U) {
            return {{}, {aiming ? -92.5F - 13.5F * strength : 0.0F,
                aiming ? 19.0F - 7.4F * strength : 0.0F,
                aiming ? 18.7F + 1.4F * strength : 0.0F}};
        }
        if (partIndex == 7U) {
            // The barrel rests in front of the right shoulder while both
            // hands have room to contact different grips on the rifle.
            return {{aiming ? -0.14F : 0.0F,
                (aiming ? 0.27F : 0.0F) + 0.012F * strength,
                (aiming ? 0.10F : 0.0F) - 0.085F * strength},
                {(aiming ? -24.0F : 0.0F) + 2.5F * strength,
                    aiming ? -68.0F : 0.0F, 0.0F}};
        }
        return {};
    case EnemyVisualRole::Officer:
        if (partIndex == 3U) {
            return {{}, {(aiming ? -70.0F : 0.0F)
                + 8.0F * strength, 0.0F, 0.0F}};
        }
        if (partIndex == 7U) {
            // The compact gun hangs below the hand in the idle model.
            return {{0.0F, (aiming ? 0.60F : 0.0F) + 0.008F * strength,
                (aiming ? 0.50F : 0.0F) - 0.065F * strength},
                {(aiming ? -90.0F : 0.0F) + 4.0F * strength,
                    0.0F, 0.0F}};
        }
        return {};
    case EnemyVisualRole::Engineer:
        // The rifle is built into arm 3; part 7 is the repair tool.
        if (partIndex == 3U) {
            return {{0.0F, 0.0F, -0.035F * strength},
                {(aiming ? -80.0F : 0.0F) + 7.0F * strength,
                    0.0F, 0.0F}};
        }
        return {};
    case EnemyVisualRole::IndustrialRobot:
        if (partIndex == 3U) {
            return {{}, {4.0F * strength, 0.0F, 0.0F}};
        }
        if (partIndex == 7U) {
            return {{0.0F, 0.0F, -0.12F * strength},
                {2.0F * strength, 0.0F, 0.0F}};
        }
        return {};
    }
    return {};
}

EnemyPartPose addEnemyPartPoses(
    const EnemyPartPose& base, const EnemyPartPose& event) noexcept
{
    return {base.offset + event.offset,
        base.rotationDegrees + event.rotationDegrees};
}

float alertReadinessScale(const EnemyVisualRole role) noexcept
{
    switch (role) {
    case EnemyVisualRole::Worker:
        return 1.0F;
    case EnemyVisualRole::Guard:
        return 0.82F;
    case EnemyVisualRole::Officer:
        return 0.68F;
    case EnemyVisualRole::Engineer:
        return 0.90F;
    case EnemyVisualRole::IndustrialRobot:
        return 0.48F;
    }
    return 1.0F;
}

EnemyDeathProfile deathProfileFor(const EnemyVisualRole role) noexcept
{
    switch (role) {
    case EnemyVisualRole::Worker:
        return {};
    case EnemyVisualRole::Guard:
        return {50U, 88.0F, 0.20F, 0.82F, 7.0F};
    case EnemyVisualRole::Officer:
        return {52U, 88.0F, 0.21F, 0.70F, 6.0F};
    case EnemyVisualRole::Engineer:
        return {48U, 88.0F, 0.19F, 1.05F, 11.0F};
    case EnemyVisualRole::IndustrialRobot:
        return {66U, 88.0F, 0.26F, 0.48F, 3.5F};
    }
    return {};
}

float seededSignedUnit(
    const wkc::core::Seed visualSeed,
    const std::uint64_t channel) noexcept
{
    constexpr std::uint64_t salt = 0x9e3779b97f4a7c15ULL;
    const std::uint64_t mixed = wkc::core::mix64(
        visualSeed ^ (salt * (channel + 1U)));
    const float unit = static_cast<float>(mixed & 0xffffU) / 65535.0F;
    return (unit * 2.0F) - 1.0F;
}

float seededUnit(
    const wkc::core::Seed visualSeed,
    const std::uint64_t channel) noexcept
{
    return (seededSignedUnit(visualSeed, channel) + 1.0F) * 0.5F;
}

EnemyFallFrame enemyFallFrame(
    const wkc::core::Seed visualSeed,
    const EnemyDeathProfile& profile) noexcept
{
    constexpr float pi = 3.14159265358979323846F;
    constexpr float radiansToDegrees = 180.0F / pi;
    const float azimuth = seededUnit(visualSeed, 4U) * (2.0F * pi);
    const wkc::core::Vec3 direction{
        std::cos(azimuth), 0.0F, std::sin(azimuth)};
    const float tilt = profile.rootTilt / radiansToDegrees;
    const float horizontal = std::sin(tilt);
    const float vertical = std::cos(tilt);
    const float pitch = std::asin(std::clamp(
        direction.z * horizontal, -1.0F, 1.0F));
    const float roll = std::atan2(-direction.x * horizontal, vertical);
    return {
        direction,
        pitch * radiansToDegrees,
        roll * radiansToDegrees,
        seededSignedUnit(visualSeed, 5U) < 0.0F ? -1.0F : 1.0F,
    };
}

bool isToolPart(const EnemyVisualRole role,
    const std::uint32_t partIndex,
    const std::uint32_t partCount) noexcept
{
    return role == EnemyVisualRole::Guard && partCount == 10U
        ? partIndex == 7U : partIndex + 1U == partCount;
}

EnemyPartDeathTiming partDeathTiming(
    const wkc::core::Seed visualSeed,
    const EnemyVisualRole role,
    const std::uint32_t partIndex,
    const std::uint32_t partCount) noexcept
{
    EnemyPartDeathTiming timing;
    if (partIndex == 4U) {
        timing = {0.00F, 0.67F, 0.86F};
    } else if (partIndex == 5U) {
        timing = {0.03F, 0.69F, 0.89F};
    } else if (partIndex == 0U) {
        timing = {0.08F, 0.73F, 0.92F};
    } else if (partIndex == 2U) {
        timing = {0.14F, 0.75F, 0.95F};
    } else if (partIndex == 1U) {
        timing = {0.18F, 0.77F, 0.97F};
    } else if (partIndex == 3U) {
        timing = {0.22F, 0.79F, 0.98F};
    } else if (isToolPart(role, partIndex, partCount)) {
        timing = {0.24F, 0.81F, 1.00F};
    } else {
        timing = {0.24F, 0.80F, 0.96F};
    }
    const float variation = seededSignedUnit(visualSeed, partIndex + 29U);
    timing.delay = std::clamp(
        timing.delay + (variation * 0.018F), 0.0F, 0.26F);
    timing.contact = std::clamp(
        timing.contact + (variation * 0.012F), timing.delay + 0.40F, 0.83F);
    if (timing.settled < 1.0F) {
        timing.settled = std::clamp(
            timing.settled + (variation * 0.008F), timing.contact + 0.12F, 0.99F);
    }
    return timing;
}

float dampedContact(
    const float progress,
    const float contact,
    const float settled,
    const float cycles) noexcept
{
    if (progress <= contact || progress >= settled) {
        return 0.0F;
    }
    constexpr float tau = 6.28318530717958647692F;
    const float local = (progress - contact) / (settled - contact);
    const float damping = (1.0F - local) * (1.0F - local);
    return std::sin(local * tau * cycles) * damping;
}

float smoothProgress(const float progress) noexcept
{
    const float safeProgress = std::isfinite(progress)
        ? std::clamp(progress, 0.0F, 1.0F) : 1.0F;
    return safeProgress * safeProgress * (3.0F - (2.0F * safeProgress));
}

EnemyPartPose terminalDeathPartPose(
    const wkc::core::Seed visualSeed,
    const EnemyVisualRole role,
    const std::uint32_t partIndex,
    const std::uint32_t partCount) noexcept
{
    if (partIndex >= partCount || partCount == 0U) {
        return {};
    }
    const EnemyDeathProfile profile = deathProfileFor(role);
    const EnemyFallFrame fall = enemyFallFrame(visualSeed, profile);
    const float variation = seededSignedUnit(visualSeed, partIndex + 7U);
    const float articulation = profile.articulation;
    if (partIndex == 0U) {
        return {{}, {-3.0F * articulation, 0.0F,
            -fall.handedness * 4.0F * articulation}};
    }
    if (partIndex == 1U) {
        return {{}, {
            (12.0F + (variation * 5.0F)) * articulation,
            variation * 7.0F * articulation,
            -fall.handedness * (18.0F + (variation * 4.0F)) * articulation}};
    }
    if (partIndex == 2U) {
        return {{}, {
            (28.0F + (variation * 10.0F)) * articulation,
            variation * 6.0F * articulation,
            -fall.handedness * (42.0F + (variation * 7.0F)) * articulation}};
    }
    if (partIndex == 3U) {
        return {{}, {
            (-22.0F + (variation * 10.0F)) * articulation,
            variation * 6.0F * articulation,
            fall.handedness * (48.0F - (variation * 7.0F)) * articulation}};
    }
    if (partIndex == 4U) {
        return {{}, {
            (-16.0F + (variation * 7.0F)) * articulation,
            0.0F,
            -fall.handedness * (10.0F + (variation * 4.0F)) * articulation}};
    }
    if (partIndex == 5U) {
        return {{}, {
            (20.0F + (variation * 7.0F)) * articulation,
            0.0F,
            fall.handedness * (13.0F - (variation * 4.0F)) * articulation}};
    }
    if (isToolPart(role, partIndex, partCount)) {
        return {{0.0F, -0.012F * articulation, 0.0F}, {
            (32.0F + (variation * 12.0F)) * articulation,
            variation * 9.0F * articulation,
            fall.handedness * (24.0F + (variation * 8.0F)) * articulation}};
    }
    return {{}, {
        variation * 7.0F * articulation,
        0.0F,
        -fall.handedness * 8.0F * articulation}};
}

std::uint32_t transitionDurationTicks(
    const EnemyAnimationState previous,
    const EnemyAnimationState current,
    const EnemyVisualRole role) noexcept
{
    if (current == EnemyAnimationState::Dead) {
        return deathProfileFor(role).durationTicks;
    }
    if (current == EnemyAnimationState::Hit) {
        return 3U;
    }
    if (current == EnemyAnimationState::Alert) {
        return 3U;
    }
    if (previous == EnemyAnimationState::Alert) {
        return 4U;
    }
    if (current == EnemyAnimationState::Recover
        || previous == EnemyAnimationState::Recover) {
        return 5U;
    }
    if (previous == EnemyAnimationState::Hit
        || current == EnemyAnimationState::Attack) {
        return 4U;
    }
    return 6U;
}

float mix(const float previous, const float current, const float blend) noexcept
{
    return previous + ((current - previous) * blend);
}

wkc::core::Vec3 mix(
    const wkc::core::Vec3 previous,
    const wkc::core::Vec3 current,
    const float blend) noexcept
{
    return {
        mix(previous.x, current.x, blend),
        mix(previous.y, current.y, blend),
        mix(previous.z, current.z, blend),
    };
}

} // namespace

void advanceEnemyAnimationTransition(
    EnemyAnimationTransition& transition,
    const EnemyAnimationState requestedState,
    const EnemyVisualRole role) noexcept
{
    if (!transition.initialized) {
        transition.previousState = requestedState;
        transition.currentState = requestedState;
        transition.elapsedTicks = 0U;
        transition.durationTicks = 0U;
        transition.initialized = true;
        return;
    }
    if (requestedState != transition.currentState) {
        transition.previousState = transition.currentState;
        transition.currentState = requestedState;
        transition.elapsedTicks = 0U;
        transition.durationTicks = transitionDurationTicks(
            transition.previousState, transition.currentState, role);
    }
    if (transition.elapsedTicks < transition.durationTicks) {
        ++transition.elapsedTicks;
    }
}

float enemyAnimationTransitionBlend(
    const EnemyAnimationTransition& transition) noexcept
{
    if (!transition.initialized || transition.durationTicks == 0U) {
        return 1.0F;
    }
    const float progress = std::clamp(
        static_cast<float>(transition.elapsedTicks)
            / static_cast<float>(transition.durationTicks),
        0.0F, 1.0F);
    if (transition.currentState == EnemyAnimationState::Dead) {
        return progress;
    }
    return smoothProgress(progress);
}

EnemyRootPose blendEnemyRootPoses(
    const EnemyRootPose& previous,
    const EnemyRootPose& current,
    const float blend) noexcept
{
    const float safeBlend = std::isfinite(blend)
        ? std::clamp(blend, 0.0F, 1.0F) : 1.0F;
    return {
        mix(previous.offset, current.offset, safeBlend),
        mix(previous.scale, current.scale, safeBlend),
        mix(previous.rotationDegrees, current.rotationDegrees, safeBlend),
    };
}

EnemyPartPose blendEnemyPartPoses(
    const EnemyPartPose& previous,
    const EnemyPartPose& current,
    const float blend) noexcept
{
    const float safeBlend = std::isfinite(blend)
        ? std::clamp(blend, 0.0F, 1.0F) : 1.0F;
    return {
        mix(previous.offset, current.offset, safeBlend),
        mix(previous.rotationDegrees, current.rotationDegrees, safeBlend),
    };
}

EnemyRootPose sampleEnemyRagdollRootPose(
    const EnemyRootPose& previous,
    const wkc::core::Seed visualSeed,
    const EnemyVisualRole role,
    const float progress) noexcept
{
    const float safeProgress = std::isfinite(progress)
        ? std::clamp(progress, 0.0F, 1.0F) : 1.0F;
    const EnemyRootPose terminal = sampleEnemyRootPose(
        EnemyAnimationState::Dead, 0U, visualSeed, true, role);
    const EnemyDeathProfile profile = deathProfileFor(role);
    const EnemyFallFrame fall = enemyFallFrame(visualSeed, profile);
    const float fallProgress = smoothProgress(
        (safeProgress - 0.10F) / 0.68F);
    EnemyRootPose pose = blendEnemyRootPoses(previous, terminal, fallProgress);
    const float fallArc = std::sin(fallProgress * 3.14159265358979323846F)
        * (1.0F - fallProgress);
    pose.offset.x += fallArc * fall.direction.x * 0.085F;
    pose.offset.z += fallArc * fall.direction.z * 0.085F;
    const float contactOscillation = dampedContact(
        safeProgress, 0.72F, 0.94F, 1.0F);
    pose.offset.y += std::abs(contactOscillation) * 0.025F;
    pose.rotationDegrees.x += contactOscillation * fall.direction.z
        * profile.settlingAmplitude * 0.55F;
    pose.rotationDegrees.z -= contactOscillation * fall.direction.x
        * profile.settlingAmplitude * 0.55F;
    return pose;
}

EnemyPartPose sampleEnemyRagdollPartPose(
    const EnemyPartPose& previous,
    const wkc::core::Seed visualSeed,
    const EnemyVisualRole role,
    const std::uint32_t partIndex,
    const std::uint32_t partCount,
    const float progress) noexcept
{
    if (partIndex >= partCount || partCount == 0U) {
        return {};
    }
    const float safeProgress = std::isfinite(progress)
        ? std::clamp(progress, 0.0F, 1.0F) : 1.0F;
    const EnemyPartDeathTiming timing = partDeathTiming(
        visualSeed, role, partIndex, partCount);
    const float variation = seededSignedUnit(visualSeed, partIndex + 19U);
    const float localProgress = smoothProgress(
        (safeProgress - timing.delay)
            / std::max(timing.contact - timing.delay, 0.001F));
    const EnemyPartPose terminal = terminalDeathPartPose(
        visualSeed, role, partIndex, partCount);
    EnemyPartPose pose = blendEnemyPartPoses(previous, terminal, localProgress);
    const EnemyDeathProfile profile = deathProfileFor(role);
    const EnemyFallFrame fall = enemyFallFrame(visualSeed, profile);
    const float inertia = std::sin(localProgress * 3.14159265358979323846F)
        * (1.0F - localProgress) * profile.articulation;
    const float inertiaScale = partIndex == 1U ? 13.0F
        : partIndex == 2U || partIndex == 3U ? 20.0F
        : partIndex == 4U || partIndex == 5U ? 9.0F
        : 15.0F;
    pose.rotationDegrees.x += inertia
        * ((fall.direction.z * 0.75F) + (variation * 0.25F))
        * inertiaScale;
    pose.rotationDegrees.z -= inertia
        * ((fall.direction.x * 0.75F) + (fall.handedness * 0.25F))
        * inertiaScale;
    const float settling = dampedContact(
        safeProgress, timing.contact, timing.settled, 2.0F)
        * profile.settlingAmplitude;
    pose.rotationDegrees.x += settling
        * ((fall.direction.z * 0.75F) + (variation * 0.25F));
    pose.rotationDegrees.z -= settling
        * ((fall.direction.x * 0.75F) + (fall.handedness * 0.25F));
    return pose;
}

EnemyRootPose sampleEnemyRootPose(
    const EnemyAnimationState state,
    const std::uint64_t animationTick,
    const wkc::core::Seed visualSeed,
    const bool active,
    const EnemyVisualRole role) noexcept
{
    if (state == EnemyAnimationState::Dead) {
        const EnemyDeathProfile profile = deathProfileFor(role);
        const EnemyFallFrame fall = enemyFallFrame(visualSeed, profile);
        return {
            {0.0F, profile.rootLift, 0.0F},
            {1.0F, 1.0F, 1.0F},
            {fall.pitchDegrees, 0.0F, fall.rollDegrees},
        };
    }
    if (!active) {
        return {};
    }
    if (state == EnemyAnimationState::Hit) {
        return {};
    }
    if (state == EnemyAnimationState::Alert) {
        const float readiness = alertReadinessScale(role);
        return {
            {0.0F, 0.006F * readiness, 0.012F * readiness},
            {1.0F, 1.0F, 1.0F},
            {-2.0F * readiness, 0.0F, 0.0F},
        };
    }

    constexpr float tau = 6.28318530717958647692F;
    std::uint64_t period = 120U;
    if (state == EnemyAnimationState::Walk) {
        period = 30U;
    } else if (state == EnemyAnimationState::Attack) {
        period = 24U;
    } else if (state == EnemyAnimationState::Recover) {
        period = 72U;
    }
    const std::uint64_t phaseTick
        = (animationTick + (visualSeed % period)) % period;
    const float phase = static_cast<float>(phaseTick)
        / static_cast<float>(period) * tau;
    const float wave = std::sin(phase);

    if (state == EnemyAnimationState::Recover) {
        const float readiness = alertReadinessScale(role);
        return {
            {0.0F, ((wave + 1.0F) * 0.003F) * readiness, 0.0F},
            {1.0F, 1.0F, 1.0F},
        };
    }
    if (state == EnemyAnimationState::Walk) {
        const float stride = std::abs(wave);
        return {
            {0.0F, stride * 0.035F, 0.0F},
            {1.0F + (stride * 0.015F),
                1.0F - (stride * 0.018F),
                1.0F + (stride * 0.015F)},
        };
    }
    if (state == EnemyAnimationState::Attack) {
        const float impulse = std::max(wave, 0.0F);
        return {
            {0.0F, impulse * 0.01F, 0.0F},
            {1.0F + (impulse * 0.02F),
                1.0F - (impulse * 0.025F),
                1.0F + (impulse * 0.055F)},
        };
    }

    const float breath = (wave + 1.0F) * 0.5F;
    return {
        {0.0F, breath * 0.012F, 0.0F},
        {1.0F + (wave * 0.004F),
            1.0F - (wave * 0.004F),
            1.0F + (wave * 0.004F)},
    };
}

EnemyPartPose sampleEnemyPartPose(
    const EnemyAnimationState state,
    const std::uint64_t animationTick,
    const wkc::core::Seed visualSeed,
    const std::uint32_t partIndex,
    const std::uint32_t partCount,
    const float hitReactionStrength,
    const bool active,
    const EnemyVisualRole role,
    const EnemyAttackVisualKind attackKind,
    const float attackPulse) noexcept
{
    if (partIndex >= partCount || partCount == 0U) {
        return {};
    }
    if (state == EnemyAnimationState::Dead) {
        return terminalDeathPartPose(visualSeed, role, partIndex, partCount);
    }
    if (!active) {
        return {};
    }
    if (role == EnemyVisualRole::Guard
        && (partIndex == 8U || partIndex == 9U)) {
        // Guard forearms are children of parts 2/3 in the reference rig.
        // Their own pose only bends the elbow; the renderer carries them
        // through walk, hit and alert motions with their upper arms.
        return state != EnemyAnimationState::Hit
                && attackKind == EnemyAttackVisualKind::Ranged
            ? attackEventPose(role, attackKind, partIndex, attackPulse,
                state == EnemyAnimationState::Attack
                    || (std::isfinite(attackPulse) && attackPulse > 0.0F))
            : EnemyPartPose{};
    }

    if (state != EnemyAnimationState::Hit
        && attackKind != EnemyAttackVisualKind::None) {
        const EnemyPartPose event = attackEventPose(
            role, attackKind, partIndex, attackPulse,
            state == EnemyAnimationState::Attack
                || (std::isfinite(attackPulse) && attackPulse > 0.0F));
        if (state == EnemyAnimationState::Attack
            || (role == EnemyVisualRole::Guard
                && (partIndex == 2U || partIndex == 3U)
                && std::isfinite(attackPulse) && attackPulse > 0.0F)) {
            // Attack means the enemy is in range, even while reloading or
            // holding for an ally. During a Guard's recoil, keep the upper
            // arm out of its walk cycle so the hand stays on the rifle.
            return event;
        }
        if (event != EnemyPartPose{}) {
            return addEnemyPartPoses(sampleEnemyPartPose(state,
                animationTick, visualSeed, partIndex, partCount,
                hitReactionStrength, active, role), event);
        }
    }

    const float safeHitStrength = std::isfinite(hitReactionStrength)
        ? std::clamp(hitReactionStrength, 0.0F, 1.0F) : 0.0F;
    const EnemyMotionProfile profile = motionProfileFor(role);
    if (state == EnemyAnimationState::Hit) {
        if (partIndex == 0U) {
            return {{0.0F, 0.0F, profile.hitTorsoTravel * safeHitStrength},
                {profile.hitTorsoPitch * safeHitStrength, 0.0F, 0.0F}};
        }
        if (partIndex == 1U) {
            return {{}, {profile.hitHeadPitch * safeHitStrength, 0.0F, 0.0F}};
        }
        if (partIndex == 2U || partIndex == 3U) {
            return {{}, {profile.hitArmPitch * safeHitStrength, 0.0F, 0.0F}};
        }
        if (isToolPart(role, partIndex, partCount)) {
            return {{0.0F, 0.0F,
                profile.hitToolTravel * safeHitStrength}, {}};
        }
        return {};
    }
    if (state == EnemyAnimationState::Alert) {
        const float readiness = alertReadinessScale(role);
        if (partIndex == 0U) {
            return {{}, {-2.0F * readiness, 0.0F, 0.0F}};
        }
        if (partIndex == 1U) {
            return {{}, {-4.0F * readiness, 0.0F, 0.0F}};
        }
        if (partIndex == 2U || partIndex == 3U) {
            return {{}, {-8.0F * readiness, 0.0F, 0.0F}};
        }
        if (isToolPart(role, partIndex, partCount)) {
            return {{0.0F, 0.0F,
                profile.attackToolTravel * 0.35F * readiness}, {}};
        }
        return {};
    }

    constexpr float tau = 6.28318530717958647692F;
    std::uint64_t period = profile.idlePeriod;
    if (state == EnemyAnimationState::Walk) {
        period = profile.walkPeriod;
    } else if (state == EnemyAnimationState::Attack) {
        period = profile.attackPeriod;
    } else if (state == EnemyAnimationState::Recover) {
        period = 72U;
    }
    const std::uint64_t phaseTick
        = (animationTick + (visualSeed % period)) % period;
    const float phase = static_cast<float>(phaseTick)
        / static_cast<float>(period) * tau;
    const float wave = std::sin(phase);

    if (state == EnemyAnimationState::Recover) {
        const float readiness = alertReadinessScale(role);
        if (partIndex == 0U) {
            return {{}, {-0.8F * readiness, 0.0F, 0.0F}};
        }
        if (partIndex == 1U) {
            return {{}, {0.0F, wave * 14.0F * readiness, 0.0F}};
        }
        if (partIndex == 2U || partIndex == 3U) {
            return {{}, {-2.0F * readiness, 0.0F, 0.0F}};
        }
        if (isToolPart(role, partIndex, partCount)) {
            return {{0.0F, 0.0F,
                profile.attackToolTravel * 0.10F * readiness}, {}};
        }
        return {};
    }

    if (state == EnemyAnimationState::Walk) {
        if (partIndex == 2U) {
            return {{}, {wave * profile.leftArmWalk, 0.0F, 0.0F}};
        }
        if (partIndex == 3U) {
            return {{}, {-wave * profile.rightArmWalk, 0.0F, 0.0F}};
        }
        if (partIndex == 4U) {
            return {{}, {-wave * profile.leftLegWalk, 0.0F, 0.0F}};
        }
        if (partIndex == 5U) {
            return {{}, {wave * profile.rightLegWalk, 0.0F, 0.0F}};
        }
        return {};
    }
    if (state == EnemyAnimationState::Attack) {
        const float impulse = std::max(wave, 0.0F);
        if (partIndex == 2U || partIndex == 3U) {
            return {{}, {profile.attackArmPitch * impulse, 0.0F, 0.0F}};
        }
        if (isToolPart(role, partIndex, partCount)) {
            return {{0.0F, 0.0F, profile.attackToolTravel * impulse}, {}};
        }
        return {};
    }
    if (state == EnemyAnimationState::Idle && partIndex == 1U) {
        return {{}, {0.0F, wave * profile.idleHeadYaw, 0.0F}};
    }
    return {};
}

bool UiRect::contains(const int pointX, const int pointY) const noexcept
{
    return pointX >= x && pointX < x + width
        && pointY >= y && pointY < y + height;
}

UiVisualTheme industrialUiTheme() noexcept
{
    return {
        .background = {0.004F, 0.010F, 0.014F},
        .panel = {0.045F, 0.070F, 0.082F},
        .panelBorder = {0.20F, 0.27F, 0.30F},
        .selection = {0.12F, 0.21F, 0.24F},
        .text = {0.92F, 0.95F, 0.94F},
        .mutedText = {0.61F, 0.70F, 0.72F},
        .accent = {0.39F, 0.82F, 0.84F},
        .warning = {0.98F, 0.62F, 0.14F},
        .danger = {0.96F, 0.20F, 0.10F},
        .success = {0.24F, 0.92F, 0.56F},
    };
}

TacticalHudLayout makeTacticalHudLayout(const int width, const int height) noexcept
{
    if (width < 32 || height < 48) return {};
    const int scale = width >= 640 && height >= 360 ? 2 : 1;
    const int margin = 6 * scale;
    const int blockWidth = std::min(130 * scale, (width - 2 * margin - 4 * scale) / 2);
    const int blockHeight = std::min(height - 2 * margin, 62 * scale);
    return {{margin, margin, blockWidth, blockHeight},
        {width - margin - blockWidth, margin, blockWidth, blockHeight}};
}

MainMenuLayout makeMainMenuLayout(const int width, const int height) noexcept
{
    const int safeWidth = std::max(width, 1);
    const int safeHeight = std::max(height, 1);
    const int scale = safeWidth >= 640 && safeHeight >= 360 ? 2 : 1;
    const int panelWidth = std::max(1, std::min(safeWidth - 16, 240 * scale));
    const int panelHeight = std::max(1, std::min(safeHeight - 16, 222 * scale));
    const int panelX = (safeWidth - panelWidth) / 2;
    const int panelY = (safeHeight - panelHeight) / 2;
    const int buttonWidth = std::max(1,
        std::min(panelWidth - (20 * scale), 180 * scale));
    const int buttonHeight = std::max(1, std::min(13 * scale, panelHeight));
    const int buttonX = (safeWidth - buttonWidth) / 2;
    const int maximumButtonY = panelY + panelHeight - buttonHeight;
    const int startY = std::clamp(
        panelY + (146 * scale), panelY, maximumButtonY);
    const int continueY = std::clamp(
        startY - (18 * scale), panelY, maximumButtonY);
    const int campaignY = std::clamp(
        startY - (36 * scale), panelY, maximumButtonY);
    const int speedrunY = std::clamp(
        startY - (54 * scale), panelY, maximumButtonY);
    const int bestSeedY = std::clamp(
        startY - (72 * scale), panelY, maximumButtonY);
    const int settingsY = std::clamp(
        startY - (90 * scale), panelY, maximumButtonY);
    const int controlsY = std::clamp(
        startY - (108 * scale), panelY, maximumButtonY);
    const int exitY = std::clamp(
        startY - (126 * scale), panelY, maximumButtonY);
    return {
        scale,
        {panelX, panelY, panelWidth, panelHeight},
        {buttonX, startY, buttonWidth, buttonHeight},
        {buttonX, continueY, buttonWidth, buttonHeight},
        {buttonX, campaignY, buttonWidth, buttonHeight},
        {buttonX, speedrunY, buttonWidth, buttonHeight},
        {buttonX, bestSeedY, buttonWidth, buttonHeight},
        {buttonX, settingsY, buttonWidth, buttonHeight},
        {buttonX, controlsY, buttonWidth, buttonHeight},
        {buttonX, exitY, buttonWidth, buttonHeight},
    };
}

std::optional<HudMainMenuSelection> mainMenuSelectionAt(
    const int width,
    const int height,
    const float pointerX,
    const float pointerY) noexcept
{
    if (width <= 0 || height <= 0 || !std::isfinite(pointerX)
        || !std::isfinite(pointerY)) {
        return std::nullopt;
    }
    const int pixelX = static_cast<int>(pointerX);
    const int pixelY = height - 1 - static_cast<int>(pointerY);
    const MainMenuLayout layout = makeMainMenuLayout(width, height);
    if (layout.startButton.contains(pixelX, pixelY)) {
        return HudMainMenuSelection::StartRun;
    }
    if (layout.continueButton.contains(pixelX, pixelY)) {
        return HudMainMenuSelection::ContinueCampaign;
    }
    if (layout.campaignButton.contains(pixelX, pixelY)) {
        return HudMainMenuSelection::Campaign;
    }
    if (layout.speedrunButton.contains(pixelX, pixelY)) {
        return HudMainMenuSelection::Speedrun;
    }
    if (layout.bestSeedButton.contains(pixelX, pixelY)) {
        return HudMainMenuSelection::BestSeed;
    }
    if (layout.settingsButton.contains(pixelX, pixelY)) {
        return HudMainMenuSelection::Settings;
    }
    if (layout.controlsButton.contains(pixelX, pixelY)) {
        return HudMainMenuSelection::Controls;
    }
    if (layout.exitButton.contains(pixelX, pixelY)) {
        return HudMainMenuSelection::ExitGame;
    }
    return std::nullopt;
}

PauseMenuLayout makePauseMenuLayout(const int width, const int height,
    const std::uint16_t uiScalePercent) noexcept
{
    const int safeWidth = std::max(width, 1);
    const int safeHeight = std::max(height, 1);
    const int scale = safeWidth >= 640 && safeHeight >= 360 ? 2 : 1;
    const float textScale = static_cast<float>(scale)
        * static_cast<float>(std::clamp<std::uint16_t>(uiScalePercent, 75U, 200U)) / 100.0F;
    const auto px = [textScale](const float units) {
        return static_cast<int>(std::lround(units * textScale));
    };
    const int panelWidth = std::max(1,
        std::min(safeWidth - 16, px(180.0F)));
    const int panelHeight = std::max(1,
        std::min(safeHeight - 16, px(123.0F)));
    const int panelX = (safeWidth - panelWidth) / 2;
    const int panelY = (safeHeight - panelHeight) / 2;
    const int buttonWidth = std::max(1,
        std::min(panelWidth - px(20.0F), px(150.0F)));
    const int buttonHeight = std::max(1,
        std::min(px(11.0F), panelHeight));
    const int buttonX = (safeWidth - buttonWidth) / 2;
    const int maximumButtonY = panelY + panelHeight - buttonHeight;
    const int resumeY = std::clamp(
        panelY + panelHeight - px(36.0F), panelY, maximumButtonY);
    const int restartY = std::clamp(
        resumeY - px(14.0F), panelY, maximumButtonY);
    const int mainMenuY = std::clamp(
        resumeY - px(28.0F), panelY, maximumButtonY);
    const int settingsY = std::clamp(
        resumeY - px(42.0F), panelY, maximumButtonY);
    return {
        scale,
        textScale,
        {panelX, panelY, panelWidth, panelHeight},
        {buttonX, resumeY, buttonWidth, buttonHeight},
        {buttonX, restartY, buttonWidth, buttonHeight},
        {buttonX, mainMenuY, buttonWidth, buttonHeight},
        {buttonX, settingsY, buttonWidth, buttonHeight},
    };
}

std::optional<HudPauseSelection> pauseMenuSelectionAt(
    const int width,
    const int height,
    const float pointerX,
    const float pointerY, const std::uint16_t uiScalePercent) noexcept
{
    if (width <= 0 || height <= 0 || !std::isfinite(pointerX)
        || !std::isfinite(pointerY)) {
        return std::nullopt;
    }
    const int pixelX = static_cast<int>(pointerX);
    const int pixelY = height - 1 - static_cast<int>(pointerY);
    const PauseMenuLayout layout = makePauseMenuLayout(width, height, uiScalePercent);
    if (layout.resumeButton.contains(pixelX, pixelY)) {
        return HudPauseSelection::Resume;
    }
    if (layout.restartButton.contains(pixelX, pixelY)) {
        return HudPauseSelection::RestartRun;
    }
    if (layout.mainMenuButton.contains(pixelX, pixelY)) {
        return HudPauseSelection::MainMenu;
    }
    if (layout.settingsButton.contains(pixelX, pixelY)) {
        return HudPauseSelection::Settings;
    }
    return std::nullopt;
}

ControlsMenuLayout makeControlsMenuLayout(
    const int width, const int height) noexcept
{
    const int safeWidth = std::max(width, 1);
    const int safeHeight = std::max(height, 1);
    const int scale = safeWidth >= 640 && safeHeight >= 360 ? 2 : 1;
    const int panelWidth = std::max(1,
        std::min(safeWidth - 16, 280 * scale));
    const int panelHeight = std::max(1,
        std::min(safeHeight - 16, 230 * scale));
    const int panelX = (safeWidth - panelWidth) / 2;
    const int panelY = (safeHeight - panelHeight) / 2;
    const int buttonWidth = std::max(1,
        std::min(panelWidth - (20 * scale), 96 * scale));
    const int buttonHeight = std::max(1,
        std::min(12 * scale, panelHeight));
    const int buttonY = std::clamp(panelY + (5 * scale), panelY,
        panelY + panelHeight - buttonHeight);
    return {scale, {panelX, panelY, panelWidth, panelHeight},
        {(safeWidth - buttonWidth) / 2, buttonY, buttonWidth, buttonHeight}};
}

bool controlsMenuBackAt(const int width, const int height,
    const float pointerX, const float pointerY) noexcept
{
    if (width <= 0 || height <= 0 || !std::isfinite(pointerX)
        || !std::isfinite(pointerY)) {
        return false;
    }
    const int pixelX = static_cast<int>(pointerX);
    const int pixelY = height - 1 - static_cast<int>(pointerY);
    return makeControlsMenuLayout(width, height).backButton.contains(
        pixelX, pixelY);
}

ResultMenuLayout makeResultMenuLayout(const int width, const int height,
    const std::uint16_t uiScalePercent) noexcept
{
    const int safeWidth = std::max(width, 1);
    const int safeHeight = std::max(height, 1);
    const int scale = safeWidth >= 640 && safeHeight >= 360 ? 2 : 1;
    const float requestedScale = static_cast<float>(scale)
        * static_cast<float>(std::clamp<std::uint16_t>(uiScalePercent, 75U, 200U)) / 100.0F;
    const float uiScale = std::min({requestedScale,
        std::max(0.1F, static_cast<float>(safeWidth - 16) / 220.0F),
        std::max(0.1F, static_cast<float>(safeHeight - 16) / 162.0F)});
    const int panelWidth = std::max(1,
        std::min(safeWidth - 16, static_cast<int>(std::lround(220.0F * uiScale))));
    const int panelHeight = std::max(1,
        std::min(safeHeight - 16, static_cast<int>(std::lround(162.0F * uiScale))));
    const int panelX = (safeWidth - panelWidth) / 2;
    const int panelY = (safeHeight - panelHeight) / 2;
    const int buttonWidth = std::max(1,
        std::min(panelWidth - static_cast<int>(std::lround(20.0F * uiScale)),
            static_cast<int>(std::lround(112.0F * uiScale))));
    const int buttonHeight = std::max(1,
        std::min(static_cast<int>(std::lround(13.0F * uiScale)), panelHeight));
    const int buttonX = (safeWidth - buttonWidth) / 2;
    const int maximumButtonY = panelY + panelHeight - buttonHeight;
    const int playAgainY = std::clamp(
        panelY + static_cast<int>(std::lround(78.0F * uiScale)),
        panelY, maximumButtonY);
    const int replaySeedY = std::clamp(
        playAgainY - static_cast<int>(std::lround(18.0F * uiScale)),
        panelY, maximumButtonY);
    const int mainMenuY = std::clamp(
        playAgainY - static_cast<int>(std::lround(36.0F * uiScale)),
        panelY, maximumButtonY);
    const int exitY = std::clamp(
        playAgainY - static_cast<int>(std::lround(54.0F * uiScale)),
        panelY, maximumButtonY);
    return {
        scale,
        uiScale,
        {panelX, panelY, panelWidth, panelHeight},
        {buttonX, playAgainY, buttonWidth, buttonHeight},
        {buttonX, replaySeedY, buttonWidth, buttonHeight},
        {buttonX, mainMenuY, buttonWidth, buttonHeight},
        {buttonX, exitY, buttonWidth, buttonHeight},
    };
}

std::optional<HudResultMenuSelection> resultMenuSelectionAt(
    const int width,
    const int height,
    const float pointerX,
    const float pointerY, const std::uint16_t uiScalePercent) noexcept
{
    if (width <= 0 || height <= 0 || !std::isfinite(pointerX)
        || !std::isfinite(pointerY)) {
        return std::nullopt;
    }
    const int pixelX = static_cast<int>(pointerX);
    const int pixelY = height - 1 - static_cast<int>(pointerY);
    const ResultMenuLayout layout = makeResultMenuLayout(width, height,
        uiScalePercent);
    if (layout.playAgainButton.contains(pixelX, pixelY)) {
        return HudResultMenuSelection::PlayAgain;
    }
    if (layout.replaySeedButton.contains(pixelX, pixelY)) {
        return HudResultMenuSelection::ReplaySeed;
    }
    if (layout.mainMenuButton.contains(pixelX, pixelY)) {
        return HudResultMenuSelection::MainMenu;
    }
    if (layout.exitButton.contains(pixelX, pixelY)) {
        return HudResultMenuSelection::ExitGame;
    }
    return std::nullopt;
}

ExitConfirmationLayout makeExitConfirmationLayout(
    const int width,
    const int height, const std::uint16_t uiScalePercent) noexcept
{
    const int safeWidth = std::max(width, 1);
    const int safeHeight = std::max(height, 1);
    const int scale = safeWidth >= 640 && safeHeight >= 360 ? 2 : 1;
    const float textScale = static_cast<float>(scale)
        * static_cast<float>(std::clamp<std::uint16_t>(uiScalePercent, 75U, 200U)) / 100.0F;
    const auto px = [textScale](const float units) {
        return static_cast<int>(std::lround(units * textScale));
    };
    const int panelWidth = std::max(1,
        std::min(safeWidth - 16, px(210.0F)));
    const int panelHeight = std::max(1,
        std::min(safeHeight - 16, px(84.0F)));
    const int panelX = (safeWidth - panelWidth) / 2;
    const int panelY = (safeHeight - panelHeight) / 2;
    const int buttonWidth = std::max(1,
        std::min((panelWidth - px(30.0F)) / 2, px(76.0F)));
    const int buttonHeight = std::max(1,
        std::min(px(13.0F), panelHeight));
    const int maximumButtonX = panelX + panelWidth - buttonWidth;
    const int maximumButtonY = panelY + panelHeight - buttonHeight;
    const int gap = px(8.0F);
    const int cancelX = std::clamp(
        (safeWidth / 2) - buttonWidth - (gap / 2),
        panelX, maximumButtonX);
    const int exitX = std::clamp(
        (safeWidth / 2) + (gap / 2), panelX, maximumButtonX);
    const int buttonY = std::clamp(
        panelY + px(16.0F), panelY, maximumButtonY);
    return {
        scale,
        textScale,
        {panelX, panelY, panelWidth, panelHeight},
        {cancelX, buttonY, buttonWidth, buttonHeight},
        {exitX, buttonY, buttonWidth, buttonHeight},
    };
}

std::optional<HudExitConfirmationSelection> exitConfirmationSelectionAt(
    const int width,
    const int height,
    const float pointerX,
    const float pointerY, const std::uint16_t uiScalePercent) noexcept
{
    if (width <= 0 || height <= 0 || !std::isfinite(pointerX)
        || !std::isfinite(pointerY)) {
        return std::nullopt;
    }
    const int pixelX = static_cast<int>(pointerX);
    const int pixelY = height - 1 - static_cast<int>(pointerY);
    const ExitConfirmationLayout layout
        = makeExitConfirmationLayout(width, height, uiScalePercent);
    if (layout.cancelButton.contains(pixelX, pixelY)) {
        return HudExitConfirmationSelection::Cancel;
    }
    if (layout.exitButton.contains(pixelX, pixelY)) {
        return HudExitConfirmationSelection::ExitGame;
    }
    return std::nullopt;
}

SettingsMenuLayout makeSettingsMenuLayout(const int width, const int height) noexcept
{
    const int safeWidth = std::max(width, 1);
    const int safeHeight = std::max(height, 1);
    const int scale = safeWidth >= 640 && safeHeight >= 520 ? 2 : 1;
    const int panelWidth = std::max(1,
        std::min(safeWidth - 16, 300 * scale));
    const int panelHeight = std::max(1,
        std::min(safeHeight - 16, 244 * scale));
    const int panelX = (safeWidth - panelWidth) / 2;
    const int panelY = (safeHeight - panelHeight) / 2;
    const int rowWidth = std::max(1,
        std::min(panelWidth - (20 * scale), 250 * scale));
    const int desiredRowHeight = std::max(1, std::min(13 * scale, panelHeight));
    const int rowX = (safeWidth - rowWidth) / 2;
    const int maximumRowY = panelY + panelHeight - desiredRowHeight;
    const int bottomRowY = std::clamp(
        panelY + (24 * scale), panelY, maximumRowY);
    const int topRowLimit = std::clamp(
        panelY + panelHeight - (26 * scale) - desiredRowHeight,
        bottomRowY, maximumRowY);
    constexpr int rowCount
        = static_cast<int>(HudSettingsSelection::Count);
    const int rowPitch = rowCount > 1
        ? std::min(18 * scale,
            (topRowLimit - bottomRowY) / (rowCount - 1))
        : 0;
    const int rowHeight = rowCount > 1
        ? std::min(desiredRowHeight, std::max(1, rowPitch))
        : desiredRowHeight;

    SettingsMenuLayout layout;
    layout.scale = scale;
    layout.panel = {panelX, panelY, panelWidth, panelHeight};
    for (std::size_t index = 0U; index < layout.rows.size(); ++index) {
        const int rowY = bottomRowY
            + ((rowCount - 1 - static_cast<int>(index)) * rowPitch);
        layout.rows[index] = {rowX, rowY, rowWidth, rowHeight};
        if (index < static_cast<std::size_t>(HudSettingsSelection::Back)
            && rowWidth >= 3) {
            const int adjustmentWidth = std::min(rowWidth, 104 * scale);
            const int arrowWidth = std::max(1,
                std::min(rowHeight, adjustmentWidth / 4));
            const int adjustmentX = rowX + rowWidth - adjustmentWidth;
            layout.decrementButtons[index]
                = {adjustmentX, rowY, arrowWidth, rowHeight};
            layout.incrementButtons[index]
                = {rowX + rowWidth - arrowWidth, rowY, arrowWidth, rowHeight};
        }
    }
    return layout;
}

std::optional<HudSettingsSelection> settingsMenuSelectionAt(
    const int width,
    const int height,
    const float pointerX,
    const float pointerY) noexcept
{
    if (width <= 0 || height <= 0 || !std::isfinite(pointerX)
        || !std::isfinite(pointerY)) {
        return std::nullopt;
    }
    const int pixelX = static_cast<int>(pointerX);
    const int pixelY = height - 1 - static_cast<int>(pointerY);
    const SettingsMenuLayout layout = makeSettingsMenuLayout(width, height);
    for (std::size_t index = 0U; index < layout.rows.size(); ++index) {
        if (layout.rows[index].contains(pixelX, pixelY)) {
            return static_cast<HudSettingsSelection>(index);
        }
    }
    return std::nullopt;
}

std::optional<int> settingsMenuAdjustmentDirectionAt(
    const int width,
    const int height,
    const float pointerX,
    const float pointerY) noexcept
{
    if (width <= 0 || height <= 0 || !std::isfinite(pointerX)
        || !std::isfinite(pointerY)) {
        return std::nullopt;
    }
    const int pixelX = static_cast<int>(pointerX);
    const int pixelY = height - 1 - static_cast<int>(pointerY);
    const SettingsMenuLayout layout = makeSettingsMenuLayout(width, height);
    for (std::size_t index = 0U; index < layout.rows.size(); ++index) {
        if (layout.decrementButtons[index].contains(pixelX, pixelY)) {
            return -1;
        }
        if (layout.incrementButtons[index].contains(pixelX, pixelY)) {
            return 1;
        }
    }
    return std::nullopt;
}

bool isSpherePotentiallyVisible(
    const CameraData& camera,
    const wkc::core::Vec3 center,
    const float radius,
    const float aspectRatio) noexcept
{
    const auto finiteVec3 = [](const wkc::core::Vec3 value) {
        return std::isfinite(value.x) && std::isfinite(value.y)
            && std::isfinite(value.z);
    };
    if (!finiteVec3(camera.position) || !finiteVec3(camera.forward)
        || !finiteVec3(center) || !std::isfinite(radius) || radius < 0.0F
        || !std::isfinite(aspectRatio) || aspectRatio <= 0.0F
        || !std::isfinite(camera.verticalFieldOfViewDegrees)) {
        return true;
    }

    const wkc::core::Vec3 forward = wkc::core::normalized(camera.forward);
    if (wkc::core::dot(forward, forward) <= 1.0e-6F) {
        return true;
    }
    const wkc::core::Vec3 offset = center - camera.position;
    const float distance = wkc::core::length(offset);
    if (distance <= radius + 1.0e-4F) {
        return true;
    }

    constexpr float degreesToRadians = std::numbers::pi_v<float> / 180.0F;
    constexpr float safetyMarginDegrees = 14.0F;
    const float verticalHalfAngle = std::clamp(
        camera.verticalFieldOfViewDegrees * 0.5F, 1.0F, 89.0F)
        * degreesToRadians;
    const float horizontalHalfAngle = std::atan(
        std::tan(verticalHalfAngle) * aspectRatio);
    const float viewHalfAngle = std::min(
        std::max(verticalHalfAngle, horizontalHalfAngle)
            + (safetyMarginDegrees * degreesToRadians),
        0.75F * std::numbers::pi_v<float>);
    const float angularRadius = std::asin(std::clamp(radius / distance, 0.0F, 1.0F));
    const float directionCosine = std::clamp(
        wkc::core::dot(offset * (1.0F / distance), forward), -1.0F, 1.0F);
    const float centerAngle = std::acos(directionCosine);
    return centerAngle <= viewHalfAngle + angularRadius;
}

bool isAabbPotentiallyVisible(
    const CameraData& camera,
    const wkc::core::Aabb& bounds,
    const float aspectRatio) noexcept
{
    if (!bounds.isValid()) {
        return true;
    }
    const wkc::core::Vec3 center
        = (bounds.minimum + bounds.maximum) * 0.5F;
    const float radius = wkc::core::length(
        (bounds.maximum - bounds.minimum) * 0.5F);
    return isSpherePotentiallyVisible(camera, center, radius, aspectRatio);
}

std::optional<wkc::core::Aabb> corridorRenderBounds(
    const CorridorRenderData& corridor) noexcept
{
    if (corridor.points.empty() || !std::isfinite(corridor.width)
        || !std::isfinite(corridor.height) || corridor.width <= 0.0F
        || corridor.height <= 0.0F) {
        return std::nullopt;
    }
    const auto finiteVec3 = [](const wkc::core::Vec3 value) {
        return std::isfinite(value.x) && std::isfinite(value.y)
            && std::isfinite(value.z);
    };
    if (!finiteVec3(corridor.points.front())) {
        return std::nullopt;
    }
    wkc::core::Vec3 minimum = corridor.points.front();
    wkc::core::Vec3 maximum = corridor.points.front();
    for (const wkc::core::Vec3 point : corridor.points) {
        if (!finiteVec3(point)) {
            return std::nullopt;
        }
        minimum.x = std::min(minimum.x, point.x);
        minimum.y = std::min(minimum.y, point.y);
        minimum.z = std::min(minimum.z, point.z);
        maximum.x = std::max(maximum.x, point.x);
        maximum.y = std::max(maximum.y, point.y);
        maximum.z = std::max(maximum.z, point.z);
    }
    const float halfWidth = corridor.width * 0.5F;
    return wkc::core::Aabb{
        {minimum.x - halfWidth, minimum.y, minimum.z - halfWidth},
        {maximum.x + halfWidth, maximum.y + corridor.height,
            maximum.z + halfWidth},
    };
}

std::string runTimeText(const std::uint64_t elapsedTicks)
{
    constexpr std::uint64_t ticksPerSecond = 60U;
    const std::uint64_t totalSeconds = elapsedTicks / ticksPerSecond;
    const std::uint64_t centiseconds
        = ((elapsedTicks % ticksPerSecond) * 100U) / ticksPerSecond;
    const std::uint64_t seconds = totalSeconds % 60U;
    const std::uint64_t totalMinutes = totalSeconds / 60U;
    const std::uint64_t minutes = totalMinutes % 60U;
    const std::uint64_t hours = totalMinutes / 60U;

    std::ostringstream text;
    text << std::setfill('0');
    if (hours > 0U) {
        text << std::setw(2) << hours << ':';
    }
    text << std::setw(2) << (hours > 0U ? minutes : totalMinutes)
         << ':' << std::setw(2) << seconds
         << '.' << std::setw(2) << centiseconds;
    return text.str();
}

wkc::core::Vec3 impactVisualColor(
    const ImpactVisualMaterial material,
    const float strength) noexcept
{
    const float safeStrength = std::clamp(
        std::isfinite(strength) ? strength : 0.0F, 0.0F, 1.0F);
    wkc::core::Vec3 color;
    switch (material) {
    case ImpactVisualMaterial::Metal:
        color = {1.0F, 0.68F, 0.22F};
        break;
    case ImpactVisualMaterial::Composite:
        color = {0.72F, 0.48F, 0.25F};
        break;
    case ImpactVisualMaterial::Flesh:
        color = {0.78F, 0.10F, 0.07F};
        break;
    }
    return color * (0.35F + (safeStrength * 0.65F));
}

float impactVisualSize(const float strength) noexcept
{
    const float safeStrength = std::clamp(
        std::isfinite(strength) ? strength : 0.0F, 0.0F, 1.0F);
    return 0.025F + (safeStrength * 0.055F);
}

DroppedWeaponPose sampleDroppedWeaponPose(
    const wkc::core::Seed visualSeed, const wkc::core::Aabb& meshBounds,
    const float progress) noexcept
{
    const float t = std::clamp(std::isfinite(progress) ? progress : 1.0F,
        0.0F, 1.0F);
    const std::uint64_t variation = visualSeed ^ (visualSeed >> 17U)
        ^ (visualSeed << 13U);
    const float yawVariation = static_cast<float>(variation % 51U) - 25.0F;
    const float side = (variation & 0x80U) == 0U ? 1.0F : -1.0F;
    const float settle = t * t * (3.0F - 2.0F * t);
    const float rollDegrees = side * (18.0F + 72.0F * settle);
    const float roll = rollDegrees * std::numbers::pi_v<float> / 180.0F;
    // At rest the roll is exactly 90 degrees, so the side of the
    // rendered mesh determines the contact height. During the fall,
    // the rotated bounds also keep the model clear of the floor.
    const float sine = std::sin(roll);
    const float cosine = std::cos(roll);
    const float lowestProjectedPoint
        = std::min(sine * meshBounds.minimum.x, sine * meshBounds.maximum.x)
        + std::min(cosine * meshBounds.minimum.y, cosine * meshBounds.maximum.y);
    constexpr float floorClearance = 0.001F;
    return {
        .yawDegrees = yawVariation + (1.0F - settle) * side * 16.0F,
        .rollDegrees = rollDegrees,
        .height = floorClearance - lowestProjectedPoint
            + (1.0F - t) * (1.0F - t) * 0.78F
            + 0.12F * std::sin(t * std::numbers::pi_v<float>),
    };
}

WeaponReloadPose sampleWeaponReloadPose(
    const HudWeaponRole role, const float progress, const std::uint32_t roundCount) noexcept
{
    const float p = std::clamp(std::isfinite(progress) ? progress : 0.0F, 0.0F, 1.0F);
    const auto ease = [p](const float from, const float to) {
        const float t = std::clamp((p - from) / (to - from), 0.0F, 1.0F);
        return t * t * (3.0F - 2.0F * t);
    };
    WeaponReloadPose pose;
    if (role == HudWeaponRole::Knife) { pose.magazineVisible = false; return pose; }
    const float hold = ease(0.0F, 0.16F) * (1.0F - ease(0.84F, 1.0F));
    float cycle = 0.0F;
    switch (role) {
    case HudWeaponRole::Pistol:
        pose.weapon = {{-0.09F, 0.18F, -0.025F}, {12.0F, -8.0F, 34.0F}};
        // The support hand clears the seated magazine and reaches the slide
        // before pulling; gameplay's reload duration is unchanged.
        cycle = ease(0.85F, 0.89F) * (1.0F - ease(0.89F, 0.92F));
        pose.mechanismOffset.z = -0.085F * cycle;
        break;
    case HudWeaponRole::Carbine:
        pose.weapon = {{-0.08F, 0.22F, -0.04F}, {7.0F, 10.0F, -22.0F}};
        // The support hand must settle on the handle before it starts moving.
        cycle = ease(0.86F, 0.91F) * (1.0F - ease(0.91F, 0.98F));
        pose.mechanismOffset.z = -0.12F * cycle;
        break;
    case HudWeaponRole::SubmachineGun:
        pose.weapon = {{-0.045F, 0.18F, 0.02F}, {4.0F, -6.0F, 20.0F}};
        cycle = ease(0.78F, 0.85F) * (1.0F - ease(0.85F, 0.94F));
        pose.mechanismOffset.z = -0.095F * cycle;
        break;
    case HudWeaponRole::Sniper:
        pose.weapon = {{-0.06F, 0.18F, -0.03F}, {3.0F, 12.0F, -16.0F}};
        // Dominant hand reaches the right-side bolt before it moves; the
        // support hand is back on the fore-end before the closing stroke.
        cycle = ease(0.11F, 0.20F) * (1.0F - ease(0.85F, 0.93F));
        pose.mechanismRotationDegrees.z = 50.0F * ease(0.07F, 0.12F)
            * (1.0F - ease(0.93F, 0.97F));
        pose.mechanismOffset.z = -0.13F * cycle;
        break;
    case HudWeaponRole::Shotgun: {
        pose.weapon = {{-0.06F, 0.20F, 0.015F}, {6.0F, -8.0F, -38.0F}};
        const float rounds = static_cast<float>(std::clamp(roundCount, 1U, 32U));
        const float duration = rounds * gameplay::shotgunShellReloadSeconds + gameplay::shotgunReadySeconds;
        const float loadingEnd = (duration - gameplay::shotgunReadySeconds) / duration;
        pose.magazineVisible = p >= 0.096F / duration && p < loadingEnd;
        if (pose.magazineVisible) {
            const float phase = std::fmod(p * duration / gameplay::shotgunShellReloadSeconds, 1.0F);
            // Once inserted, this cartridge belongs inside the tube, not in
            // the hand that is reaching for the next one.
            pose.magazineVisible = phase < 0.87F;
            const float t = std::clamp(phase / 0.86F, 0.0F, 1.0F);
            const float insert = t * t * (3.0F - 2.0F * t);
            pose.magazineOffset = {-0.13F * (1.0F - insert),
                -0.22F * (1.0F - insert), -0.10F * (1.0F - insert)};
        }
        // The final shell is seated first. Give the hand 72 ms to leave the
        // loading port and grasp the fore-end before moving the pump.
        cycle = ease(loadingEnd + 0.072F / duration,
            loadingEnd + (1.0F - loadingEnd) * 0.55F)
            * (1.0F - ease(loadingEnd + (1.0F - loadingEnd) * 0.60F, 0.99F));
        pose.mechanismOffset.z = -0.18F * cycle;
        break;
    }
    case HudWeaponRole::Knife: break;
    default: return {};
    }
    if (role != HudWeaponRole::Shotgun) {
        // The old magazine leaves permanently. A different full magazine enters
        // from outside the view; both instances reuse the same immutable mesh.
        constexpr float release = gameplay::magazineReleaseProgress;
        const float sideways = role == HudWeaponRole::Carbine ? -0.055F
            : role == HudWeaponRole::SubmachineGun ? 0.035F : 0.0F;
        const float depth = role == HudWeaponRole::Pistol ? -0.10F : -0.035F;
        if (p < release) {
            const float extract = ease(role == HudWeaponRole::Sniper ? 0.28F : 0.14F, release);
            pose.magazineOffset = {sideways * extract, -0.24F * extract, depth * extract};
        } else {
            pose.magazineVisible = p >= 0.53F;
            const float insert = 1.0F - ease(0.53F,
                role == HudWeaponRole::SubmachineGun ? 0.71F : 0.78F);
            pose.magazineOffset = {sideways * insert, -0.42F * insert, depth * insert};
            pose.discardedMagazineVisible = p < 0.70F;
            if (pose.discardedMagazineVisible) {
                const float t = (p - release) / (0.70F - release);
                const float side = role == HudWeaponRole::Pistol
                    || role == HudWeaponRole::SubmachineGun ? 1.0F : -1.0F;
                pose.discardedMagazineOffset = {sideways + side * 0.20F * t,
                    -0.24F - 0.28F * t - 0.65F * t * t, depth - 0.08F * t};
                pose.discardedMagazineRotationDegrees = {70.0F * t, 0.0F, side * 105.0F * t};
            }
        }
        // Canonical endpoint poses must be identical to idle, including hidden data.
        if (p >= 1.0F) pose.magazineOffset = {};
    }
    pose.weapon.offset = pose.weapon.offset * hold;
    pose.weapon.rotationDegrees = pose.weapon.rotationDegrees * hold;
    return pose;
}

WeaponEquipPresentation sampleWeaponEquipPresentation(
    const WeaponViewmodelRenderData& weapon) noexcept
{
    WeaponEquipPresentation result{weapon, true};
    if (!weapon.equipTransitionActive) return result;
    const float progress = std::clamp(
        std::isfinite(weapon.equipTransitionProgress)
            ? weapon.equipTransitionProgress : 1.0F, 0.0F, 1.0F);
    const bool stowing = progress < 0.5F;
    const float halfProgress = stowing ? progress * 2.0F
        : (progress - 0.5F) * 2.0F;
    const float eased = halfProgress * halfProgress * (3.0F - 2.0F * halfProgress);
    result.weapon.carryMotion = stowing ? eased : 1.0F - eased;
    if (stowing) {
        result.weapon.role = weapon.equipOutgoingRole;
        result.weapon.grenadeSelected = weapon.equipOutgoingGrenade;
        result.weapon.grenadeVisible = true;
    }
    result.weapon.reloadProgress = 0.0F;
    result.weapon.equipStrength = 0.0F;
    result.weapon.recoilStrength = 0.0F;
    result.weapon.meleeStrength = 0.0F;
    result.weapon.muzzleFlashStrength = 0.0F;
    result.weapon.aimStrength = 0.0F;
    result.weapon.gaitWeight = 0.0F;
    result.visible = (!stowing || weapon.equipOutgoingVisible)
        && result.weapon.carryMotion < 0.98F;
    return result;
}

float sniperScopeStrength(const WeaponViewmodelRenderData& weapon) noexcept
{
    if (!weapon.visible || weapon.role != HudWeaponRole::Sniper
        || !std::isfinite(weapon.aimStrength)
        || !std::isfinite(weapon.reloadProgress) || weapon.reloadProgress != 0.0F
        || !std::isfinite(weapon.equipStrength) || weapon.equipStrength != 0.0F) {
        return 0.0F;
    }
    const float blend = std::clamp(weapon.aimStrength, 0.0F, 1.0F);
    return blend * blend * (3.0F - 2.0F * blend);
}

WeaponViewmodelPose sampleWeaponViewmodelPose(
    const WeaponViewmodelRenderData& weapon) noexcept
{
    const auto sanitized = [](const float value) {
        return std::clamp(std::isfinite(value) ? value : 0.0F, 0.0F, 1.0F);
    };
    const float recoil = sanitized(weapon.recoilStrength);
    const float reload = sanitized(weapon.reloadProgress);
    const float equip = sanitized(weapon.equipStrength);
    const float melee = sanitized(weapon.meleeStrength);
    const float crouch = sanitized(weapon.crouchStrength);
    const float airborne = sanitized(weapon.airborneStrength);
    const float aim = sanitized(weapon.aimStrength);
    const float gaitWeight = sanitized(weapon.gaitWeight) * (1.0F - airborne)
        * (1.0F - 0.65F * crouch) * (1.0F - 0.88F * aim);
    const float phase = std::isfinite(weapon.gaitPhase)
        ? std::remainder(weapon.gaitPhase, 2.0F * std::numbers::pi_v<float>) : 0.0F;
    // The near-pass root is shared by weapon, magazine and both hands.
    // Synchronize a restrained step response without breaking their contacts.
    const float stepSide = std::sin(phase) * gaitWeight;
    const float stepLift = (1.0F - std::cos(2.0F * phase)) * 0.5F * gaitWeight;
    const float carry = sanitized(weapon.carryMotion);
    const float mountTravel = carry * carry;
    // These four exits line up with the planned back and belt mounts. The
    // outgoing item reaches its mount before the incoming one leaves it.
    const wkc::core::Vec3 carryOffset = weapon.grenadeSelected
        ? wkc::core::Vec3{-0.73F, -0.75F, -0.10F}
        : weapon.role == HudWeaponRole::Knife
            ? wkc::core::Vec3{-0.82F, -0.86F, -0.23F}
        : weapon.role == HudWeaponRole::Pistol
            ? wkc::core::Vec3{0.43F, -0.91F, -0.28F}
            : wkc::core::Vec3{0.33F, 0.72F, -0.55F};
    const wkc::core::Vec3 carryRotation = weapon.grenadeSelected
        ? wkc::core::Vec3{12.0F, -18.0F, 68.0F}
        : weapon.role == HudWeaponRole::Knife
            ? wkc::core::Vec3{8.0F, -15.0F, 75.0F}
        : weapon.role == HudWeaponRole::Pistol
            ? wkc::core::Vec3{12.0F, 18.0F, -62.0F}
            : wkc::core::Vec3{-27.0F, 42.0F, 48.0F};
    const WeaponReloadPose reloadPose = sampleWeaponReloadPose(
        weapon.role, reload, weapon.reloadRoundCount);
    const float meleeArc = melee > 0.0F
        ? std::sin((1.0F - melee) * 3.14159265358979323846F)
        : 0.0F;
    const float mass = weapon.role != HudWeaponRole::Pistol
        && weapon.role != HudWeaponRole::Knife ? 0.72F : 1.0F;
    return {
        .offset = {
            reloadPose.weapon.offset.x - (0.18F * meleeArc) + (0.012F * stepSide)
                + carryOffset.x * mountTravel,
            (-0.34F * equip) + reloadPose.weapon.offset.y + (0.025F * recoil)
                - (0.045F * crouch) - (0.025F * airborne) + (0.009F * stepLift)
                + carryOffset.y * mountTravel,
            (-0.12F * recoil * mass) + reloadPose.weapon.offset.z
                + (0.20F * meleeArc) - (0.035F * airborne)
                + carryOffset.z * mountTravel,
        },
        .rotationDegrees = {
            (-8.0F * recoil * mass) + reloadPose.weapon.rotationDegrees.x
                - (22.0F * meleeArc) + (3.0F * crouch)
                + (4.0F * airborne) + carryRotation.x * mountTravel,
            reloadPose.weapon.rotationDegrees.y + (16.0F * meleeArc)
                + carryRotation.y * mountTravel,
            reloadPose.weapon.rotationDegrees.z - (58.0F * meleeArc)
                + (0.9F * stepSide) + carryRotation.z * mountTravel,
        },
    };
}

wkc::core::Mat4 sampleWeaponPresentationTransform(const WeaponViewmodelRenderData& weapon) noexcept
{
    using namespace wkc::core;
    const auto pose=sampleWeaponViewmodelPose(weapon);
    const bool knife=weapon.role==HudWeaponRole::Knife;
    const bool primary=!knife && weapon.role!=HudWeaponRole::Pistol;
    const Vec3 base{primary ? .47F : knife ? .38F : .27F,
        primary ? -.30F : knife ? -.31F : -.22F,
        primary ? 1.18F : knife ? .83F : .94F};
    // Perspective-equivalent near space: halve BOTH translation and scale.
    // Screen framing is unchanged, while arms can use human-scale reach.
    constexpr float nearScale=.5F;
    constexpr float radians=std::numbers::pi_v<float>/180;
    const float scale=(knife ? .80F : primary ? .78F : .80F)*nearScale;
    return translationMatrix((base+pose.offset+Vec3{0,-.65F*sniperScopeStrength(weapon),0})*nearScale)
        *rotationZMatrix(pose.rotationDegrees.z*radians)
        *rotationYMatrix((pose.rotationDegrees.y+(knife ? -35.0F : primary ? -23.0F : -28.0F))*radians)
        *rotationXMatrix((pose.rotationDegrees.x+(knife ? -28.0F : -7.0F))*radians)
        *scaleMatrix({scale,scale,scale});
}

ShadowBudgetResult optimizeShadowBudget(
    RoomLightingRenderData& lighting,
    const wkc::core::Vec3 observerPosition,
    const std::span<const ShadowOccluderRenderData> candidates) noexcept
{
    const std::size_t lightCount = std::min<std::size_t>(
        lighting.lightCount, maxRenderedRoomLights);
    std::stable_sort(
        lighting.lights.begin(), lighting.lights.begin() + lightCount,
        [observerPosition](const PointLightRenderData& left,
            const PointLightRenderData& right) {
            const bool leftActive = std::isfinite(left.intensity)
                && left.intensity > 1.0e-4F;
            const bool rightActive = std::isfinite(right.intensity)
                && right.intensity > 1.0e-4F;
            if (leftActive != rightActive) {
                return leftActive;
            }
            const wkc::core::Vec3 leftOffset = left.position - observerPosition;
            const wkc::core::Vec3 rightOffset = right.position - observerPosition;
            return wkc::core::dot(leftOffset, leftOffset)
                < wkc::core::dot(rightOffset, rightOffset);
        });

    std::size_t activeLights = 0U;
    while (activeLights < lightCount
        && std::isfinite(lighting.lights[activeLights].intensity)
        && lighting.lights[activeLights].intensity > 1.0e-4F) {
        ++activeLights;
    }
    lighting.shadowLightCount = static_cast<std::uint32_t>(
        std::min(activeLights, maxShadowCastingLights));

    struct RankedOccluder {
        ShadowOccluderRenderData occluder{};
        float distanceSquared{0.0F};
    };
    std::vector<RankedOccluder> ranked;
    ranked.reserve(candidates.size());
    const auto finiteVec3 = [](const wkc::core::Vec3 value) {
        return std::isfinite(value.x) && std::isfinite(value.y)
            && std::isfinite(value.z);
    };
    for (const ShadowOccluderRenderData candidate : candidates) {
        if (!candidate.bounds.isValid()
            || !finiteVec3(candidate.bounds.minimum)
            || !finiteVec3(candidate.bounds.maximum)) {
            continue;
        }
        const wkc::core::Vec3 center
            = (candidate.bounds.minimum + candidate.bounds.maximum) * 0.5F;
        bool influencesShadowLight = false;
        for (std::size_t lightIndex = 0U;
             lightIndex < lighting.shadowLightCount; ++lightIndex) {
            const PointLightRenderData& light = lighting.lights[lightIndex];
            const wkc::core::Vec3 lightOffset = center - light.position;
            const float extentRadius = wkc::core::length(
                (candidate.bounds.maximum - candidate.bounds.minimum) * 0.5F);
            const float influenceRange = std::max(light.range, 0.0F) + extentRadius;
            if (wkc::core::dot(lightOffset, lightOffset)
                <= influenceRange * influenceRange) {
                influencesShadowLight = true;
                break;
            }
        }
        if (!influencesShadowLight) {
            continue;
        }
        const wkc::core::Vec3 observerOffset = center - observerPosition;
        ranked.push_back({candidate,
            wkc::core::dot(observerOffset, observerOffset)});
    }
    std::stable_sort(ranked.begin(), ranked.end(),
        [](const RankedOccluder& left, const RankedOccluder& right) {
            if (left.occluder.structuralPriority
                != right.occluder.structuralPriority) {
                return left.occluder.structuralPriority;
            }
            return left.distanceSquared < right.distanceSquared;
        });

    const std::size_t selected = std::min({
        ranked.size(), maxActiveShadowOccluders, maxShadowOccluders});
    for (std::size_t index = 0U; index < selected; ++index) {
        lighting.shadowOccluders[index] = ranked[index].occluder;
    }
    lighting.shadowOccluderCount = static_cast<std::uint32_t>(selected);
    return {
        static_cast<std::uint32_t>(activeLights),
        static_cast<std::uint32_t>(candidates.size()),
        static_cast<std::uint32_t>(selected),
    };
}

} // namespace gdp::game::visual
