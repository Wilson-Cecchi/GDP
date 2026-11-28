#include "game/Application.hpp"
#include "game/Localization.hpp"
#include "game/visual/GdpRenderer.hpp"
#include "persistence/CampaignCheckpointStore.hpp"
#include "persistence/SettingsStore.hpp"
#include "persistence/SpeedrunLeaderboardStore.hpp"
#include "platform/SdlInput.hpp"
#include "gameplay/Props.hpp"
#include "gameplay/Combat.hpp"
#include "gameplay/Loot.hpp"
#include "gameplay/RoomTraversal.hpp"
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <tuple>
#include <vector>

namespace gdp::game {
struct ApplicationMenuTestAccess {
    static int stressVideoSettings() {
        ApplicationConfig config;
        config.worldSeed = 12345U;
        config.enableGamepad = false;
        config.benchmarkQuality = gameplay::GraphicsQuality::Ultra;
        Application app{config};
        if (!app.initialize()) return 1;
        (void)SDL_HideWindow(app.window_);
        app.runtimeSettings_.windowResolution = gameplay::WindowResolution::R1920x1080;
        app.runtimeSettings_.graphicsQuality = gameplay::GraphicsQuality::Custom;
        app.runtimeSettings_.customGraphics = gameplay::graphicsQualitySettings(
            gameplay::GraphicsQuality::Ultra);
        app.applyRuntimeSettings();
        if (!app.session_.selectRunMode(gameplay::RunMode::Campaign)
            || !app.initializeRun()) return 2;
        for (int scale = 100; scale <= 150; ++scale) {
            app.runtimeSettings_.customGraphics.renderScalePercent
                = static_cast<std::uint16_t>(scale);
            app.applyRuntimeSettings();
            app.render();
            if (app.fatalError_) {
                std::cerr << "Campaign render failed at scale " << scale << "%\n";
                return 3;
            }
        }
        app.runtimeSettings_.fullscreen = true;
        app.applyRuntimeSettings();
        app.render();
        if (app.fatalError_) return 4;
        app.runtimeSettings_.fullscreen = false;
        app.applyRuntimeSettings();
        app.render();
        if (app.fatalError_) return 5;
        gameplay::openSettingsMenu(app.settingsMenu_,
            gameplay::SettingsMenuOrigin::PauseMenu);
        SDL_Event pending{};
        while (SDL_PollEvent(&pending)) {}
        app.running_ = true;
        for (std::uint8_t section = 0U; section < 4U; ++section) {
            const std::uint8_t pageCount = section == 2U ? 3U : 1U;
            for (std::uint8_t page = 0U; page < pageCount; ++page) {
                openConfigurationSection(app.menuFlow_, section);
                if (section == 2U) openConfigurationControlPage(app.menuFlow_, page);
                const auto view = app.frontendMenuView();
                for (std::size_t row = 0U; row < view.rows.size(); ++row) {
                    if (!view.rows[row].setting || !view.rows[row].enabled) continue;
                    for (const auto key : {wkc::platform::Key::Left,
                             wkc::platform::Key::Right}) {
                        app.menuFlow_.selection = row;
                        app.input_ = wkc::platform::Input{};
                        app.input_.handleKey(key, true);
                        app.processEvents();
                        app.render();
                        if (app.fatalError_ || !app.running_) {
                            std::cerr << "Settings menu closed in section "
                                << static_cast<int>(section) << " page "
                                << static_cast<int>(page) << " row " << row << '\n';
                            return 6;
                        }
                    }
                }
            }
        }
        return 0;
    }
    static int captureCampaignAudit(const std::filesystem::path& directory,
        const wkc::core::Seed seed) {
        ApplicationConfig config;
        config.worldSeed = seed;
        config.enableGamepad = false;
        config.benchmarkQuality = gameplay::GraphicsQuality::High;
        Application app{config};
        if (!app.initialize()
            || !app.session_.selectRunMode(gameplay::RunMode::Campaign)
            || !app.initializeRun() || !app.world_ || !app.renderer_) return 1;
        std::filesystem::create_directories(directory);
        int width = 0;
        int height = 0;
        if (!SDL_GetWindowSizeInPixels(app.window_, &width, &height)
            || width <= 0 || height <= 0) return 1;
        bool valid = true;
        for (const world::RoomInstance& room : app.world_->rooms) {
            const auto connector = std::find_if(room.connectors.begin(),
                room.connectors.end(), [](const world::ConnectorInstance& item) {
                    return !item.sealed && item.edge.has_value();
                });
            if (connector == room.connectors.end()) { valid = false; break; }
            wkc::core::Vec3 position = connector->worldPosition
                - connector->worldNormal * 2.0F;
            const char* focusProp = std::getenv("GDP_CAMPAIGN_AUDIT_FOCUS_PROP");
            const entities::Entity* focusedEntity = nullptr;
            if (focusProp != nullptr) {
                const auto requestedType = std::string_view{focusProp}
                        == "monitor" ? entities::PropType::SecurityMonitor
                    : std::string_view{focusProp} == "plant"
                        ? entities::PropType::CafeteriaPlanter
                        : entities::PropType::Decoration;
                for (const entities::EntityId id : room.entities) {
                    const auto* prop = app.entities_.findData<entities::PropData>(id);
                    if (prop != nullptr && prop->type == requestedType) {
                        focusedEntity = app.entities_.find(id);
                        break;
                    }
                }
                if (focusedEntity != nullptr) {
                    wkc::core::Vec3 inward = room.transform.position
                        - focusedEntity->transform.position;
                    inward.y = 0.0F;
                    inward = wkc::core::normalized(inward);
                    position = focusedEntity->transform.position + inward * 2.8F;
                    position.y = room.worldBounds.minimum.y;
                }
            }
            if (std::getenv("GDP_CAMPAIGN_AUDIT_OFFICE_SIDE_VIEW")
                && room.moduleId >= 301U && room.moduleId <= 303U) {
                const wkc::core::Vec3 tangent{
                    connector->worldNormal.z, 0.0F, -connector->worldNormal.x};
                position = position + tangent * 2.0F;
            }
            const wkc::core::Vec3 direction = wkc::core::normalized(
                (focusedEntity != nullptr
                    ? focusedEntity->transform.position : room.transform.position)
                    - position);
            app.player_.spawn(position,
                std::atan2(direction.z, direction.x) * 57.295779513F);
            if (focusedEntity != nullptr) {
                const wkc::core::Vec3 aim = wkc::core::normalized(
                    focusedEntity->transform.position - app.player_.cameraPosition());
                app.player_.applyRecoil({0.0F,
                    std::asin(aim.y) * 57.295779513F});
            }
            auto* playerEntity = app.entities_.find(app.player_.entity());
            if (!playerEntity) { valid = false; break; }
            playerEntity->roomId = room.id;
            playerEntity->transform.position = position;
            if (focusedEntity != nullptr) {
                if (const char* state = std::getenv("GDP_CAMPAIGN_AUDIT_PROP_STATE")) {
                    const auto* data = app.entities_.findData<entities::PropData>(
                        focusedEntity->id);
                    if (data != nullptr
                        && std::string_view{state} == "damaged") {
                        (void)gameplay::damageProp(app.entities_,
                            focusedEntity->id, data->maximumHealth * 0.5F);
                    } else if (data != nullptr
                        && std::string_view{state} == "destroyed") {
                        (void)gameplay::damageProp(app.entities_,
                            focusedEntity->id, data->maximumHealth);
                    }
                }
            }
            app.baseCollisionWorld_ = gameplay::makeRoomNavigationCollision(
                *app.world_, room.id);
            app.collisionWorld_ = gameplay::collisionWorldWithProps(
                app.baseCollisionWorld_, app.entities_, room.id);
            app.render();
            app.render();
            glFinish();
            valid &= glGetError() == GL_NO_ERROR && !app.fatalError_;
            std::vector<std::uint8_t> pixels(
                static_cast<std::size_t>(width * height * 4));
            glReadBuffer(GL_FRONT);
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE,
                pixels.data());
            valid &= glGetError() == GL_NO_ERROR;
            const std::size_t stride = static_cast<std::size_t>(width * 4);
            std::vector<std::uint8_t> topDown(pixels.size());
            for (int row = 0; row < height; ++row) {
                std::copy_n(pixels.data()
                    + static_cast<std::size_t>(height - row - 1) * stride,
                    stride, topDown.data() + static_cast<std::size_t>(row) * stride);
            }
            const auto path = directory / (std::to_string(room.id)
                + "_module_" + std::to_string(room.moduleId) + ".bmp");
            SDL_Surface* surface = SDL_CreateSurfaceFrom(width, height,
                SDL_PIXELFORMAT_RGBA32, topDown.data(), width * 4);
            valid &= surface != nullptr
                && SDL_SaveBMP(surface, path.string().c_str());
            if (surface) SDL_DestroySurface(surface);
            std::cout << "CAMPAIGN_AUDIT seed=" << seed << " room=" << room.id
                << " module=" << room.moduleId << " role="
                << static_cast<int>(room.role) << " theme="
                << static_cast<int>(room.theme) << " file=" << path << '\n';
            if (!valid) break;
        }
        app.shutdown();
        return valid ? 0 : 1;
    }

    static int captureRoomScale(const std::filesystem::path& directory) {
        ApplicationConfig config;
        config.worldSeed = 12345U;
        config.enableGamepad = false;
        config.benchmarkQuality = gameplay::GraphicsQuality::Medium;
        Application app{config};
        if (!app.initialize() || !app.initializeRun() || !app.world_) return 1;
        const auto boss = std::find_if(app.world_->rooms.begin(), app.world_->rooms.end(),
            [](const world::RoomInstance& room) { return room.role == world::RoomRole::Boss; });
        const auto hall = std::find_if(app.world_->rooms.begin(), app.world_->rooms.end(),
            [](const world::RoomInstance& room) {
                return room.role == world::RoomRole::Normal
                    && room.sizeClass == world::RoomSizeClass::Large;
            });
        if (boss == app.world_->rooms.end() || hall == app.world_->rooms.end()) return 1;
        const auto entrance = std::find_if(boss->connectors.begin(), boss->connectors.end(),
            [](const world::ConnectorInstance& connector) {
                return connector.edge.has_value();
            });
        if (entrance == boss->connectors.end()) return 1;
        const char* requestedFrames = std::getenv("GDP_ROOM_CAPTURE_FRAMES");
        const int sampleFrames = requestedFrames
            ? std::clamp(std::atoi(requestedFrames), 1, 120) : 20;
        const wkc::core::Vec3 entrancePosition = entrance->worldPosition
            - entrance->worldNormal * 1.5F;
        const wkc::core::Vec3 flankPosition = boss->transform.position
            + wkc::core::rotateQuarterTurns({-10.5F, 0.0F, 3.0F}, boss->rotation);
        const wkc::core::Vec3 hallPosition = hall->transform.position
            + wkc::core::rotateQuarterTurns({0.0F, 0.0F, 6.0F}, hall->rotation);
        std::filesystem::create_directories(directory);
        bool savedAll = true;
        for (const auto quality : {gameplay::GraphicsQuality::Medium,
                 gameplay::GraphicsQuality::Potato}) {
            app.runtimeSettings_.graphicsQuality = quality;
            app.runtimeSettings_.fieldOfViewDegrees = 70U;
            app.applyRuntimeSettings();
            for (const auto& [label, room, position] : {
                     std::tuple{"boss_entrance", &*boss, entrancePosition},
                     std::tuple{"boss_flank", &*boss, flankPosition},
                     std::tuple{"normal_hall", &*hall, hallPosition}}) {
                const wkc::core::Vec3 direction = wkc::core::normalized(
                    room->transform.position - position);
                app.player_.spawn(position,
                    std::atan2(direction.z, direction.x) * 57.295779513F);
                auto* playerEntity = app.entities_.find(app.player_.entity());
                playerEntity->roomId = room->id;
                playerEntity->transform.position = position;
                double gpuTotal = 0.0;
                std::size_t gpuSamples = 0U;
                const auto frameStart = std::chrono::steady_clock::now();
                for (int frame = 0; frame < sampleFrames; ++frame) {
                    app.render();
                    const auto sample = app.renderer_->lastFrameStats();
                    if (sample.gpuTimingAvailable) {
                        gpuTotal += sample.gpuMilliseconds;
                        ++gpuSamples;
                    }
                }
                const double frameMilliseconds = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - frameStart).count()
                    / static_cast<double>(sampleFrames);
                glFinish();
                int width = 0;
                int height = 0;
                savedAll &= SDL_GetWindowSizeInPixels(app.window_, &width, &height)
                    && width > 0 && height > 0;
                if (!savedAll) break;
                std::vector<std::uint8_t> pixels(
                    static_cast<std::size_t>(width * height * 4));
                glReadBuffer(GL_FRONT);
                glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE,
                    pixels.data());
                savedAll &= glGetError() == GL_NO_ERROR;
                std::vector<std::uint8_t> topDown(pixels.size());
                const std::size_t stride = static_cast<std::size_t>(width * 4);
                for (int row = 0; row < height; ++row) {
                    std::copy_n(pixels.data()
                        + static_cast<std::size_t>(height - row - 1) * stride,
                        stride, topDown.data() + static_cast<std::size_t>(row) * stride);
                }
                const std::string profile = quality == gameplay::GraphicsQuality::Potato
                    ? "potato" : "medium";
                const auto path = directory / (profile + "_" + label + ".bmp");
                SDL_Surface* surface = SDL_CreateSurfaceFrom(width, height,
                    SDL_PIXELFORMAT_RGBA32, topDown.data(), width * 4);
                savedAll &= surface != nullptr
                    && SDL_SaveBMP(surface, path.string().c_str());
                if (surface) SDL_DestroySurface(surface);
                const auto stats = app.renderer_->lastFrameStats();
                std::cout << "ROOM_CAPTURE profile=" << profile << " view=" << label
                    << " seed=" << config.worldSeed << " room=" << room->moduleId
                    << " draws=" << stats.drawCalls << " triangles=" << stats.triangles
                    << " frame_ms=" << frameMilliseconds
                    << " gpu_ms=" << (gpuSamples
                        ? gpuTotal / static_cast<double>(gpuSamples) : 0.0)
                    << " gpu_samples=" << gpuSamples << " file=" << path << '\n';
            }
        }
        app.shutdown();
        return savedAll ? 0 : 1;
    }

    static int run(const std::filesystem::path& directory) {
        using wkc::platform::Key;
        using wkc::platform::MouseButton;
        using wkc::platform::GamepadButton;
        int failures = 0;
        auto expect = [&](bool condition, const char* message) {
            if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
        };
        ApplicationConfig config;
        config.worldSeed = 12345U;
        config.enableGamepad = false;
        Application app{config};
        expect(app.initialize(), "graphical application boots before a world exists");
        if (!app.window_) return 1;
        // The test injects synthetic input; a real fullscreen focus event from
        // the desktop would otherwise race the first gamepad navigation step.
        app.runtimeSettings_.fullscreen = false;
        app.applyRuntimeSettings();
        (void)SDL_SyncWindow(app.window_);
        SDL_Event startupEvent{};
        while (SDL_PollEvent(&startupEvent)) {}
        app.running_ = true;
        auto release = [&] { app.input_ = wkc::platform::Input{}; };
        auto key = [&](Key value) {
            release(); app.input_.handleKey(value, true); app.processEvents(); app.render();
        };
        auto pad = [&](GamepadButton value) {
            release(); app.input_.handleGamepadButton(value, true);
            app.processEvents(); app.render();
        };
        auto choose = [&](std::string_view label) {
            if (app.pauseMenu_.paused && !app.settingsMenu_.active) {
                if (label == "SETTINGS") app.pauseMenu_.selection = gameplay::PauseMenuOption::Settings;
                else if (label == "RESUME") app.pauseMenu_.selection = gameplay::PauseMenuOption::Resume;
                else { expect(false, "requested pause row exists"); return; }
                key(Key::Enter); return;
            }
            auto view = app.frontendMenuView();
            const auto translatedLabel = localize(app.runtimeSettings_.language, label);
            for (std::size_t i = 0; i < view.rows.size(); ++i) if (view.rows[i].text.starts_with(translatedLabel)) {
                app.menuFlow_.selection = i; key(Key::Enter); return;
            }
            expect(false, "requested row exists");
        };
        expect(app.mainMenu_.active && !app.world_, "menu defers world generation");
        const auto titleSeed = app.session_.state().currentSeed;
        const auto titleTicks = app.session_.state().elapsedRunTicks;
        for (unsigned tick = 0U; tick < 60U; ++tick) app.fixedUpdate(1.0 / 60.0);
        app.render();
        expect(app.menuBackdropSeconds_ > 0.99 && app.menuBackdropSeconds_ < 1.01,
            "title animates its independent presentation clock");
        expect(!app.world_ && app.entities_.query(entities::EntityKind::Enemy).empty()
            && app.session_.state().currentSeed == titleSeed
            && app.session_.state().elapsedRunTicks == titleTicks && app.fixedUpdates_ == 0U
            && !app.fatalError_, "animated title cannot advance the session or spawn gameplay entities");
        pad(GamepadButton::DpadDown);
        expect(app.menuFlow_.selection == 1U,
            "gamepad D-pad navigates the title menu");
        pad(GamepadButton::South);
        expect(app.menuFlow_.page == MenuPage::CampaignSlots,
            "gamepad south face button confirms a menu choice");
        pad(GamepadButton::East);
        expect(app.menuFlow_.page == MenuPage::Root,
            "gamepad east face button returns to the previous menu");
        choose("SEND FEEDBACK"); choose("BUG"); choose("WRITE MESSAGE");
        expect(app.menuFlow_.feedbackEditing, "feedback composer starts text input");
        SDL_Event textEvent{};
        textEvent.type = SDL_EVENT_TEXT_INPUT;
        textEvent.text.text = "Erro ao abrir porta";
        (void)SDL_PushEvent(&textEvent);
        release(); app.processEvents(); app.render();
        expect(app.menuFlow_.feedbackDraft == "Erro ao abrir porta",
            "SDL text input reaches the feedback draft");
        key(Key::Enter);
        const auto feedbackRows = app.frontendMenuView().rows;
        expect(!app.menuFlow_.feedbackEditing
            && feedbackRows[feedbackRows.size() - 2U].enabled,
            "feedback draft enables explicit send without sending automatically");
        key(Key::Escape); key(Key::Escape);
        expect(app.menuFlow_.page == MenuPage::Root && app.menuFlow_.feedbackDraft == "Erro ao abrir porta",
            "leaving feedback does not discard an unsent draft");
        choose("SETTINGS"); key(Key::Tab); key(Key::Tab);
        expect(app.menuFlow_.page == MenuPage::KeyboardControls,
            "Controls tab opens keyboard and mouse settings directly");
        const auto clickControlTab = [&](const std::size_t index) {
            int drawWidth = 0, drawHeight = 0, logicalWidth = 0,
                logicalHeight = 0;
            (void)SDL_GetWindowSizeInPixels(app.window_, &drawWidth, &drawHeight);
            (void)SDL_GetWindowSize(app.window_, &logicalWidth, &logicalHeight);
            const auto layout = visual::makeListMenuLayout(drawWidth, drawHeight,
                app.frontendMenuView().rows.size(), false, 100U,
                app.menuFlow_.selection, true, true);
            const auto tab = layout.controlTabs[index];
            SDL_Event pendingEvent{};
            while (SDL_PollEvent(&pendingEvent)) {}
            release();
            app.input_.handleMouseButton(MouseButton::Primary, true,
                {static_cast<float>(tab.x + tab.width / 2)
                        * static_cast<float>(logicalWidth)
                        / static_cast<float>(drawWidth),
                    static_cast<float>(drawHeight - tab.y - tab.height / 2)
                        * static_cast<float>(logicalHeight)
                        / static_cast<float>(drawHeight)});
            app.processEvents(); app.render();
        };
        clickControlTab(1U);
        expect(app.menuFlow_.page == MenuPage::GamepadControls,
            "controller sidebar hitbox opens the controller page");
        clickControlTab(0U);
        expect(app.menuFlow_.page == MenuPage::KeyboardControls,
            "keyboard sidebar hitbox returns to mouse settings");
        choose("REMAP"); choose("FORWARD");
        expect(app.menuFlow_.capture == gameplay::ControlAction::Forward, "binding begins capture without assigning activation Enter");
        key(Key::I);
        expect(app.runtimeSettings_.controls.values[0] == gameplay::bindingForName("I"), "captured key is persisted as Forward");
        choose("CROUCH"); key(Key::Escape);
        expect(!app.menuFlow_.capture && app.menuFlow_.page == MenuPage::Bindings, "Esc cancels capture without leaving page");
        key(Key::Escape); key(Key::PageDown);
        expect(app.menuFlow_.page == MenuPage::GamepadControls,
            "secondary navigation reaches controller settings");
        app.menuFlow_.selection = 0U; key(Key::Right);
        expect(app.runtimeSettings_.gamepadSouthpaw,
            "controller setting remaps movement to the right stick");
        key(Key::Left);
        expect(!app.runtimeSettings_.gamepadSouthpaw,
            "controller setting restores movement to the left stick");
        app.menuFlow_.selection = 1U; key(Key::Right);
        expect(app.runtimeSettings_.gamepadLookHorizontalPercent == 101U,
            "controller horizontal camera sensitivity adjusts in the menu");
        app.menuFlow_.selection = 7U; key(Key::Left);
        expect(!app.runtimeSettings_.gamepadVibration, "vibration can be disabled");
        key(Key::Right);
        expect(app.runtimeSettings_.gamepadVibration, "vibration can be enabled again");
        app.menuFlow_.selection = 8U; key(Key::Left);
        expect(app.runtimeSettings_.gamepadVibrationPercent == 49U,
            "controller vibration intensity adjusts in one-percent steps");
        choose("REMAP BUTTONS"); choose("FIRE");
        pad(GamepadButton::West);
        expect(app.runtimeSettings_.gamepadControls.values[static_cast<std::size_t>(gameplay::ControlAction::Fire)]
                == GamepadButton::West
            && app.runtimeSettings_.gamepadControls.values[static_cast<std::size_t>(gameplay::ControlAction::Reload)]
                == GamepadButton::RightTrigger,
            "controller capture swaps duplicate buttons without affecting keyboard bindings");
        expect(app.menuFlow_.notice.starts_with("BINDING SWAPPED:"),
            "binding conflict is disclosed after swapping controller actions");
        choose("JUMP"); pad(GamepadButton::Start);
        expect(!app.menuFlow_.capture && app.menuFlow_.page == MenuPage::GamepadBindings,
            "Options cancels gamepad capture without remapping pause");
        choose("RESET DEFAULTS");
        expect(app.runtimeSettings_.gamepadControls == gameplay::GamepadBindings{}
                && app.runtimeSettings_.controls.values[0] == gameplay::bindingForName("I"),
            "controller reset restores only controller bindings");
        choose("FIRE"); pad(GamepadButton::West);
        key(Key::Escape);
        key(Key::Tab); key(Key::Tab); key(Key::Tab);
        auto view = app.frontendMenuView();
        int width = 0, height = 0, ww = 0, wh = 0;
        (void)SDL_GetWindowSizeInPixels(app.window_, &width, &height);
        (void)SDL_GetWindowSize(app.window_, &ww, &wh);
        const auto layout = visual::makeListMenuLayout(width, height,
            view.rows.size(), false, 100U, app.menuFlow_.selection, false, true);
        auto click = [&](int x, int y) {
            SDL_Event pendingEvent{};
            while (SDL_PollEvent(&pendingEvent)) {}
            release(); const wkc::core::Vec2 pointer{static_cast<float>(x) * static_cast<float>(ww) / static_cast<float>(width),
                static_cast<float>(height - y) * static_cast<float>(wh) / static_cast<float>(height)};
            app.input_.handleMouseButton(MouseButton::Primary, true, pointer); app.processEvents(); app.render();
        };
        auto r = layout.rows[0];
        click(r.x + r.width - 30 * layout.scale, r.y + r.height / 2);
        expect(app.runtimeSettings_.masterVolumePercent == 99U, "mouse left arrow reduces existing configuration");
        click(r.x + r.width / 4, r.y + r.height / 2);
        expect(app.runtimeSettings_.masterVolumePercent == 99U, "mouse label does not change setting");
        click(r.x + r.width - 10 * layout.scale, r.y + r.height / 2);
        expect(app.runtimeSettings_.masterVolumePercent == 100U, "mouse right arrow increases existing configuration");
        key(Key::Escape);
        expect(!app.settingsMenu_.active && app.mainMenu_.active, "settings return to title");
        const auto root = visual::makeListMenuLayout(width, height, app.frontendMenuView().rows.size(), true);
        const auto settingsRow = root.rows[3];
        click(settingsRow.x + settingsRow.width + 1, settingsRow.y + settingsRow.height / 2);
        expect(app.menuFlow_.page == MenuPage::Root, "click outside compact title does not launch an option");
        click(settingsRow.x + settingsRow.width / 2, settingsRow.y + settingsRow.height / 2);
        expect(app.settingsMenu_.active && app.menuFlow_.page == MenuPage::Display,
            "compact title mouse target opens the displayed Settings row");
        const auto languageIndex = [&] {
            const auto display = app.frontendMenuView();
            for (std::size_t i = 0U; i < display.rows.size(); ++i)
                if (display.rows[i].setting == gameplay::SettingsMenuOption::Language)
                    return i;
            return display.rows.size();
        }();
        expect(languageIndex < app.frontendMenuView().rows.size(),
            "language selector remains available in Video");
        app.menuFlow_.selection = languageIndex; key(Key::Right);
        expect(app.runtimeSettings_.language == gameplay::Language::PortugueseBrazil
            && app.frontendMenuView().title == "TELA", "keyboard switches language instantly without closing settings");
        key(Key::Left);
        expect(app.runtimeSettings_.language == gameplay::Language::English, "keyboard can return to English");
        const auto languageLayout = visual::makeListMenuLayout(width, height,
            app.frontendMenuView().rows.size(), false, 100U, languageIndex,
            false, true);
        const auto languageRow = languageLayout.rows[languageIndex];
        click(languageRow.x + languageRow.width - 10 * languageLayout.scale, languageRow.y + languageRow.height / 2);
        expect(app.runtimeSettings_.language == gameplay::Language::PortugueseBrazil
            && !app.fatalError_, "mouse switches to Portuguese using the rendered language arrow");
        const auto menuTime = app.menuBackdropSeconds_;
        release(); app.fixedUpdate(1.0 / 60.0);
        expect(app.menuBackdropSeconds_ > menuTime && !app.world_,
            "settings from title retain the animated background without starting gameplay");
        key(Key::Escape);

        for (std::size_t slot = 0U; slot < 3U; ++slot) {
            choose("CAMPAIGN"); choose("SLOT " + std::to_string(slot + 1U)); choose("NEW GAME");
            choose(slot == 0U ? "EASY" : slot == 1U ? "NORMAL" : "HARD");
            expect(app.session_.state().mode == gameplay::RunMode::Campaign
                && app.session_.state().difficulty == static_cast<gameplay::Difficulty>(slot)
                && app.activeCampaignSlot_ == slot, "campaign launches selected slot and difficulty");
            expect(app.campaignSlots_[slot].checkpoint && app.campaignSlots_[slot].checkpoint->difficulty == static_cast<gameplay::Difficulty>(slot), "selected checkpoint saved to independent file");
            release(); app.input_.handleKey(Key::I, true); app.processEvents();
            expect(app.playerCommand_.moveForward == 1.0F, "custom Forward key drives live gameplay");
            release(); app.input_.handleKey(Key::W, true); app.processEvents();
            expect(app.playerCommand_.moveForward == 0.0F, "old W binding no longer moves player");
            release();
            app.input_.handleGamepadSticks({0.75F, -0.65F}, {});
            app.input_.handleGamepadButton(GamepadButton::West, true);
            app.processEvents();
            expect(app.playerCommand_.moveForward > 0.0F
                    && app.playerCommand_.moveRight > 0.0F
                    && app.fireHeld_,
                "analog movement and remapped controller fire drive live gameplay");
            app.runtimeSettings_.gamepadSouthpaw = true;
            release(); app.input_.handleGamepadSticks({}, {0.75F, -0.65F}); app.processEvents();
            expect(app.playerCommand_.moveForward > 0.0F && app.playerCommand_.moveRight > 0.0F,
                "Southpaw movement uses the right analog stick in live gameplay");
            release(); app.input_.handleGamepadSticks({0.75F, -0.65F}, {}); app.processEvents();
            expect(app.playerCommand_.moveForward == 0.0F && app.playerCommand_.moveRight == 0.0F,
                "Southpaw movement no longer reads the left analog stick");
            app.runtimeSettings_.gamepadSouthpaw = false;
            if (slot == 0U && app.world_) {
                const auto terminalEvent = std::find_if(app.roomEvents_.begin(),
                    app.roomEvents_.end(), [](const auto& runtime) {
                        return runtime.plan.role == world::RoomRole::Terminal;
                    });
                const auto* terminalEntity = app.entities_.find(app.terminalEntity_);
                expect(terminalEvent != app.roomEvents_.end()
                        && terminalEvent->plan.type == world::RoomEventType::TerminalAmbush
                        && terminalEntity != nullptr
                        && terminalEntity->roomId == terminalEvent->roomId
                        && terminalEvent->phase == gameplay::RoomEventPhase::Dormant
                        && terminalEvent->eventEnemies.size()
                            == terminalEvent->plan.spawns.size()
                        && terminalEvent->eventEnemies.size() == 2U
                        && terminalEvent->nextWave == terminalEvent->plan.waveCount
                        && std::all_of(terminalEvent->eventEnemies.begin(),
                            terminalEvent->eventEnemies.end(), [&app](const auto id) {
                                const auto* enemy = app.entities_.findData<entities::EnemyData>(id);
                                return enemy != nullptr && enemy->active;
                            }),
                    "dedicated Terminal room has both event enemies active before use");
                const auto arenaEvent = std::find_if(app.roomEvents_.begin(),
                    app.roomEvents_.end(), [](const auto& runtime) {
                        return runtime.plan.role == world::RoomRole::Arena;
                    });
                expect(arenaEvent != app.roomEvents_.end()
                        && arenaEvent->plan.type == world::RoomEventType::Lockdown
                        && !arenaEvent->eventEnemies.empty()
                        && arenaEvent->eventEnemies.size() == arenaEvent->plan.spawns.size()
                        && arenaEvent->nextWave == arenaEvent->plan.waveCount
                        && std::all_of(arenaEvent->eventEnemies.begin(),
                            arenaEvent->eventEnemies.end(), [&app](const auto id) {
                                const auto* enemy = app.entities_.findData<entities::EnemyData>(id);
                                return enemy != nullptr && enemy->active;
                            }),
                    "Arena event enemies are active when the floor starts");
                const auto start = std::find_if(app.world_->rooms.begin(), app.world_->rooms.end(),
                    [](const world::RoomInstance& room) { return room.role == world::RoomRole::Start; });
                if (start != app.world_->rooms.end()) {
                    expect(std::none_of(start->entities.begin(), start->entities.end(),
                            [&app](const auto id) {
                                return app.entities_.findData<entities::EnemyData>(id) != nullptr;
                            }) && std::find(start->entities.begin(), start->entities.end(),
                                app.terminalEntity_) == start->entities.end(),
                        "spawn room has no enemies or mission terminal");
                    const auto connector = std::find_if(start->connectors.begin(), start->connectors.end(),
                        [](const world::ConnectorInstance& candidate) {
                            return !candidate.sealed && candidate.edge.has_value();
                        });
                    if (connector != start->connectors.end()) {
                        const auto position = connector->worldPosition
                            - connector->worldNormal * 0.8F;
                        const float yaw = std::atan2(connector->worldNormal.z,
                            connector->worldNormal.x) * 57.295779513F;
                        app.player_.spawn(position, yaw);
                        auto* playerEntity = app.entities_.find(app.player_.entity());
                        playerEntity->roomId = start->id;
                        playerEntity->transform.position = position;
                        const auto transition = gameplay::findRoomTransition(
                            *app.world_, start->id, position,
                            app.player_.planarForwardDirection());
                        expect(transition.has_value(), "start door has a reachable neighboring room");
                        if (transition) {
                            app.player_.applyDamage(86.0F);
                            app.fireHeld_ = false;
                            app.firePending_ = false;
                            app.playerCommand_ = {.interact = true};
                            release(); app.fixedUpdate(1.0 / 60.0);
                            const auto grace = app.roomEntryGraceRemaining_.find(
                                transition->destinationRoom);
                            expect(grace != app.roomEntryGraceRemaining_.end()
                                    && grace->second >= 1.24F
                                    && app.player_.state().alive
                                    && app.player_.state().health == 14.0F,
                                "opening an undiscovered room grants reaction time even at 14 HP");
                            app.roomEntryGraceRemaining_[transition->destinationRoom] = 0.01F;
                            app.playerCommand_ = {}; app.fixedUpdate(0.02);
                            expect(!app.roomEntryGraceRemaining_.contains(
                                    transition->destinationRoom),
                                "entry grace ends instead of suppressing enemies indefinitely");
                        }
                    }
                }
            }
            key(Key::Escape); choose("SETTINGS"); key(Key::Escape);
            const auto pausedTime = app.menuBackdropSeconds_;
            release(); app.fixedUpdate(1.0 / 60.0);
            expect(app.menuBackdropSeconds_ == pausedTime, "pause freezes the demonstration clock as well as gameplay");
            expect(app.pauseMenu_.paused && !app.settingsMenu_.active && app.activeCampaignSlot_ == slot,
                "pause settings return preserves active campaign slot");
            app.pauseMenu_.selection = gameplay::PauseMenuOption::RestartRun;
            key(Key::Enter);
            expect(app.exitConfirmation_.active
                    && app.pauseConfirmationCommand_ == gameplay::PauseMenuCommand::RestartRun
                    && app.pauseMenu_.paused && app.running_,
                "Restart Run first opens a safe confirmation without discarding gameplay");
            key(Key::Escape);
            expect(!app.exitConfirmation_.active && app.pauseMenu_.paused
                    && app.pauseConfirmationCommand_ == gameplay::PauseMenuCommand::None,
                "canceling Restart Run returns to the paused game");
            app.pauseMenu_.selection = gameplay::PauseMenuOption::MainMenu;
            key(Key::Enter);
            expect(app.exitConfirmation_.active
                    && app.pauseConfirmationCommand_ == gameplay::PauseMenuCommand::MainMenu
                    && app.running_,
                "Return to Main Menu also waits for confirmation");
            key(Key::Escape);
            expect(!app.exitConfirmation_.active && app.pauseMenu_.paused,
                "canceling Main Menu preserves the campaign");
            expect(app.saveCurrentCampaignCheckpoint(), "settings cannot redirect subsequent checkpoint to another slot");
            if (slot == 0U) {
                app.pauseMenu_.selection = gameplay::PauseMenuOption::MainMenu;
                key(Key::Enter);
                app.exitConfirmation_.selection = gameplay::ExitConfirmationOption::ExitGame;
                key(Key::Enter);
                expect(app.mainMenu_.active && !app.pauseMenu_.paused
                        && !app.exitConfirmation_.active,
                    "confirmed pause action returns to the original main menu");
            } else {
                expect(app.returnToMainMenu(),
                    "campaign returns to title without deleting checkpoint");
            }
        }
        choose("CAMPAIGN"); choose("SLOT 3"); choose("NEW GAME"); choose("EASY");
        expect(app.menuFlow_.page == MenuPage::Overwrite && app.menuFlow_.selection == 0U, "occupied slot requires safe overwrite confirmation");
        key(Key::Escape); choose("CONTINUE");
        expect(app.session_.state().difficulty == gameplay::Difficulty::Hard && app.activeCampaignSlot_ == 2U, "cancelled overwrite preserves Hard save and continue restores it");

        // Exercise real interaction/update/render rather than calling the session
        // victory method directly. The original slot remains isolated.
        const auto testExit = [&](const bool finalFloor) {
            const auto* terminal = app.entities_.find(app.exitTerminalEntity_);
            expect(terminal != nullptr, "campaign populates one Boss exit terminal");
            if (!terminal) return;
            const auto bossRoom = std::find_if(app.world_->rooms.begin(), app.world_->rooms.end(),
                [terminal](const auto& room) { return room.id == terminal->roomId; });
            expect(bossRoom != app.world_->rooms.end(), "exit console belongs to Boss room");
            if (bossRoom == app.world_->rooms.end()) return;
            const auto position = bossRoom->transform.position
                + wkc::core::rotateQuarterTurns({0.0F, 0.0F, 1.0F}, bossRoom->rotation);
            const auto direction = wkc::core::rotateQuarterTurns({0.0F, 0.0F, 1.0F}, bossRoom->rotation);
            constexpr float radiansToDegrees = 57.295779513F;
            app.player_.spawn(position, std::atan2(direction.z, direction.x) * radiansToDegrees);
            auto* playerEntity = app.entities_.find(app.player_.entity());
            playerEntity->roomId = bossRoom->id;
            playerEntity->transform.position = position;
            app.baseCollisionWorld_ = gameplay::makeRoomNavigationCollision(*app.world_, bossRoom->id);
            app.collisionWorld_ = gameplay::collisionWorldWithProps(app.baseCollisionWorld_, app.entities_, bossRoom->id);
            expect(app.isCampaignExitTargeted(), "rotated console is accessible at its visible surface");
            app.playerCommand_ = {.interact = true}; release(); app.fixedUpdate(1.0 / 60.0);
            expect(!app.session_.state().campaignExitReady && !app.restartRequested_
                && app.session_.state().phase == gameplay::SessionPhase::Playing,
                "terminal interaction before Boss death neither advances nor queues exit");
            if (finalFloor) {
                std::size_t aides = 0U;
                for (const auto id : app.entities_.query(entities::EntityKind::Enemy)) {
                    auto* enemy = app.entities_.findData<entities::EnemyData>(id);
                    if (enemy->originRoomId != bossRoom->id) continue;
                    if (enemy->archetype == entities::EnemyArchetype::IndustrialRobot) {
                        enemy->health = 0.0F;
                        enemy->behavior = entities::EnemyBehaviorState::Dead;
                    } else {
                        ++aides;
                    }
                }
                app.playerCommand_ = {}; app.fixedUpdate(1.0 / 60.0);
                expect(aides == 4U && !app.session_.state().campaignExitReady
                        && app.session_.state().phase == gameplay::SessionPhase::Playing,
                    "final-floor Boss helpers keep the exit locked after robot death");
            }
            for (const auto id : app.entities_.query(entities::EntityKind::Enemy)) {
                auto* enemy = app.entities_.findData<entities::EnemyData>(id);
                enemy->health = 0.0F; enemy->behavior = entities::EnemyBehaviorState::Dead;
            }
            app.playerCommand_ = {}; app.fixedUpdate(1.0 / 60.0); app.render();
            expect(!app.session_.state().campaignExitReady && !app.restartRequested_
                && !app.resultMenu_.active && app.session_.state().phase == gameplay::SessionPhase::Playing,
                "Boss death alone does not bypass the current floor mission");
            app.playerCommand_ = {.interact = true}; app.fixedUpdate(1.0 / 60.0);
            expect(!app.restartRequested_ && app.session_.state().phase == gameplay::SessionPhase::Playing,
                "real terminal interaction remains blocked while the mission is incomplete");
            if (app.campaignMission_.kind == gameplay::CampaignMissionKind::SecureTerminal) {
                expect(!gameplay::advanceCampaignMission(app.campaignMission_,
                        app.campaignMission_.targetRoomId, {.terminalActivated = true}),
                    "terminal mission activation alone does not release the Boss exit");
            }
            if (app.campaignMission_.kind == gameplay::CampaignMissionKind::RecoverAndSecure) {
                expect(!gameplay::advanceCampaignMission(app.campaignMission_,
                            app.campaignMission_.targetRoomId, {.keysCollected = 1U})
                        && gameplay::advanceCampaignMission(app.campaignMission_,
                            app.campaignMission_.secondaryRoomId, {.arenaCleared = true}),
                    "fixture completes both route objectives before releasing Boss exit");
            } else {
                expect(gameplay::advanceCampaignMission(app.campaignMission_,
                        app.campaignMission_.targetRoomId, {
                            .keysCollected = app.campaignMission_.kind
                                == gameplay::CampaignMissionKind::RecoverKey ? 1U : 0U,
                            .arenaCleared = app.campaignMission_.kind
                                == gameplay::CampaignMissionKind::SecureArena,
                            .terminalAmbushCleared = app.campaignMission_.kind
                                == gameplay::CampaignMissionKind::SecureTerminal,
                        }),
                    "fixture completes the seeded mission at its assigned room");
            }
            app.playerCommand_ = {}; app.fixedUpdate(1.0 / 60.0); app.render();
            expect(app.session_.state().campaignExitReady && !app.restartRequested_,
                "mission completion after Boss death unlocks the return trip to the console");
            expect(app.saveCurrentCampaignCheckpoint(), "unlocked exit keeps the recoverable floor-entry save");
            const auto storedBefore = app.campaignSlots_[app.activeCampaignSlot_].checkpoint;
            expect(storedBefore.has_value(), "campaign checkpoint survives Boss death until terminal use");
            const auto blocker = app.entities_.createProp({
                .transform = {.position = position + direction * 0.4F, .scale = {0.5F, 2.0F, 0.5F}},
                .roomId = bossRoom->id, .type = entities::PropType::Barricade,
                .solid = true, .health = 60.0F, .maximumHealth = 60.0F});
            app.collisionWorld_ = gameplay::collisionWorldWithProps(app.baseCollisionWorld_, app.entities_, bossRoom->id);
            expect(!app.isCampaignExitTargeted(), "solid cover blocks exit activation through objects");
            (void)app.entities_.destroy(blocker); (void)app.entities_.flushDestroyed();
            app.player_.spawn(position - direction * 4.0F, std::atan2(direction.z, direction.x) * radiansToDegrees);
            expect(!app.isCampaignExitTargeted(), "exit cannot be activated remotely");
            app.player_.spawn(position, std::atan2(direction.z, direction.x) * radiansToDegrees);
            app.player_.applyDamage(17.0F);
            const auto carryover = gameplay::captureCampaignCarryover(app.player_, app.weapon_, app.progression_);
            app.playerCommand_ = {.interact = true}; app.fixedUpdate(1.0 / 60.0); app.render();
            expect(app.session_.state().phase == gameplay::SessionPhase::Victory && !app.fatalError_,
                "validated terminal use completes the floor");
            if (finalFloor) {
                expect(app.resultMenu_.active && !app.restartRequested_
                    && !app.campaignSlots_[app.activeCampaignSlot_].checkpoint,
                    "final terminal displays campaign victory and clears only its slot");
            } else {
                expect(app.restartRequested_ && !app.resultMenu_.active
                    && app.restartMode_ == gameplay::RunRestartMode::NextCampaignFloor
                    && app.campaignCarryover_ == carryover,
                    "intermediate terminal requests next floor with exact resources, without results menu");
                const auto restartMode = app.restartMode_;
                SDL_Window* const existingWindow = app.window_;
                SDL_GLContext const existingContext = app.glContext_;
                app.shutdown(true);
                expect(app.window_ == existingWindow
                    && app.glContext_ == existingContext
                    && SDL_GL_GetCurrentContext() == existingContext,
                    "floor transition keeps the same SDL window and active GL context");
                const auto nextSeed = app.session_.restart(restartMode);
                expect(nextSeed.has_value(), "terminal advances deterministic floor sequence");
                if (nextSeed) app.config_.worldSeed = *nextSeed;
                app.applyRuntimeSettings();
                app.restartRequested_ = false; app.running_ = true;
                expect(app.reinitializeRendererForNextRun() && app.initializeRun(),
                    "next floor loads on the existing window without retaining GPU room resources");
                expect(app.window_ == existingWindow
                    && app.glContext_ == existingContext
                    && SDL_GL_GetCurrentContext() == existingContext,
                    "the next campaign floor still uses the same window and GL context");
                expect(app.session_.state().campaignFloor == 2U && !app.session_.state().campaignExitReady
                    && gameplay::captureCampaignCarryover(app.player_, app.weapon_, app.progression_) == carryover
                    && app.campaignSlots_[app.activeCampaignSlot_].checkpoint->floor == 2U,
                    "next floor relocks its console, restores resources and persists floor two");
            }
        };
        testExit(false);
        (void)app.returnToMainMenu(); choose("CAMPAIGN"); choose("SLOT 3"); choose("CONTINUE");
        // Keep the fixture's existing seed/checkpoint format and move only its floor.
        app.shutdown();
        app.session_ = gameplay::SessionSystem{12345U};
        app.config_.worldSeed = 12345U;
        expect(app.session_.restoreCampaignCheckpoint(12345U, 12345U, 0U, 0U,
            gameplay::campaignFloorCount, gameplay::Difficulty::Hard), "final-floor fixture restores a valid campaign session");
        expect(app.initialize() && app.initializeRun(), "final campaign floor initializes normally");
        app.running_ = true;
        testExit(true);
        // Recreate the cleared fixture slot for the original persistence checks below.
        (void)app.returnToMainMenu(); choose("CAMPAIGN"); choose("SLOT 3"); choose("NEW GAME"); choose("HARD");
        (void)app.returnToMainMenu(); choose("SPEEDRUN"); choose("START RUN");
        expect(app.session_.state().mode == gameplay::RunMode::Speedrun && app.session_.state().difficulty == gameplay::Difficulty::Hard && app.runDifficulty_ == 1.25F,
            "Speedrun generates and populates world at Hard");
        for (unsigned tick = 0U; tick < 120U; ++tick) app.session_.advanceRunTimer();
        (void)app.session_.update(true, world::RoomRole::Boss, true, true);
        for (const auto id : app.entities_.query(entities::EntityKind::Enemy)) {
            auto* enemy = app.entities_.findData<entities::EnemyData>(id);
            enemy->health = 0.0F; enemy->behavior = entities::EnemyBehaviorState::Dead;
        }
        release(); app.fixedUpdate(1.0 / 60.0);
        expect(app.session_.state().phase == gameplay::SessionPhase::Victory && app.speedrunLeaderboard_.size() == 1U,
            "Speedrun victory enters persistent leaderboard");
        (void)app.returnToMainMenu(); choose("TEST MODE");
        expect(app.session_.state().mode == gameplay::RunMode::TestMode && app.world_ && app.world_->rooms.size() == 1U
            && app.entities_.query(entities::EntityKind::Enemy).size() == 5U, "Test Mode creates dedicated arena with all enemy types");
        expect(app.weapon_.ownsWeapon(gameplay::WeaponArchetype::Carbine), "arena starts with firearms and knife available");
        expect(app.equipSequenceRemaining_ > 0.0F
                && !app.equipOutgoingVisible_
                && app.presentedWeapon_ == gameplay::WeaponArchetype::Carbine,
            "arena starts by drawing its Carbine from the primary mount");
        auto finishEquip = [&] {
            release();
            for (unsigned tick = 0U;
                 tick < 90U && app.equipSequenceRemaining_ > 0.0F; ++tick)
                app.fixedUpdate(1.0 / 60.0);
            expect(app.equipSequenceRemaining_ == 0.0F,
                "equipment presentation finishes in bounded time");
        };
        finishEquip();
        key(Key::Digit2); release(); app.fixedUpdate(1.0 / 60.0);
        expect(app.weapon_.definition().archetype == gameplay::WeaponArchetype::Pistol
                && app.equipOutgoingWeapon_ == gameplay::WeaponArchetype::Carbine
                && app.equipOutgoingVisible_,
            "switching to pistol first stows the owned primary");
        const auto pistolAmmoDuringDraw = app.weapon_.magazineAmmo();
        app.firePending_ = true; release(); app.fixedUpdate(1.0 / 60.0);
        expect(app.weapon_.magazineAmmo() == pistolAmmoDuringDraw
                && app.equipSequenceRemaining_ > 0.0F,
            "trigger during pistol draw cannot fire before the grip is ready");
        finishEquip();
        app.grenadeSelected_ = true;
        release(); app.fixedUpdate(1.0 / 60.0);
        expect(app.equipOutgoingWeapon_ == gameplay::WeaponArchetype::Pistol
                && app.presentedGrenade_ && app.equipOutgoingVisible_,
            "grenade selection first moves the pistol to the right hip");
        app.firePending_ = true; release(); app.fixedUpdate(1.0 / 60.0);
        expect(!app.grenadeCook_.active(),
            "grenade pin stays in place while the grenade is being drawn");
        app.grenadeSelected_ = false;
        release(); app.fixedUpdate(1.0 / 60.0);
        finishEquip();
        unsigned practiceTargets = 0U;
        entities::EntityId nearPracticeTarget{};
        for (const auto id : app.entities_.query(entities::EntityKind::Prop)) {
            const auto* prop = app.entities_.findData<entities::PropData>(id);
            const auto* entity = app.entities_.find(id);
            if (prop && entity && prop->type == entities::PropType::Canister
                && prop->maximumHealth == 1'000'000.0F) {
                ++practiceTargets;
                expect(entity->transform.position.x == 14.5F && prop->solid,
                    "durable practice target stays against the arena side wall");
                if (entity->transform.position.z == 1.0F) nearPracticeTarget = id;
            }
        }
        expect(practiceTargets == 3U,
            "Test Mode provides three reusable targets at different distances");
        if (const auto* target = app.entities_.find(nearPracticeTarget)) {
            const auto origin = app.player_.cameraPosition();
            const auto direction = wkc::core::normalized(
                target->transform.position + wkc::core::Vec3{0.0F, 0.9F, 0.0F} - origin);
            app.weapon_.fixedUpdate(1.0F);
            const auto shot = gameplay::fireHitscan(app.weapon_, origin, direction,
                1U, app.collisionWorld_, app.entities_);
            expect(shot.hit && shot.hit->target == nearPracticeTarget
                && shot.impact && shot.impact->material == gameplay::ImpactMaterial::Metal,
                "near practice plate is reachable and reports a metal impact");
        } else {
            expect(false, "near practice plate exists for the aiming fixture");
        }
        app.player_.applyDamage(15.0F);
        expect(app.player_.relocate({0.0F, 0.0F, 6.0F}, 90.0F),
            "practice fixture faces the supply terminal");
        app.playerCommand_ = {};
        app.playerCommand_.interact = true;
        release(); app.fixedUpdate(1.0 / 60.0); app.render();
        expect(app.weapon_.magazineAmmo() == app.weapon_.definition().magazineSize
            && app.weapon_.reserveAmmo() == app.weapon_.definition().reserveMaximum
            && app.player_.state().health == app.player_.state().maximumHealth
            && app.player_.state().armor == app.player_.state().maximumArmor
            && !app.fatalError_,
            "Test Mode terminal replenishes ammo and survival resources on interaction");
        expect(localize(gameplay::Language::PortugueseBrazil, "RESTOCK")
                == "REABASTECER",
            "practice terminal prompt has a Portuguese translation");
        for (const auto type : {gameplay::WeaponArchetype::Sniper, gameplay::WeaponArchetype::Shotgun, gameplay::WeaponArchetype::SubmachineGun}) {
            const auto items = app.entities_.query(entities::EntityKind::Item);
            const auto item = std::find_if(items.begin(), items.end(), [&](const auto id) {
                return app.entities_.findData<entities::ItemData>(id)->spawnedWeaponArchetype
                    == static_cast<std::uint32_t>(type);
            });
            expect(item != items.end(), "arena exposes a pickup for each new primary");
            if (item == items.end()) continue;
            app.weapon_ = gameplay::Weapon{};
            const auto* pickup = app.entities_.find(*item);
            app.player_.spawn(pickup->transform.position);
            const auto collected = gameplay::collectNearbyLoot(app.entities_, app.player_, app.weapon_, 1U);
            expect(collected.weaponsEquipped == 1U && app.weapon_.archetypeForSlot(1U) == type,
                "arena pickup equips new primary beside pistol");
            app.weapon_.fixedUpdate(1.0F);
            key(Key::Digit3); release(); app.fixedUpdate(1.0 / 60.0);
            key(Key::Digit1); release(); app.fixedUpdate(1.0 / 60.0); app.render();
            expect(app.weapon_.definition().archetype == type && !app.fatalError_,
                "live primary key and rendering support each new firearm after selecting Knife");
            finishEquip();
            // Live reload state feeds the new hands, without a second visual clock.
            app.weapon_.fixedUpdate(1.0F);
            expect(app.weapon_.tryFire()==gameplay::FireReadiness::Fired, "primary can fire before hands reload fixture");
            app.reloadPending_=true; release(); app.fixedUpdate(1.0/60.0); app.render();
            expect(app.weapon_.reloading() && !app.fatalError_,
                "live application renders hands while the authoritative weapon is reloading");
            const float progressBeforePause=app.weapon_.reloadProgress();
            const auto magsBeforePause=app.weapon_.reserveAmmo();
            app.setPaused(true); app.fixedUpdate(.20); app.render();
            expect(app.weapon_.reloadProgress()==progressBeforePause
                && app.weapon_.reserveAmmo()==magsBeforePause && !app.fatalError_,
                "pause/render cannot advance a hand reload or spend ammunition");
            app.setPaused(false);
            release();
            for(unsigned int tick=0;tick<160U;++tick) app.fixedUpdate(1.0/60.0);
            app.render();
            expect(!app.weapon_.reloading() && !app.fatalError_,
                "completed magazine or per-shell reload returns the live hands to rest");
            if (type == gameplay::WeaponArchetype::Sniper) {
                // Isolate presentation transitions from combat and physical input.
                for (const auto id : app.entities_.query(entities::EntityKind::Enemy)) {
                    auto* enemy = app.entities_.findData<entities::EnemyData>(id);
                    enemy->health = 0.0F;
                    enemy->behavior = entities::EnemyBehaviorState::Dead;
                }
                app.weapon_.fixedUpdate(1.0F);
                app.weaponEquipRemaining_ = 0.0F;
                release(); app.input_.handleMouseButton(MouseButton::Secondary, true, {});
                for (int tick = 0; tick < 22; ++tick) app.fixedUpdate(1.0 / 60.0);
                expect(app.aimBlend_ > 0.999F, "Mouse2 fully aims the live sniper");
                app.render();
                release(); app.fixedUpdate(0.175);
                expect(std::abs(app.aimBlend_ - 0.5F) < 0.001F,
                    "Mouse2 release preserves the existing smooth zoom-out");
                const auto aimIndex = static_cast<std::size_t>(gameplay::ControlAction::Aim);
                const auto originalAim = app.runtimeSettings_.controls.values[aimIndex];
                app.runtimeSettings_.controls.values[aimIndex] = gameplay::bindingForName("T").value();
                release(); app.input_.handleKey(Key::T, true); app.fixedUpdate(0.175);
                expect(app.aimBlend_ > 0.999F, "aim uses remapped action, not hard-coded Mouse2");
                app.runtimeSettings_.controls.values[aimIndex] = originalAim;
                release(); app.input_.handleMouseButton(MouseButton::Secondary, true, {});
                app.reloadPending_ = true; app.fixedUpdate(1.0 / 60.0);
                expect(!app.weapon_.reloading() && app.aimBlend_ > 0.999F,
                    "rejected reload with a full magazine does not blink the scope");
                (void)app.weapon_.tryFire();
                app.reloadPending_ = true; app.fixedUpdate(1.0 / 60.0);
                expect(app.weapon_.reloading() && app.aimBlend_ == 0.0F,
                    "starting reload clears scope immediately");
                app.weapon_.fixedUpdate(3.0F);
                app.aimBlend_ = 1.0F;
                app.setPaused(true);
                expect(app.aimBlend_ == 0.0F, "opening pause clears sniper zoom");
                app.setPaused(false);
                app.aimBlend_ = 1.0F;
                app.weaponSwitchPending_ = gameplay::WeaponArchetype::Pistol;
                release(); app.fixedUpdate(1.0 / 60.0);
                expect(app.aimBlend_ == 0.0F
                    && app.weapon_.definition().archetype == gameplay::WeaponArchetype::Pistol,
                    "switching away cannot carry scope to the pistol");
                (void)app.weapon_.switchTo(type); app.weapon_.fixedUpdate(1.0F);
                release(); app.fixedUpdate(1.0 / 60.0);
                finishEquip();
                app.aimBlend_ = 1.0F; app.dropPending_ = true;
                app.fixedUpdate(1.0 / 60.0);
                expect(app.aimBlend_ == 0.0F && !app.weapon_.ownsWeapon(type),
                    "dropping sniper removes its optical state");
            }
        }
        release(); app.fixedUpdate(1.0 / 60.0); app.render();
        expect(!app.fatalError_, "arena supports simulation and rendering");
        // Isolate actual locomotion in an unobstructed part of the test arena.
        app.player_.spawn({0,0,3}); app.playerBodyMotion_ = {};
        release(); app.input_.handleKey(Key::I,true);
        app.processEvents();
        const auto bodyStart = app.player_.state().position;
        for (int tick = 0; tick < 8; ++tick) app.fixedUpdate(1.0/60.0);
        expect(app.player_.state().position != bodyStart && app.playerBodyMotion_.phaseRadians > 0,
            "live application advances body gait after actual collision-resolved movement");
        const auto bodyMoving = app.playerBodyMotion_;
        app.setPaused(true);
        app.fixedUpdate(1.0/60.0); app.render();
        expect(app.playerBodyMotion_ == bodyMoving,"pause/render sampling freeze the body pose");
        app.setPaused(false); release();
        app.processEvents();
        for (int tick = 0; tick < 40; ++tick) app.fixedUpdate(1.0/60.0);
        expect(app.playerBodyMotion_.weight == 0,"stopping in live game blends legs to rest");
        (void)app.returnToMainMenu();
        expect(app.playerBodyMotion_ == visual::PlayerBodyMotion{},"return/restart clears lower-body pose history");
        const auto pref = directory / "WKC" / "GDP";
        for (unsigned slot = 1U; slot <= 3U; ++slot) {
            auto cp = persistence::loadCampaignCheckpoint(pref / ("campaign_slot_" + std::to_string(slot) + ".toml"));
            expect(cp.checkpoint.has_value(), "independent slot remains valid after all modes");
        }
        const auto slotOne = pref / "campaign_slot_1.toml";
        const auto slotTwo = pref / "campaign_slot_2.toml";
        const auto slotThree = pref / "campaign_slot_3.toml";
        const auto firstSave = persistence::loadCampaignCheckpoint(slotOne).checkpoint;
        const auto secondSave = persistence::loadCampaignCheckpoint(slotTwo).checkpoint;
        const auto thirdSave = persistence::loadCampaignCheckpoint(slotThree).checkpoint;
        key(Key::F8);
        expect(app.weaponDemo_ && app.session_.state().mode == gameplay::RunMode::TestMode
                && app.world_ && app.world_->rooms.size() == 1U && !app.fatalError_,
            "F8 launches the isolated weapon demonstration");
        const auto selectDemoWeapon = [&](const Key control) {
            key(control);
            release();
            app.fixedUpdate(1.0 / 60.0);
        };
        using gameplay::WeaponArchetype;
        for (const auto& [control, role] : std::array{
                 std::pair{Key::Digit5, WeaponArchetype::Sniper},
                 std::pair{Key::Digit6, WeaponArchetype::Shotgun},
                 std::pair{Key::Digit7, WeaponArchetype::SubmachineGun},
                 std::pair{Key::Digit1, WeaponArchetype::Carbine},
                 std::pair{Key::Digit2, WeaponArchetype::Pistol},
                 std::pair{Key::Digit3, WeaponArchetype::Knife},
             }) {
            selectDemoWeapon(control);
            expect(app.weapon_.definition().archetype == role && !app.grenadeSelected_,
                "the demo number key equips the requested weapon");
        }
        while (app.player_.useGrenade()) {}
        selectDemoWeapon(Key::Digit4);
        expect(app.grenadeSelected_ && app.player_.state().grenades > 0U,
            "the demo grenade key equips and replenishes grenades");
        expect(app.returnToMainMenu() && !app.weaponDemo_
                && persistence::loadCampaignCheckpoint(slotOne).checkpoint == firstSave
                && persistence::loadCampaignCheckpoint(slotTwo).checkpoint == secondSave
                && persistence::loadCampaignCheckpoint(slotThree).checkpoint == thirdSave,
            "the demo leaves every Campaign save intact");

        choose("CAMPAIGN"); choose("SLOT 2"); choose("DELETE SAVE");
        key(Key::Enter);
        expect(app.menuFlow_.page == MenuPage::CampaignSlot
                && persistence::loadCampaignCheckpoint(slotTwo).checkpoint == secondSave,
            "the default confirmation choice keeps the existing save");
        const auto temporarySlot = pref / "campaign_slot_2.toml.tmp";
        std::filesystem::create_directory(temporarySlot);
        std::ofstream(temporarySlot / "blocked") << "occupied";
        choose("DELETE SAVE"); choose("DELETE SAVE");
        expect(app.menuFlow_.notice == "COULD NOT DELETE SAVE"
                && app.campaignSlots_[1].checkpoint == secondSave
                && persistence::loadCampaignCheckpoint(slotTwo).checkpoint == secondSave,
            "a failed deletion preserves the selected save on disk and in the menu");
        std::filesystem::remove_all(temporarySlot);
        choose("DELETE SAVE"); choose("DELETE SAVE");
        expect(!app.campaignSlots_[1].occupied && !std::filesystem::exists(slotTwo)
                && persistence::loadCampaignCheckpoint(slotOne).checkpoint == firstSave
                && persistence::loadCampaignCheckpoint(slotThree).checkpoint == thirdSave,
            "confirmation deletes only the selected Campaign save");
        app.shutdown();
        config.worldSeed = 999U;
        Application reopened{config};
        expect(reopened.initialize(), "second process session boots");
        expect(reopened.runtimeSettings_.language == gameplay::Language::PortugueseBrazil
            && reopened.frontendMenuView().rows[0].text == "MODO DE TESTE", "selected language persists into a subsequent launch");
        expect(reopened.campaignSlots_[2].checkpoint && reopened.campaignSlots_[2].checkpoint->difficulty == gameplay::Difficulty::Hard,
            "slots reload on subsequent launch");
        expect(reopened.runtimeSettings_.controls.values[0] == gameplay::bindingForName("I"), "remapped controls reload on subsequent launch");
        expect(reopened.speedrunLeaderboard_.size() == 1U, "leaderboard reloads on subsequent launch");
        reopened.shutdown();
        auto old = persistence::loadCampaignCheckpoint(slotOne).checkpoint;
        if (old) {
            expect(persistence::saveCampaignCheckpoint(pref / "campaign_checkpoint.toml", *old), "legacy fixture created");
            std::filesystem::remove(slotOne);
            Application migrated{config};
            expect(migrated.initialize() && migrated.campaignSlots_[0].checkpoint == old
                && std::filesystem::exists(pref / "campaign_checkpoint.legacy.toml"),
                "single legacy save imports into slot 1 with recoverable backup");
            expect(migrated.clearPersistedCampaignCheckpoint(), "completed imported slot clears only its checkpoint");
            migrated.shutdown();
            Application afterCompletion{config};
            expect(afterCompletion.initialize() && !afterCompletion.campaignSlots_[0].checkpoint,
                "legacy backup cannot resurrect a completed campaign");
            afterCompletion.shutdown();
        } else expect(false, "slot 1 exists for legacy import fixture");
        return failures == 0 ? 0 : 1;
    }
};
}
int main(const int argc, char** argv) {
    if (argc == 2 && std::string_view{argv[1]} == "--settings-stress")
        return gdp::game::ApplicationMenuTestAccess::stressVideoSettings();
    if (argc == 3 && std::string_view{argv[1]} == "--campaign-audit") {
        const char* directory = std::getenv("GDP_CAMPAIGN_AUDIT_DIR");
        if (!directory || !*directory) return 2;
        return gdp::game::ApplicationMenuTestAccess::captureCampaignAudit(
            directory, static_cast<wkc::core::Seed>(std::strtoull(argv[2], nullptr, 10)));
    }
    if (argc == 2 && std::string_view{argv[1]} == "--room-scale-capture") {
        const char* directory = std::getenv("GDP_ROOM_CAPTURE_DIR");
        return directory && *directory
            ? gdp::game::ApplicationMenuTestAccess::captureRoomScale(directory) : 2;
    }
    const auto directory = std::filesystem::temp_directory_path() / ("gdp_menu_integration_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(directory);
    (void)SDL_setenv_unsafe("XDG_DATA_HOME", directory.string().c_str(), 1);
    const int result = gdp::game::ApplicationMenuTestAccess::run(directory);
    std::error_code error; std::filesystem::remove_all(directory, error);
    return result;
}
