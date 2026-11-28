#include "game/MenuFlow.hpp"
#include "game/visual/GdpRenderData.hpp"
#include "game/visual/MenuBackdrop.hpp"
#include "game/Localization.hpp"
#include "game/visual/UiFontAtlas.hpp"
#include "persistence/CampaignCheckpointStore.hpp"
#include "persistence/SettingsStore.hpp"
#include "persistence/SpeedrunLeaderboardStore.hpp"
#include "world/LootGenerator.hpp"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <thread>

namespace {
int failures = 0;
void expect(bool ok, const char* message) {
    if (!ok) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}
void menuTests() {
    using namespace gdp::game;
    using namespace gdp::gameplay;
    MenuFlowState state;
    std::array<CampaignSlotInfo, 3> slots{};
    RuntimeSettings settings;
    auto view = [&] { return makeMenuView(state, slots, {}, settings, true); };
    const auto developmentRoot = view();
    expect(developmentRoot.rows.size() == 7U
            && developmentRoot.rows[0].text == "TEST MODE"
            && developmentRoot.rows[5].command == MenuCommand::WeaponDemo
            && developmentRoot.rows.back().command == MenuCommand::ExitGame,
        "development root offers weapon demo and keeps quit at the end");
    const auto shippingRoot = makeMenuView(state, slots, {}, settings, false);
    expect(shippingRoot.rows.size() == 6U && shippingRoot.rows[0].text == "CAMPAIGN / STORY"
            && shippingRoot.rows[4].text == "WEAPON DEMO [F8]",
        "shipping root provides the weapon demo shortcut");
    state.selection = 4U;
    expect(activateMenu(state, shippingRoot, slots) == MenuCommand::WeaponDemo,
        "shipping weapon demo launches with menu activation");
    state.selection = 1U; (void)activateMenu(state, view(), slots);
    expect(state.page == MenuPage::CampaignSlots && view().rows.size() == 4U, "campaign opens three independent slots");
    state.selection = 2U; (void)activateMenu(state, view(), slots);
    expect(state.slot == 2U && !view().rows[0].enabled, "empty third slot cannot continue");
    state.selection = 1U; (void)activateMenu(state, view(), slots);
    expect(state.page == MenuPage::Difficulty && state.selection == 1U, "new save selects base difficulty with Normal default");
    state.selection = 2U;
    expect(activateMenu(state, view(), slots) == MenuCommand::NewCampaign && state.difficulty == Difficulty::Hard,
        "empty slot launches chosen Hard campaign");
    slots[2].occupied = true;
    expect(activateMenu(state, view(), slots) == MenuCommand::None && state.page == MenuPage::Overwrite && state.selection == 0U,
        "occupied or unreadable save requires confirmation with Cancel selected");
    (void)activateMenu(state, view(), slots);
    expect(state.page == MenuPage::CampaignSlot, "cancel overwrite returns without changing saved data");
    state.page = MenuPage::Leaderboard; state.selection = 0U;
    moveMenuSelection(state, view(), 1);
    expect(state.selection == 1U && view().rows[1].enabled, "leaderboard navigation skips inactive rows");
    state.page = MenuPage::Settings; state.selection = 2U;
    (void)activateMenu(state, view(), slots);
    expect(state.page == MenuPage::Controls && view().rows[0].text == "KEYBOARD / MOUSE"
        && view().rows[1].text == "CONTROLLER", "settings separate input devices");
    state.selection = 0U; (void)activateMenu(state, view(), slots);
    expect(state.page == MenuPage::KeyboardControls && view().rows[3].text == "REMAP KEYS / MOUSE",
        "keyboard controls keep existing settings");
    state.selection = 3U; (void)activateMenu(state, view(), slots);
    expect(view().rows.size() == 14U, "bindings fit two short pages rather than an overflowing list");
    state.selection = 0U; (void)activateMenu(state, view(), slots);
    expect(state.capture == ControlAction::Forward, "binding row starts input capture");
    (void)backMenu(state);
    expect(!state.capture && state.page == MenuPage::Bindings, "Esc cancels capture before leaving page");
    (void)backMenu(state);
    expect(backMenu(state) == MenuCommand::CloseSettings
        && state.page == MenuPage::Root,
        "back from keyboard controls closes settings");
    state.page = MenuPage::Controls; state.selection = 1U;
    (void)activateMenu(state, view(), slots);
    expect(state.page == MenuPage::GamepadControls && view().rows[0].setting == SettingsMenuOption::GamepadMoveStick
        && view().rows[1].setting == SettingsMenuOption::GamepadLookHorizontal
        && view().rows[7].setting == SettingsMenuOption::GamepadVibration
        && view().rows[8].setting == SettingsMenuOption::GamepadVibrationStrength,
        "controller page exposes stick layout, camera tuning and vibration");
    state.selection = 9U; (void)activateMenu(state, view(), slots);
    expect(state.page == MenuPage::GamepadBindings && view().rows.size() == 14U,
        "controller remapping has paged action bindings");
    state.selection = 0U; (void)activateMenu(state, view(), slots);
    expect(state.capture == ControlAction::Forward && state.captureGamepad,
        "controller capture targets controller bindings only");
    state = {}; state.selection = 4U;
    (void)activateMenu(state, view(), slots);
    expect(state.page == MenuPage::FeedbackCategory, "feedback opens from main menu");
    state.selection = 1U; (void)activateMenu(state, view(), slots);
    expect(state.page == MenuPage::FeedbackCompose && state.feedbackTopic == PlayerFeedbackTopic::Gameplay,
        "feedback category carries into the composer");
    state.feedbackDraft = "GAMEPLAY feedback";
    settings.language = Language::PortugueseBrazil;
    auto feedbackView = view();
    expect(feedbackView.rows[1].rawText && feedbackView.rows[1].text == "GAMEPLAY feedback"
        && feedbackView.rows[feedbackView.rows.size() - 2U].enabled,
        "player-written text stays untranslated and valid message enables send");
    (void)backMenu(state);
    expect(state.page == MenuPage::FeedbackCategory && state.feedbackDraft == "GAMEPLAY feedback",
        "draft survives navigation");
    state.page = MenuPage::Settings; state.selection = 4U;
    (void)activateMenu(state, view(), slots);
    expect(state.page == MenuPage::FeedbackCategory && state.feedbackFromSettings,
        "settings can open the same feedback flow while paused");
    expect(backMenu(state) == MenuCommand::CloseSettings
        && state.page == MenuPage::Root,
        "feedback returns to the title when opened from settings");
}
void saveDeletionMenuTests()
{
    using namespace gdp::game;
    using namespace gdp::gameplay;
    MenuFlowState state;
    state.page = MenuPage::CampaignSlot;
    state.slot = 2U;
    std::array<CampaignSlotInfo, 3> slots{};
    RuntimeSettings settings;
    const auto view = [&] { return makeMenuView(state, slots, {}, settings, false); };
    expect(view().rows.size() == 3U && view().rows[2].text == "BACK",
        "empty save slot has no delete action");
    state.selection = 2U;
    expect(activateMenu(state, view(), slots) == MenuCommand::None
            && state.page == MenuPage::CampaignSlots && state.selection == 2U,
        "back from an empty slot preserves the selected slot");

    (void)activateMenu(state, view(), slots);
    slots[2].occupied = true;
    expect(!view().rows[0].enabled && view().rows[2].text == "DELETE SAVE",
        "unreadable save can be deleted without being available to continue");
    state.selection = 2U;
    expect(activateMenu(state, view(), slots) == MenuCommand::None
            && state.page == MenuPage::DeleteSaveConfirmation && state.selection == 0U
            && view().title == "DELETE SAVE IN SLOT 3?" && view().rows[0].text == "CANCEL",
        "delete opens a confirmation with Cancel selected and identifies the slot");
    expect(activateMenu(state, view(), slots) == MenuCommand::None
            && state.page == MenuPage::CampaignSlot && state.slot == 2U
            && slots[2].occupied,
        "cancel returns to the same slot without requesting deletion");

    state.selection = 2U;
    (void)activateMenu(state, view(), slots);
    moveMenuSelection(state, view(), 1);
    expect(backMenu(state) == MenuCommand::None
            && state.page == MenuPage::CampaignSlot && state.slot == 2U,
        "back cancels the confirmation even when Delete Save is selected");

    slots[2].checkpoint.emplace();
    settings.language = Language::PortugueseBrazil;
    state.selection = 2U;
    (void)activateMenu(state, view(), slots);
    const auto confirmation = view();
    expect(confirmation.title == "EXCLUIR SAVE DO SLOT 3?"
            && confirmation.subtitle == "O PROGRESSO DESTE SLOT SERÁ APAGADO"
            && confirmation.rows[0].text == "CANCELAR"
            && confirmation.rows[1].text == "EXCLUIR SAVE",
        "delete confirmation is fully localized in Brazilian Portuguese");
    moveMenuSelection(state, confirmation, 1);
    expect(activateMenu(state, view(), slots) == MenuCommand::DeleteCampaignSave
            && state.page == MenuPage::CampaignSlot && state.slot == 2U,
        "confirm emits the delete command for the same slot");
    state.notice = "COULD NOT DELETE SAVE";
    expect(view().subtitle == "NÃO FOI POSSÍVEL EXCLUIR O SAVE",
        "deletion error is visible and localized in the slot menu");
}

void feedbackTests() {
    using namespace gdp::game;
    expect(!validPlayerFeedback(" \n\t") && !validPlayerFeedback(""), "blank feedback cannot be sent");
    expect(validPlayerFeedback("Erro ao abrir porta")
        && !validPlayerFeedback(std::string(maximumFeedbackCharacters + 1U, 'x')),
        "feedback requires text and enforces character cap");
    const auto json = playerFeedbackJson(PlayerFeedbackTopic::Bug, "porta \"trava\"\\\nlinha",
        "0.1.4", "Linux");
    expect(json.find("\\\"trava\\\"") != std::string::npos
        && json.find("\\\\") != std::string::npos
        && json.find("\\n") != std::string::npos
        && json.find("\"category\":\"BUG\"") != std::string::npos,
        "JSON escapes player input and identifies the feedback category");
    if (std::getenv("IRON_SEED_FEEDBACK_LIVE_TEST") != nullptr) {
        PlayerFeedbackTransport transport;
        const auto payload = playerFeedbackJson(PlayerFeedbackTopic::Bug,
            "Teste tecnico do transporte HTTPS do Iron Seed. Pode ignorar esta mensagem.",
            "dev", "Linux");
        expect(transport.start(payload), "live feedback process starts");
        auto result = PlayerFeedbackResult::Pending;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
        while (transport.sending() && result == PlayerFeedbackResult::Pending
            && std::chrono::steady_clock::now() < deadline) {
            result = transport.poll();
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        expect(result == PlayerFeedbackResult::Sent, "live feedback transport receives HTTP success");
    }
}
void bindingsTests() {
    using namespace gdp::gameplay;
    using wkc::platform::Key;
    using wkc::platform::GamepadButton;
    ControlBindings bindings;
    GamepadBindings gamepad;
    expect(validateControlBindings(bindings), "default bindings are valid and unique");
    expect(validateGamepadBindings(gamepad), "default gamepad bindings are valid and unique");
    expect(gamepad.values[static_cast<std::size_t>(ControlAction::LastWeapon)] == GamepadButton::North
            && gamepad.values[static_cast<std::size_t>(ControlAction::QuickMelee)] == GamepadButton::RightStick
            && gamepad.values[static_cast<std::size_t>(ControlAction::Equipment)] == GamepadButton::RightShoulder
            && gamepad.values[static_cast<std::size_t>(ControlAction::Interact)] == GamepadButton::DpadUp
            && gamepad.values[static_cast<std::size_t>(ControlAction::Reload)] == GamepadButton::West,
        "FPS-style default gamepad layout assigns quick melee, grenade and interaction");
    for (auto button : gamepad.values)
        expect(gamepadBindingForName(gamepadBindingName(button)) == button,
            "gamepad binding names round trip");
    expect(!gamepadBindingForName("MENU / OPTIONS") && !validGamepadBinding(GamepadButton::Start),
        "pause button remains reserved while remapping");
    using wkc::platform::InputDevice;
    expect(activeBindingName(bindings, gamepad, ControlAction::Interact,
            InputDevice::KeyboardMouse) == "E"
            && activeBindingName(bindings, gamepad, ControlAction::Interact,
                InputDevice::Gamepad) == "DPAD UP"
            && activeBindingName(bindings, gamepad, ControlAction::Reload,
                InputDevice::Gamepad) == "X / SQUARE",
        "HUD action hints follow the active device and its assigned buttons");
    auto hintGamepad = gamepad;
    expect(assignGamepadBinding(hintGamepad, ControlAction::Interact,
            GamepadButton::DpadRight)
            && activeBindingName(bindings, hintGamepad, ControlAction::Interact,
                InputDevice::Gamepad) == "DPAD RIGHT"
            && assignGamepadBinding(hintGamepad, ControlAction::Interact,
                GamepadButton::Count)
            && activeBindingName(bindings, hintGamepad, ControlAction::Interact,
                InputDevice::Gamepad) == "E",
        "HUD action hints use remapped buttons and keyboard fallback when unbound");
    for (auto binding : bindings.values) expect(bindingForName(bindingName(binding)) == binding, "binding names round trip");
    expect(!bindingForName("ESC") && !bindingForName("F3") && !bindingForName("NOT A KEY"), "reserved and unknown bindings rejected");
    auto oldForward = bindings.values[0];
    expect(assignControlBinding(bindings, ControlAction::Forward, bindings.values[1]) && bindings.values[1] == oldForward,
        "duplicate assignment swaps instead of disabling an action");
    expect(assignControlBinding(bindings, ControlAction::Crouch, {BindingKind::Key, static_cast<std::uint8_t>(Key::C)}), "C is supported as an optional custom key");
    wkc::platform::Input input;
    input.handleKey(Key::C, true);
    expect(controlDown(bindings, gamepad, ControlAction::Crouch, input) && controlPressed(bindings, gamepad, ControlAction::Crouch, input), "remapped key controls gameplay");
    expect(!controlDown(bindings, gamepad, ControlAction::Forward, input), "unrelated key does not activate another action");
    input.beginFrame(); input.handleMouseWheel(-1.0F);
    expect(controlPressed(bindings, gamepad, ControlAction::PreviousWeapon, input), "scroll bindings keep weapon cycling");
    input.beginFrame(); input.handleKey(Key::RightShift, true);
    expect(controlDown(bindings, gamepad, ControlAction::QuietWalk, input), "right Shift remains an alias");
    input.beginFrame();
    input.handleGamepadButton(GamepadButton::RightTrigger, true);
    input.handleGamepadButton(GamepadButton::LeftTrigger, true);
    input.handleGamepadButton(GamepadButton::South, true);
    expect(controlDown(bindings, gamepad, ControlAction::Fire, input)
            && controlPressed(bindings, gamepad, ControlAction::Fire, input)
            && controlDown(bindings, gamepad, ControlAction::Aim, input)
            && controlPressed(bindings, gamepad, ControlAction::Jump, input),
        "gamepad triggers and face buttons work alongside keyboard bindings");
    input.beginFrame();
    input.handleGamepadButton(GamepadButton::RightTrigger, true);
    expect(controlDown(bindings, gamepad, ControlAction::Fire, input)
            && !controlPressed(bindings, gamepad, ControlAction::Fire, input),
        "held gamepad trigger fires without repeated press events");
    expect(assignGamepadBinding(gamepad, ControlAction::Fire, GamepadButton::West)
            && gamepad.values[static_cast<std::size_t>(ControlAction::Reload)] == GamepadButton::RightTrigger,
        "duplicate gamepad button swaps Fire and Reload");
    input.beginFrame(); input.handleGamepadButton(GamepadButton::West, true);
    expect(controlPressed(bindings, gamepad, ControlAction::Fire, input)
            && !controlPressed(bindings, gamepad, ControlAction::Reload, input),
        "remapped gamepad button drives only its new action");
    expect(assignGamepadBinding(gamepad, ControlAction::LastWeapon, GamepadButton::Back)
            && gamepad.values[static_cast<std::size_t>(ControlAction::Information)] == GamepadButton::North,
        "reassigning an occupied gamepad button swaps the old owner");
    expect(assignGamepadBinding(gamepad, ControlAction::LastWeapon, GamepadButton::Count)
            && validateGamepadBindings(gamepad), "gamepad action can be explicitly unbound");
}
void layoutTests() {
    using namespace gdp::game;
    using namespace gdp::gameplay;
    expect(localize(Language::English, "CAMPAIGN / STORY") == "CAMPAIGN / STORY", "English is unchanged");
    expect(localize(Language::PortugueseBrazil, "CAMPAIGN / STORY") == "CAMPANHA / HISTÓRIA", "Brazilian Portuguese includes accents");
    expect(localize(Language::PortugueseBrazil, "WEAPON DEMO [F8]")
            == "DEMONSTRAÇÃO DE ARMAS [F8]"
            && localize(Language::PortugueseBrazil, "1 CARBINE  2 PISTOL  3 KNIFE  4 GRENADE")
                == "1 CARABINA  2 PISTOLA  3 FACA  4 GRANADA"
            && localize(Language::PortugueseBrazil, "5 SNIPER  6 SHOTGUN  7 SMG")
                == "5 PRECISÃO  6 ESCOPETA  7 SUBMETRALHADORA",
        "weapon demo keeps keyboard shortcuts with Brazilian Portuguese weapon labels");
    expect(localize(Language::PortugueseBrazil, "RECOVER KEY") == "RECUPERE A CHAVE"
            && localize(Language::PortugueseBrazil, "SECURE ARENA") == "CONTROLE A ARENA"
            && localize(Language::PortugueseBrazil, "ACTIVATE TERMINAL") == "ATIVE O TERMINAL"
            && localize(Language::PortugueseBrazil, "CLEAR AMBUSH") == "ELIMINE A EMBOSCADA"
            && localize(Language::PortugueseBrazil, "COMPLETE MISSION") == "CONCLUA A MISSÃO"
            && localize(Language::PortugueseBrazil, "DEFEAT REMAINING ENEMIES")
                == "ELIMINE OS INIMIGOS RESTANTES"
            && localize(Language::PortugueseBrazil, "CLEAR ENCOUNTER TO UNLOCK")
                == "ELIMINE OS INIMIGOS PARA LIBERAR",
        "Campaign mission objective and exit gate are localized");
    expect(localize(Language::PortugueseBrazil, "FLOOR 7/10  HARD") == "ANDAR 7/10  DIFÍCIL", "dynamic labels retain numbers and translated difficulty");
    expect(localize(Language::PortugueseBrazil, "MISSION: CLEAR AMBUSH")
            == "MISSÃO: ELIMINE A EMBOSCADA"
            && localize(Language::PortugueseBrazil, "MISSION: KEY + ARENA")
                == "MISSÃO: CHAVE + ARENA"
            && localize(Language::PortugueseBrazil, "MISSION COMPLETE")
                == "MISSÃO CONCLUÍDA"
            && localize(Language::PortugueseBrazil, "BOSS ALIVE") == "CHEFE VIVO"
            && localize(Language::PortugueseBrazil, "BOSS DOWN") == "CHEFE DERROTADO"
            && localize(Language::PortugueseBrazil, "EXIT LOCKED") == "SAÍDA BLOQUEADA"
            && localize(Language::PortugueseBrazil, "EXIT READY") == "SAÍDA LIBERADA",
        "Campaign run-status checklist is localized");
    constexpr std::array routeProgress{
        std::pair{"MISSION 0/2: KEY 0/1 ARENA 0/1", "MISSÃO 0/2: CHAVE 0/1 ARENA 0/1"},
        std::pair{"MISSION 1/2: KEY 1/1 ARENA 0/1", "MISSÃO 1/2: CHAVE 1/1 ARENA 0/1"},
        std::pair{"MISSION 1/2: KEY 0/1 ARENA 1/1", "MISSÃO 1/2: CHAVE 0/1 ARENA 1/1"},
        std::pair{"MISSION 2/2: KEY 1/1 ARENA 1/1", "MISSÃO 2/2: CHAVE 1/1 ARENA 1/1"},
    };
    for (const auto& [english, portuguese] : routeProgress) {
        expect(localize(Language::English, english) == english
                && localize(Language::PortugueseBrazil, english) == portuguese
                && uiTextLength(portuguese) == 31U,
            "RecoverAndSecure route progress has exact compact English and Portuguese labels");
    }
    expect(localize(Language::PortugueseBrazil, "JUMP  [SPACE]") == "PULAR  [SPACE]", "localized descriptions cannot translate saved key binding tokens");
    expect(localize(Language::PortugueseBrazil, "MOVE STICK  RIGHT STICK")
            == "ANALÓGICO DE MOVIMENTO  ANALÓGICO DIREITO",
        "controller stick layout is legible in Portuguese");
    expect(localize(Language::PortugueseBrazil, "UNLISTED_ID_42") == "UNLISTED_ID_42", "unknown technical identifiers have a stable fallback");
    expect(uiTextLength("CONFIGURAÇÕES") == 13U && uiTextLength("PORTUGUÊS (BR)") == 14U,
        "width counts Unicode glyphs instead of UTF-8 bytes");
    std::string accented = "ÁÇ"; popUiCodepoint(accented);
    expect(accented == "Á", "text fitting never splits an accented UTF-8 glyph");
    expect(uiTextLength(std::string{"\xFF\xC3", 2}) == 2U, "malformed UTF-8 has bounded replacement glyphs");
    RuntimeSettings settings; settings.language = Language::PortugueseBrazil;
    MenuFlowState state;
    std::array<CampaignSlotInfo, 3> slots{};
    auto view = makeMenuView(state, slots, {}, settings, true);
    expect(view.title == "IRON SEED"
        && makeMenuView(state, slots, {}, RuntimeSettings{}, true).title == "IRON SEED",
        "Iron Seed branding is identical in Portuguese and English");
    expect(view.rows[0].text == "MODO DE TESTE" && view.rows[3].text == "CONFIGURAÇÕES", "all title labels use selected language");
    expect(activateMenu(state, view, slots) == MenuCommand::TestMode, "translated Test Mode still launches typed command");
    state.selection = 1U; (void)activateMenu(state, view, slots);
    expect(state.page == MenuPage::CampaignSlots, "translated campaign label cannot break navigation");
    state = {}; state.selection = 2U;
    (void)activateMenu(state, makeMenuView(state, slots, {}, settings, false), slots);
    expect(state.page == MenuPage::Settings, "shipping root commands remain valid without Test Mode in Portuguese");
    view = makeMenuView(state, slots, {}, settings, true);
    expect(view.rows[3].setting == SettingsMenuOption::Language && view.rows[3].text == "IDIOMA  PORTUGUÊS (BR)", "language row is directly available in Settings");
    expect(adjustRuntimeSetting(settings, SettingsMenuOption::Language, -1) && settings.language == Language::English,
        "left arrow returns to English");
    expect(adjustRuntimeSetting(settings, SettingsMenuOption::Language, 1) && settings.language == Language::PortugueseBrazil,
        "right arrow restores Portuguese immediately");
    expect(languageForName("pt-BR") == Language::PortugueseBrazil && !languageForName("xx"), "language serialization identifiers are stable");
    using namespace gdp::game::visual;
    for (const auto dimensions : {std::array{1280, 720}, std::array{960, 540},
             std::array{640, 360}, std::array{320, 200}}) {
        const auto root = makeListMenuLayout(dimensions[0], dimensions[1], 6U, true);
        expect(static_cast<int>(uiTextLength("IRON SEED")) * 6 * 3 * root.scale
            <= root.panel.width - 16 * root.scale,
            "complete Iron Seed title fits without truncating or expanding the menu");
    }
    for (const auto dimensions : {std::array{1280, 720}, std::array{1920, 1080}, std::array{2560, 1080}}) {
        const auto root = makeListMenuLayout(dimensions[0], dimensions[1], 6U, true);
        expect(root.rows[0].width == 348 && root.rows[0].height == 30,
            "title buttons stay compact rather than scaling up with display size");
        const auto r = root.rows[3];
        expect(listMenuSelectionAt(dimensions[0], dimensions[1], 6U,
            static_cast<float>(r.x + r.width / 2), static_cast<float>(dimensions[1] - r.y - r.height / 2), true) == 3U,
            "left-aligned title uses exactly the same hit targets as rendering");
        expect(!listMenuSelectionAt(dimensions[0], dimensions[1], 6U,
            static_cast<float>(r.x + r.width + 1), static_cast<float>(dimensions[1] - r.y - r.height / 2), true),
            "empty scene outside compact title buttons is not clickable");
    }
    for (const auto dimensions : {std::array{1280, 720}, std::array{960, 540}}) {
        const auto normal = makeListMenuLayout(dimensions[0], dimensions[1], 8U,
            true, 100U);
        const auto enlarged = makeListMenuLayout(dimensions[0], dimensions[1], 8U,
            true, 200U);
        expect(enlarged.textScale > normal.textScale
                && enlarged.panel.width > normal.panel.width
                && enlarged.rows[0].height > normal.rows[0].height,
            "title screen grows with the UI scale setting");
        for (std::size_t i = 0; i < enlarged.rows.size(); ++i) {
            const auto row = enlarged.rows[i];
            expect(row.width > 0 && row.height > 0 && row.y >= 0
                    && row.y + row.height <= dimensions[1],
                "all enlarged title actions stay on screen");
            expect(listMenuSelectionAt(dimensions[0], dimensions[1], 8U,
                static_cast<float>(row.x + row.width / 2),
                static_cast<float>(dimensions[1] - row.y - row.height / 2),
                true, 200U) == i,
                "enlarged title hit targets follow the drawn rows");
        }
    }
    expect(makeListMenuLayout(320, 50, 14U).rows.empty(), "impossibly small viewports do not create offscreen hit targets");
    std::size_t decoded = 0U;
    bool antialias = false;
    for (std::size_t i = 0U; i < uiFontAtlasRle.size(); i += 2U) {
        decoded += uiFontAtlasRle[i];
        antialias |= uiFontAtlasRle[i + 1U] > 0U && uiFontAtlasRle[i + 1U] < 255U;
    }
    expect(decoded == static_cast<std::size_t>(uiFontAtlasWidth * uiFontAtlasHeight)
        && antialias, "embedded font decodes to a complete antialiased atlas");
    for (auto dimensions : {std::array{1280, 720}, std::array{960, 540}, std::array{960, 600},
             std::array{2560, 1080}, std::array{640, 360}, std::array{320, 200}}) {
        const auto tactical = makeTacticalHudLayout(dimensions[0], dimensions[1]);
        expect(tactical.health.x + tactical.health.width < tactical.weapon.x,
            "minimal HUD keeps health left, ammo right, and the center open");
        for (const auto rect : {tactical.health, tactical.weapon}) {
            expect(rect.x >= 0 && rect.y >= 0 && rect.x + rect.width <= dimensions[0]
                && rect.y + rect.height <= dimensions[1], "tactical HUD corner groups remain in viewport");
        }
        for (std::size_t count = 2U; count <= 14U; ++count) {
            expect(makeListMenuLayout(dimensions[0], dimensions[1], count).rows.size() == count,
                "every menu row has a shared render/hit rectangle");
            for (std::size_t i = 0U; i < count; ++i) {
                const auto layout = makeListMenuLayout(dimensions[0], dimensions[1], count,
                    false, 100U, i);
                const auto r = layout.rows[i];
                expect(r.width > 0 && r.height > 0 && r.x >= 0 && r.y >= 0
                    && r.x + r.width <= dimensions[0] && r.y + r.height <= dimensions[1],
                    "selected row remains visible inside viewport while scrolling");
                if (i > 0U && layout.rows[i - 1U].height > 0)
                    expect(r.y + r.height < layout.rows[i - 1U].y,
                        "visible menu hit targets do not overlap");
                float x = static_cast<float>(r.x + r.width / 2);
                float y = static_cast<float>(dimensions[1] - r.y - r.height / 2);
                expect(listMenuSelectionAt(dimensions[0], dimensions[1], count, x, y,
                    false, 100U, i) == i, "mouse finds exactly the rendered row");
                expect(!listMenuAdjustmentDirectionAt(dimensions[0], dimensions[1], count,
                    x, y, false, 100U, i), "clicking label only selects");
                x = static_cast<float>(r.x + r.width - 30 * layout.scale);
                expect(listMenuAdjustmentDirectionAt(dimensions[0], dimensions[1], count,
                    x, y, false, 100U, i) == -1, "left arrow reduces setting");
                x = static_cast<float>(r.x + r.width - 10 * layout.scale);
                expect(listMenuAdjustmentDirectionAt(dimensions[0], dimensions[1], count,
                    x, y, false, 100U, i) == 1, "right arrow increases setting");
            }
        }
    }
}
void backdropTests() {
    using namespace gdp::game::visual;
    const auto first = sampleMenuBackdrop(0.0);
    const auto later = sampleMenuBackdrop(8.0);
    expect(first.camera.position != later.camera.position
        && first.enemies[0].position != later.enemies[0].position
        && later.enemies[0].animationTick == 480U, "menu camera and patrol animation advance independently");
    expect(later.camera.position == sampleMenuBackdrop(8.0).camera.position,
        "presentation snapshot is deterministic without consuming world RNG");
    expect(first.room.materialKey != 0U && first.room.materialKey == later.room.materialKey,
        "demo explicitly selects its cached baseline rather than the last gameplay room");
    expect(first.camera.position == sampleMenuBackdrop(240.0).camera.position,
        "menu animation loops without unbounded tick accumulation");
    for (const double time : {0.0, 8.0, 23.9, 100.0, 239.9, 1e20,
            -1.0, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        const auto scene = sampleMenuBackdrop(time);
        expect(std::isfinite(scene.camera.position.x) && scene.lighting.shadowLightCount == 0U
            && scene.lighting.lightCount == 2U, "background has bounded geometry and a small shadow-free light budget");
        for (const auto& enemy : scene.enemies) {
            expect(std::isfinite(enemy.yawDegrees) && scene.room.worldBounds.contains(enemy.position),
                "presentation patrol stays inside the demo room");
        }
        for (const auto& prop : scene.props) {
            const auto& bounds = scene.room.worldBounds;
            expect(prop.position.y == bounds.minimum.y
                    && prop.position.x - prop.scale.x * 0.5F > bounds.minimum.x
                    && prop.position.x + prop.scale.x * 0.5F < bounds.maximum.x
                    && prop.position.z - prop.scale.z * 0.5F > bounds.minimum.z
                    && prop.position.z + prop.scale.z * 0.5F < bounds.maximum.z
                    && prop.position.y + prop.scale.y < bounds.maximum.y,
                "menu equipment rests on the floor and fits inside the room");
        }
    }
}
void persistenceTests(const std::filesystem::path& directory) {
    using namespace gdp::gameplay;
    using namespace gdp::persistence;
    RuntimeSettings settings;
    (void)assignControlBinding(settings.controls, ControlAction::Jump, *bindingForName("MOUSE4"));
    auto settingsPath = directory / "settings.toml";
    expect(saveRuntimeSettings(settingsPath, settings) && loadRuntimeSettings(settingsPath).settings == settings, "custom bindings persist");
    settings.mouseSensitivityPercent = 150U;
    expect(saveRuntimeSettings(settingsPath, settings) && loadRuntimeSettings(settingsPath).settings == settings, "repeated settings save replaces safely");
    {
        std::ofstream file(directory / "legacy_settings.toml");
        file << "version = 6\nmouse_sensitivity = 150\ngraphics_quality = LOW\n";
    }
    const auto legacy = loadRuntimeSettings(directory / "legacy_settings.toml");
    expect(legacy.status == SettingsLoadStatus::Migrated && legacy.settings.mouseSensitivityPercent == 150U
        && legacy.settings.graphicsQuality == GraphicsQuality::Low && legacy.settings.controls == ControlBindings{},
        "v6 settings retain graphics and sensitivity while receiving default bindings");
    {
        std::ofstream file(directory / "invalid_bindings.toml");
        file << "version = " << currentSettingsVersion << "\nbinding_0 = S\nbinding_1 = S\n";
    }
    const auto invalid = loadRuntimeSettings(directory / "invalid_bindings.toml");
    expect(invalid.status == SettingsLoadStatus::LoadedWithRecovery && invalid.settings.controls == ControlBindings{},
        "duplicate persisted bindings recover safely to usable defaults");
    Player player; Weapon weapon; ProgressionSystem progress;
    for (unsigned i = 0U; i < 3U; ++i) {
        CampaignCheckpoint cp;
        cp.initialSeed = cp.currentSeed = 99U + i;
        cp.floorEntry = captureCampaignCarryover(player, weapon, progress);
        cp.difficulty = static_cast<Difficulty>(i);
        auto path = directory / ("slot_" + std::to_string(i) + ".toml");
        expect(saveCampaignCheckpoint(path, cp) && loadCampaignCheckpoint(path).checkpoint == cp, "each slot retains its seed and base difficulty");
    }
    SpeedrunLeaderboard board;
    SessionState result; result.mode = RunMode::Speedrun; result.phase = SessionPhase::Victory; result.difficulty = Difficulty::Hard;
    for (unsigned i = 1U; i <= 15U; ++i) { result.elapsedRunTicks = i * 60U; result.currentSeed = i; (void)addSpeedrunLeaderboardResult(board, result); }
    expect(board.size() == 10U && board.front().bestTicks == 60U && board.back().bestTicks == 600U, "local top ten keeps only fastest runs");
    result.difficulty = Difficulty::Easy;
    expect(!addSpeedrunLeaderboardResult(board, result), "leaderboard refuses non-Hard runs");
    auto path = directory / "board.txt";
    expect(saveSpeedrunLeaderboard(path, board) && loadSpeedrunLeaderboard(path) == board, "leaderboard persists");
    expect(saveSpeedrunLeaderboard(path, board), "leaderboard supports replacing an existing file");
    { std::ofstream file(directory / "corrupt_board.txt"); file << "GDP_SPEEDRUN_BOARD 1 999999999999\n"; }
    expect(loadSpeedrunLeaderboard(directory / "corrupt_board.txt").empty(), "corrupt leaderboard cannot allocate an unbounded list");
    for (Difficulty difficulty : {Difficulty::Easy, Difficulty::Normal, Difficulty::Hard}) {
        float previous = 0.0F;
        for (unsigned floor = 1U; floor <= 10U; ++floor) {
            float multiplier = campaignDifficultyMultiplier(floor, difficulty);
            expect(multiplier > previous && multiplier <= 2.0F, "every base difficulty scales across all ten floors");
            previous = multiplier;
        }
    }
    SessionSystem speedrun{99U}; (void)speedrun.selectRunMode(RunMode::Speedrun);
    expect(speedrun.state().difficulty == Difficulty::Hard && !speedrun.selectDifficulty(Difficulty::Easy), "Speedrun locks Hard before world generation");
    SessionSystem test{99U}; (void)test.selectRunMode(RunMode::TestMode);
    expect(test.update(true, gdp::world::RoomRole::Start, true, false, true).phase == SessionPhase::Playing, "test arena never ends when its robot dies");
}
void campaignLootTests() {
    using namespace gdp::world;
    const std::array zones{SpawnZone{{{-10.0F, 0.0F, -10.0F}, {10.0F, 1.0F, 10.0F}}}};
    unsigned withWeapon = 0U;
    std::array<unsigned, 6> types{};
    for (unsigned seed = 1U; seed <= 100U; ++seed) {
        const auto layout = generateLootLayout(seed, RoomRole::Normal, RoomTheme::Industrial, 2U, zones, 1.0F, true);
        expect(validateLootLayout(layout, zones).isValid(), "campaign random weapons respect loot zones, separation and budget");
        expect(layout.drops == generateLootLayout(seed, RoomRole::Normal, RoomTheme::Industrial, 2U, zones, 1.0F, true).drops, "campaign weapon randomization remains deterministic");
        for (const auto& drop : layout.drops) if (drop.weaponArchetype) { ++withWeapon; ++types[*drop.weaponArchetype]; }
    }
    expect(withWeapon > 15U && withWeapon < 40U && types[0] > 0U && types[1] > 0U
        && types[3] > 0U && types[4] > 0U && types[5] > 0U && types[2] == 0U,
        "campaign includes all five firearms with reduced extra-pickup frequency");
}
}
int main() {
    const auto directory = std::filesystem::temp_directory_path() / ("gdp_frontend_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(directory);
    menuTests(); saveDeletionMenuTests(); feedbackTests(); bindingsTests(); layoutTests(); backdropTests(); persistenceTests(directory); campaignLootTests();
    std::error_code error; std::filesystem::remove_all(directory, error);
    return failures == 0 ? 0 : 1;
}
