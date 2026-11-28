#pragma once

#include "core/Time.hpp"
#include "entities/EntityManager.hpp"
#include "game/LaunchSeed.hpp"
#include "game/PerformanceMonitor.hpp"
#include "game/MenuFlow.hpp"
#include "game/PlayerFeedback.hpp"
#include "game/ai/ActiveEnemyBrains.hpp"
#include "game/visual/GdpRenderData.hpp"
#include "game/visual/PlayerBodyAssets.hpp"
#include "gameplay/Collision.hpp"
#include "gameplay/Campaign.hpp"
#include "gameplay/Door.hpp"
#include "gameplay/Enemy.hpp"
#include "gameplay/Feedback.hpp"
#include "gameplay/Footstep.hpp"
#include "gameplay/ExitConfirmation.hpp"
#include "gameplay/MainMenu.hpp"
#include "gameplay/Pause.hpp"
#include "gameplay/RoomEvents.hpp"
#include "gameplay/Session.hpp"
#include "gameplay/SettingsMenu.hpp"
#include "game/MenuAdjustmentRepeat.hpp"
#include "gameplay/Speedrun.hpp"
#include "gameplay/ViewMotion.hpp"
#include "gameplay/Weapon.hpp"
#include "gameplay/Player.hpp"
#include "gameplay/PlayerGrenade.hpp"
#include "gameplay/Progression.hpp"
#include "gameplay/ResultMenu.hpp"
#include "platform/Input.hpp"
#include "platform/SdlGamepad.hpp"
#include "world/LightingGenerator.hpp"
#include "world/RoomArchitecture.hpp"
#include "world/WorldGenerator.hpp"

#include <cstdint>
#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

struct SDL_Window;
struct SDL_GLContextState;

namespace gdp::audio {
class AudioSystem;
}

namespace gdp::game::visual {
class GdpRenderer;
}

namespace gdp::game {

struct ApplicationConfig {
    bool headless{false};
    bool scriptedEnemies{false};
    bool testMode{false};
    bool storageRoomPreview{false};
    bool combatRoomPreview{false};
    bool bossRoomPreview{false};
    bool cafeteriaPreview{false};
    bool cafeteriaLongPreview{false};
    bool laboratoryPreview{false};
    bool technicalPreview{false};
    bool technicalLPreview{false};
    bool securityPreview{false};
    bool securityTPreview{false};
    bool securityIndicatorDemo{false};
    bool centralHubPreview{false};
    bool centralHubShadowPreview{false};
    bool legacyGeometryShadows{false};
    bool industrialCorridorPreview{false};
    std::optional<visual::CeilingFixtureVariant> fixturePreviewVariant;
    bool enableGamepad{true};
    std::optional<entities::EnemyArchetype> experimentalNeuralEnemy;
    std::optional<std::filesystem::path> neuralBrainPath;
    std::optional<std::filesystem::path> testBrainDirectory;
    std::optional<std::uint64_t> frameLimit;
    std::optional<gameplay::GraphicsQuality> benchmarkQuality;
    int windowWidth{1280};
    int windowHeight{720};
    wkc::core::Seed worldSeed{deterministicDefaultWorldSeed};
};

class Application {
public:
    explicit Application(ApplicationConfig config);
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    Application(Application&&) = delete;
    Application& operator=(Application&&) = delete;

    int run();

private:
    friend struct ApplicationMenuTestAccess;
    struct ActiveImpact {
        visual::ImpactRenderData render{};
        std::uint32_t roomId{0U};
        float remaining{0.0F};
    };
    struct BulletMark {
        visual::ImpactRenderData render{};
        std::uint32_t roomId{0U};
        std::optional<world::EdgeId> doorEdge{};
        float doorOffset{0.0F};
    };
    struct ActiveGrenadeBlast {
        wkc::core::Vec3 position{};
        std::uint32_t roomId{0U};
        float remaining{0.0F};
    };

    bool initialize();
    bool initializeRun();
    void processEvents();
    void processFrontendMenu();
    [[nodiscard]] MenuView frontendMenuView() const;
    void fixedUpdate(double fixedStepSeconds);
    void updateEnemyAnimationTransitions(bool deadOnly);
    void render();
    void shutdown(bool preserveWindow = false);
    [[nodiscard]] bool reinitializeRendererForNextRun();
    void setPaused(bool paused);
    [[nodiscard]] bool stageCampaignFloorReplay();
    [[nodiscard]] bool returnToMainMenu();
    void applyRuntimeSettings();
    void loadPersistedSettings();
    [[nodiscard]] bool savePersistedSettings();
    void loadPersistedSpeedrunRecord();
    [[nodiscard]] bool savePersistedSpeedrunRecord();
    void loadPersistedCampaignCheckpoint();
    [[nodiscard]] bool saveCurrentCampaignCheckpoint();
    [[nodiscard]] bool clearPersistedCampaignCheckpoint();
    [[nodiscard]] bool deleteCampaignSave(std::size_t slot);
    [[nodiscard]] bool isCampaignExitTargeted() const;

    ApplicationConfig config_;
    wkc::platform::Input input_;
    wkc::platform::SdlGamepad gamepad_;
    bool gamepadConnected_{false};
    wkc::core::FixedStepClock clock_;
    gameplay::CollisionWorld baseCollisionWorld_;
    gameplay::CollisionWorld collisionWorld_;
    gameplay::Player player_;
    gameplay::Weapon weapon_;
    gameplay::ProgressionSystem progression_;
    std::optional<gameplay::CampaignCarryover> campaignCarryover_;
    std::optional<gameplay::CampaignCarryover> campaignFloorEntry_;
    gameplay::CampaignMissionState campaignMission_{};
    std::optional<gameplay::CampaignCheckpoint> campaignCheckpoint_;
    std::optional<std::filesystem::path> campaignCheckpointPath_;
    std::array<CampaignSlotInfo, 3> campaignSlots_{};
    std::size_t activeCampaignSlot_{0U};
    std::array<std::optional<std::filesystem::path>, 3> campaignSlotPaths_{};
    MenuFlowState menuFlow_{};
    PlayerFeedbackTransport playerFeedbackTransport_{};
    std::vector<gameplay::SpeedrunRecord> speedrunLeaderboard_;
    std::optional<std::filesystem::path> speedrunLeaderboardPath_;
    float runDifficulty_{1.0F};
    bool weaponDemo_{false};
    gameplay::SessionSystem session_;
    gameplay::FeedbackState feedback_;
    gameplay::FootstepState footsteps_;
    gameplay::ViewMotionState viewMotion_;
    visual::PlayerBodyMotion playerBodyMotion_{};
    gameplay::MainMenuState mainMenu_;
    gameplay::PauseMenuState pauseMenu_;
    gameplay::ResultMenuState resultMenu_;
    gameplay::SettingsMenuState settingsMenu_;
    bool controlsMenuActive_{false};
    gameplay::ExitConfirmationState exitConfirmation_;
    gameplay::PauseMenuCommand pauseConfirmationCommand_{gameplay::PauseMenuCommand::None};
    MenuAdjustmentRepeat menuAdjustmentRepeat_{};
    bool numericAdjustmentPendingSave_{false};
    std::optional<std::size_t> sliderDraggingRow_{};
    gameplay::RuntimeSettings runtimeSettings_;
    std::optional<gameplay::WindowResolution> appliedFullscreenResolution_{};
    std::optional<std::filesystem::path> settingsPath_;
    std::optional<gameplay::SpeedrunRecord> speedrunRecord_;
    gameplay::SpeedrunRecordResult latestSpeedrunRecordResult_{
        gameplay::SpeedrunRecordResult::Ineligible};
    std::optional<std::filesystem::path> speedrunRecordPath_;
    entities::EntityManager entities_;
    std::optional<gameplay::NeuralEnemyExperiment> neuralEnemyExperiment_;
    std::array<std::optional<gameplay::NeuralEnemyExperiment>,
        ai::activeEnemyBrainCount> activeEnemyBrains_;
    entities::EntityId terminalEntity_{};
    entities::EntityId exitTerminalEntity_{};
    world::RoomId bossRoomId_{0U};
    gameplay::PlayerCommand playerCommand_{};
    bool interactionPending_{false};
    bool jumpPending_{false};
    bool firePending_{false};
    bool quickMeleePending_{false};
    bool fireHeld_{false};
    bool grenadeSelected_{false};
    gameplay::GrenadeCookState grenadeCook_{};
    float grenadeThrowRemaining_{0.0F};
    float grenadeThrowChargeStrength_{0.0F};
    bool reloadPending_{false};
    bool dropPending_{false};
    std::optional<gameplay::WeaponArchetype> weaponSwitchPending_;
    float weaponRecoilRemaining_{0.0F};
    float weaponMeleeRemaining_{0.0F};
    float weaponMuzzleFlashRemaining_{0.0F};
    float weaponEquipRemaining_{0.0F};
    gameplay::WeaponArchetype presentedWeapon_{gameplay::WeaponArchetype::Pistol};
    gameplay::WeaponArchetype equipOutgoingWeapon_{gameplay::WeaponArchetype::Pistol};
    bool presentedGrenade_{false};
    bool equipOutgoingGrenade_{false};
    bool equipOutgoingVisible_{false};
    float equipSequenceRemaining_{0.0F};
    float equipSequenceDuration_{0.0F};
    float aimBlend_{0.0F};
    bool flashlightOn_{false};
    std::optional<world::World> world_;
    std::vector<world::RoomId> visitedRooms_;
    std::unordered_map<world::RoomId, float> roomEntryGraceRemaining_;
    std::vector<gameplay::RoomEventRuntime> roomEvents_;
    std::unordered_map<world::RoomId, std::uint64_t> roomEventPhaseStartTicks_;
    std::vector<world::RoomLightingPlan> roomLighting_;
    std::unordered_map<world::RoomId, std::vector<entities::EntityId>>
        roomFixtureEntities_;
    std::unordered_map<world::RoomId, std::uint64_t> roomMaterialKeys_;
    std::vector<visual::DoorRenderData> roomShellDoors_;
    std::unordered_map<world::EdgeId, std::uint64_t> corridorMaterialKeys_;
    std::unordered_map<world::RoomId,
        std::vector<world::RoomArchitecturePart>> roomArchitectureParts_;
    std::unordered_map<world::EdgeId, gameplay::DoorRuntime> doorRuntimes_;
    std::unordered_map<world::EdgeId, std::uint64_t> doorAudioEventCounters_;
    std::unordered_map<std::uint64_t, visual::EnemyAnimationTransition>
        enemyAnimationTransitions_;
    std::vector<ActiveImpact> activeImpacts_;
    std::vector<BulletMark> bulletMarks_;
    std::vector<ActiveGrenadeBlast> activeGrenadeBlasts_;
    gameplay::PlayerGrenadeSystem playerGrenades_;
    gameplay::EnemyProjectileSystem enemyProjectiles_;
    std::unique_ptr<gdp::audio::AudioSystem> audio_;
    std::unique_ptr<visual::GdpRenderer> renderer_;
    SDL_Window* window_{nullptr};
    SDL_GLContextState* glContext_{nullptr};
    bool sdlInitialized_{false};
    bool running_{false};
    bool restartRequested_{false};
    bool fatalError_{false};
    bool settingsLoaded_{false};
    bool settingsDirty_{false};
    bool speedrunRecordLoaded_{false};
    bool campaignCheckpointLoaded_{false};
    gameplay::RunRestartMode restartMode_{
        gameplay::RunRestartMode::NextSeed};
    std::uint64_t renderedFrames_{0};
    std::uint64_t fixedUpdates_{0};
    std::uint64_t enemyAnimationTicks_{0};
    double menuBackdropSeconds_{0.0};
    std::uint64_t audioEventCounter_{0};
    std::uint64_t uiAudioEventCounter_{0};
    std::uint64_t impactVisualCounter_{0};
    PerformanceMonitor performanceMonitor_{};
    FramePerformanceSample currentFramePerformance_{};
    bool performanceOverlayVisible_{false};
};

} // namespace gdp::game
