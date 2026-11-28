#pragma once

#include "game/visual/GdpRenderer.hpp"
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

namespace {
bool validatePlayerBody(gdp::game::visual::GdpRenderer& renderer)
{
    using namespace gdp::game::visual;
    const char* capture = std::getenv("GDP_PLAYER_BODY_CAPTURE_DIR");
    const char* const rigPreview = std::getenv("GDP_PLAYER_RIG_PREVIEW");
    const char* const exosuitPreview = std::getenv("GDP_PLAYER_EXOSUIT_PREVIEW");
    const char* const finalPreviewOption = std::getenv("GDP_PLAYER_FINAL_PREVIEW");
    const bool finalPreview = finalPreviewOption != nullptr
        && std::string{finalPreviewOption} == "1";
    const bool exosuit = (exosuitPreview != nullptr && std::string{exosuitPreview} == "1")
        || finalPreview;
    const bool preview = exosuit || (rigPreview != nullptr
        && std::string{rigPreview} == "1");
    const std::array sizes = capture ? std::array{std::array{1280,720},std::array{960,600},std::array{320,200}}
        : std::array{std::array{320,200},std::array{384,240},std::array{480,200}};
    bool passed = true;
    for (const auto size : sizes) for (const bool potato : {false,true})
    for (const float fov : {60.0F,100.0F}) {
        const int width = size[0], height = size[1];
        const auto expectFrame = [&](const bool condition, const char* description) {
            if (condition) return;
            std::cerr << description << ", FOV " << fov << ", "
                      << width << 'x' << height << (potato ? " POTATO\n" : " MEDIUM\n");
            passed = false;
        };
        HudRenderData hud;
        hud.detailedMaterials = !potato;
        hud.worldRenderScalePercent = potato ? 50U : 100U;
        hud.graphicsQuality = potato ? HudGraphicsQuality::Potato : HudGraphicsQuality::Medium;
        RoomLightingRenderData lighting;
        lighting.ambientIntensity = .45F;
        lighting.ambientColor = {.82F,.87F,.95F};
        CameraData camera{{0,1.62F,0},wkc::core::normalized({0,-1,-.25F}),fov};
        PlayerBodyRenderData body{.visible=true};
        const auto frame = [&](const std::span<const PropRenderData> props = {},
                               const WeaponViewmodelRenderData weapon = {}) {
            body.pitchDegrees = std::atan2(camera.forward.y,
                std::hypot(camera.forward.x,camera.forward.z))
                * 180.0F/std::numbers::pi_v<float>;
            passed &= renderer.render(width,height,camera,{},{},props,lighting,{},{},{},{},hud,{},weapon,{},body);
            passed &= glGetError() == GL_NO_ERROR;
            std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width*height*4));
            glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            return pixels;
        };
        body.visible = false;
        const auto baseline = frame();
        const auto baselineStats = renderer.lastFrameStats();
        body.visible = true;
        const auto standing = frame();
        const auto bodyStats = renderer.lastFrameStats();
        expectFrame(standing != baseline && frame() == standing, "Standing body pixels");
        if (exosuit) {
            const unsigned flashlightDraws = finalPreview ? 4U : 0U;
            passed &= bodyStats.drawCalls >= baselineStats.drawCalls + 6U + flashlightDraws
                && bodyStats.drawCalls <= baselineStats.drawCalls + 16U + flashlightDraws;
            passed &= bodyStats.triangles > baselineStats.triangles+6000U
                && bodyStats.triangles < baselineStats.triangles
                    + (finalPreview ? 22000U : 20000U);
        } else if (preview) {
            passed &= bodyStats.drawCalls == baselineStats.drawCalls+7U;
            passed &= bodyStats.triangles > baselineStats.triangles+4000U
                && bodyStats.triangles < baselineStats.triangles+6000U;
        } else {
            passed &= bodyStats.drawCalls == baselineStats.drawCalls+4U;
            passed &= bodyStats.triangles == baselineStats.triangles+2096U;
        }
        const auto save = [&](const std::string& name, const std::vector<std::uint8_t>& pixels) {
            if (!capture) return;
            std::filesystem::create_directories(capture);
            std::vector<std::uint8_t> flipped(pixels.size());
            const auto stride = static_cast<std::size_t>(width*4);
            for (int y = 0; y < height; ++y) std::copy_n(pixels.data()+static_cast<std::size_t>(height-y-1)*stride,
                stride,flipped.data()+static_cast<std::size_t>(y)*stride);
            auto* surface = SDL_CreateSurfaceFrom(width,height,SDL_PIXELFORMAT_RGBA32,flipped.data(),width*4);
            const auto path = std::filesystem::path{capture} / (name+"_"+std::to_string(width)+"x"
                +std::to_string(height)+"_fov"+std::to_string(static_cast<int>(fov))
                +(potato ? "_potato.bmp" : "_medium.bmp"));
            passed &= surface && SDL_SaveBMP(surface,path.string().c_str());
            SDL_DestroySurface(surface);
        };
        save("standing",standing);
        body.gaitWeight = 1; body.gaitPhase = 1.1F; body.forwardMovement = 1;
        const auto walking = frame();
        expectFrame(walking != standing, "Walking body pixels");
        save("walking",walking);
        if (capture && width == 960 && !potato && fov == 60.0F) {
            for (int i = 0; i < 24; ++i) {
                body.gaitPhase = static_cast<float>(i)/24.0F*2.0F*std::numbers::pi_v<float>;
                save("gait_"+std::string(i < 10 ? "0" : "")+std::to_string(i),frame());
            }
            body.gaitPhase = 1.1F;
        }
        body.forwardMovement = -1;
        expectFrame(frame() != walking, "Walking backward pixels");
        body.forwardMovement = 0; body.rightMovement = 1;
        expectFrame(frame() != walking, "Walking sideways pixels");
        body.gaitWeight = 0; body.rightMovement = 0;
        body.crouchAmount = 1; camera.position.y = 1.02F;
        const auto crouched = frame();
        body.visible = false;
        expectFrame(crouched != frame(), "Crouched body pixels");
        if (finalPreview) {
            const auto downward = camera.forward;
            camera.forward = {0.0F, 0.0F, -1.0F};
            const auto clearHorizon = frame();
            body.visible = true;
            const auto crouchedHorizon = frame();
            const auto top = static_cast<std::size_t>((height / 2) * width * 4);
            expectFrame(std::equal(crouchedHorizon.begin() + top, crouchedHorizon.end(),
                    clearHorizon.begin() + top),
                "Crouched torso and flashlight remain below eye level");
            camera.forward = wkc::core::normalized({0.0F, -1.0F, -0.01745F});
            const auto crouchedDown = frame();
            body.visible = false;
            const auto clearDown = frame();
            const auto center = static_cast<std::size_t>(((height / 2) * width + width / 2) * 4);
            expectFrame(std::equal(crouchedDown.begin() + center - 8U,
                    crouchedDown.begin() + center + 12U, clearDown.begin() + center - 8U),
                "Crouched armor clears the aim while looking straight down");
            camera.forward = downward;
        }
        body.visible = true;
        save("crouched",crouched);
        body.crouchAmount = 0; body.airborneStrength = 1;
        body.feetPosition.y = .7F; camera.position.y = 2.32F;
        const auto airborne = frame();
        body.visible = false;
        expectFrame(airborne != frame(), "Airborne body pixels");
        body.visible = true;
        save("airborne",airborne);
        if (finalPreview) {
            // Physical movement has already raised the eyes and feet together.
            // At this shallow pitch the jump must keep the armor out of view.
            const WeaponViewmodelRenderData carbine{.visible=true,
                .role=HudWeaponRole::Carbine};
            camera.forward = wkc::core::normalized({0,-.20F,-1});
            const auto armedJump = frame({},carbine);
            body.visible = false;
            expectFrame(armedJump == frame({},carbine), "Stationary jump armor enters view");
            if (capture && width == 1280) save("stationary_jump_armed",armedJump);
            camera.forward = wkc::core::normalized({0,-1,-.25F});
        }
        body = {.visible=true}; camera.position.y = 1.62F;
        // A solid crate above the body must occlude it, unlike the near weapon pass.
        const std::array cover{PropRenderData{{0,0,0},
            {2,preview ? 2.05F : 1.45F,2},PropVisualRole::Crate}};
        const auto covered = frame(cover);
        body.visible = false;
        if (!preview) passed &= covered == frame(cover);
        else { save("covered",covered); (void)frame(cover); }
        body.visible = true; camera.forward = {0,0,-1};
        const auto level = frame();
        if (finalPreview && capture && width == 1280) {
            save("armed_level",frame({}, {.visible=true,.role=HudWeaponRole::Carbine}));
        }
        body.visible = false;
        if (!preview) passed &= level == frame();
        else (void)frame(); // The rig reaches the near plane; inspect captured horizon.
        if (preview) save("level",level);
        body.visible = true;
        camera.forward = wkc::core::normalized({0,-0.5F,-0.866F});
        const auto lookMid = frame();
        if (preview) {
            expectFrame(lookMid != level && lookMid != standing, "Intermediate body pitch pixels");
            save("look_mid",lookMid);
        }
        if (finalPreview) {
            // At a moderate downward angle the player may see their armor
            // below the center, but the body must not cover the aiming point.
            body.visible = false;
            const auto clearAim = frame();
            bool aimObscured = false;
            for (int y = height/2-4; y <= height/2+4; ++y) {
                const auto start = static_cast<std::size_t>(4*(y*width+width/2-4));
                aimObscured |= !std::equal(lookMid.begin()+start,
                    lookMid.begin()+start+9U*4U, clearAim.begin()+start);
            }
            expectFrame(!aimObscured, "Player armor obscures the center at 30 degrees");
            body.visible = true;
            camera.forward = wkc::core::normalized({-0.30F, -1.0F, -0.11F});
            const auto shadowBudget = hud.geometryShadowLightBudget;
            hud.geometryShadowLightBudget = 0U;
            const auto unlitLamp = frame();
            const auto unlitStats = renderer.lastFrameStats();
            lighting.flashlightEnabled = true;
            // This backwards-facing fallback shines away from the visible
            // floor. The attached lamp must illuminate along the actual aim.
            lighting.flashlightPosition = camera.position;
            lighting.flashlightDirection = {0.0F, 1.0F, 0.0F};
            const auto litLamp = frame();
            const auto litStats = renderer.lastFrameStats();
            expectFrame(unlitLamp != litLamp
                    && unlitStats.triangles == litStats.triangles
                    && unlitStats.drawCalls == litStats.drawCalls,
                "Mounted flashlight toggles its beam with fixed geometry");
            if (capture && width == 1280) {
                save("flashlight_off", unlitLamp);
                save("flashlight_on", litLamp);
            }
            hud.geometryShadowLightBudget = shadowBudget;
            if (width == sizes.front()[0] && !potato && fov == 60.0F) {
                camera.forward = wkc::core::normalized({0.0F, -0.22F, -1.0F});
                const std::array blocker{PropRenderData{{-0.16F, 0.0F, -1.75F},
                    {0.43F, 1.12F, 0.46F}, PropVisualRole::Crate}};
                hud.geometryShadowLightBudget = 0U;
                const auto clearBeam = frame(blocker);
                hud.geometryShadowLightBudget = 1U;
                (void)frame(blocker); // Build the map from the mounted lens.
                const auto blockedBeam = frame(blocker);
                std::size_t shadowedPixels = 0U;
                for (std::size_t i = 0U; i < clearBeam.size(); i += 4U) {
                    if (static_cast<int>(clearBeam[i]) > static_cast<int>(blockedBeam[i]) + 15)
                        ++shadowedPixels;
                }
                expectFrame(shadowedPixels > 20U, "Crate casts a shadow from the chest lens");
                save("flashlight_crate_unshadowed", clearBeam);
                save("flashlight_crate_shadow", blockedBeam);
                hud.geometryShadowLightBudget = shadowBudget;
            }
            lighting.flashlightEnabled = false;
            if (capture && width == 1280) {
                const WeaponViewmodelRenderData carbine{.visible=true,
                    .role=HudWeaponRole::Carbine};
                camera.forward = wkc::core::normalized({0,-1,-1});
                lighting.flashlightEnabled = true;
                lighting.flashlightPosition = camera.position;
                lighting.flashlightDirection = camera.forward;
                save("look_45_armed",frame({}, carbine));
                body.crouchAmount = 1.0F;
                camera.position.y = 1.02F;
                lighting.flashlightPosition = camera.position;
                save("look_45_crouched_armed",frame({}, carbine));
                body.crouchAmount = 0.0F;
                camera.position.y = 1.62F;
                camera.forward = wkc::core::normalized({0,-1,-.01745F});
                lighting.flashlightPosition = camera.position;
                lighting.flashlightDirection = camera.forward;
                save("look_89_armed",frame({}, carbine));
                body.crouchAmount = 1.0F;
                camera.position.y = 1.02F;
                lighting.flashlightPosition = camera.position;
                save("look_89_crouched_armed",frame({}, carbine));
                body.crouchAmount = 0.0F;
                camera.position.y = 1.62F;
                lighting.flashlightEnabled = false;
            }
        }
        body.visible = true; camera.forward = wkc::core::normalized({0,-1,-.25F});
        WeaponViewmodelRenderData weapon{.visible=true,.role=HudWeaponRole::Carbine};
        const auto armed = frame({},weapon);
        passed &= armed != standing;
        save("armed",armed);
        weapon.gaitPhase = std::numbers::pi_v<float> * 0.5F;
        weapon.gaitWeight = 1.0F;
        const auto armedStep = frame({},weapon);
        passed &= armedStep != armed;
        save("armed_step",armedStep);
        weapon.gaitPhase = weapon.gaitWeight = 0.0F;
        WeaponViewmodelRenderData exchange{
            .visible = true, .role = HudWeaponRole::Carbine,
            .equipTransitionActive = true,
            .equipOutgoingRole = HudWeaponRole::Pistol,
            .equipTransitionProgress = 0.20F,
        };
        const auto stowingPistol = frame({},exchange);
        exchange.equipTransitionProgress = 0.50F;
        const auto storedPistol = frame({},exchange);
        exchange.equipTransitionProgress = 0.80F;
        const auto drawingCarbine = frame({},exchange);
        passed &= stowingPistol != storedPistol
            && drawingCarbine != storedPistol
            && stowingPistol != drawingCarbine;
        if (capture && width == 1280 && !potato && fov == 60.0F) {
            save("equip_stow_pistol",stowingPistol);
            save("equip_exchange",storedPistol);
            save("equip_draw_carbine",drawingCarbine);
            for (const auto& [name, role] : std::array{
                     std::pair{"draw_pistol", HudWeaponRole::Pistol},
                     std::pair{"draw_knife", HudWeaponRole::Knife},
                     std::pair{"draw_sniper", HudWeaponRole::Sniper}}) {
                WeaponViewmodelRenderData drawn{
                    .visible = true, .role = role, .carryMotion = 0.55F};
                save(name,frame({},drawn));
            }
            WeaponViewmodelRenderData drawnGrenade{
                .visible = true, .grenadeSelected = true,
                .role = HudWeaponRole::Knife, .carryMotion = 0.55F};
            save("draw_grenade",frame({},drawnGrenade));
        }
        weapon.role = HudWeaponRole::Sniper; weapon.aimStrength = 1;
        passed &= frame({},weapon) != armed;
        hud.mainMenu = true;
        const auto menu = frame();
        body.visible = false;
        passed &= menu == frame();
    }
    if (!passed) std::cerr << "Player body failed pose/occlusion/FOV/low-spec pixel checks\n";
    else std::cout << "Player body: " << (exosuit ? "exosuit preview"
        : preview ? "seven draws, Blender torso and legs"
        : "four draws, 2096 triangles") << ", world-depth and pose pixels checked\n";
    return passed;
}
} // namespace
