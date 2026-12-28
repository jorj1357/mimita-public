// 08 15 2026, 12 00
/* purpose
* Registers terminal commands to control the body-aim animation live: toggle it,
* set a limb's pitch/yaw/roll gain per axis, reload config/aimbody.json, and
* dump the active config plus whether the animation applied it last frame.
* Writes straight into AimBodyConfig so changes apply immediately and hot-reload
* still works from the JSON file.
* Does NOT own the animation math, the pose pipeline, or firing logic.
*/
// 2026-11-28T21:45Z M1 build revision: force the animation editor command wiring
// into a fresh whole-game revision after generation 835 no-op'd without compiling it.

#include "entities/aim-commands.h"
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <glm/glm.hpp>

#include "devtools/terminal.h"
#include "entities/aimbody-config.h"
#include "entities/player.h"
#include "entities/player-avatar-animations.h"
#include "entities/rig-joint-authoring.h"
#include "mapeditor/animation-curve.h"
#include "mapeditor/map-editor.h"
#include "debug/structured-log.h"
#include "terminal/terminal-state.h"

namespace {

void dumpAimbody()
{
    const AimBodyConfig& ab = AimBodyConfig::instance();
    std::string s = "[AIMBODY] enabled=" + std::string(ab.enabled() ? "1" : "0") +
        " applied_last_frame=" + std::string(ab.appliedLastFrame() ? "1" : "0") +
        " look_pitch=" + std::to_string(ab.lastLookPitch());
    Terminal::instance().addLog(s);
    for (const auto& [name, limb] : ab.limbs())
        Terminal::instance().addLog(
            "  " + name + "  pitch=" + std::to_string(limb.pitch) +
            "  yaw=" + std::to_string(limb.yaw) +
            "  roll=" + std::to_string(limb.roll));
}

} // namespace

void registerAimCommands()
{
    Terminal::instance().registerCommand({
        "body_aim", "Toggle limbs following the camera look pitch",
        "body_aim <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                dumpAimbody();
                return;
            }
            AimBodyConfig::instance().setEnabled(args[0] != "0");
            dumpAimbody();
        }
    }, "2026-08-15", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "aim_pitch", "Set a limb's pitch gain (degrees of tilt per degree of look)",
        "aim_pitch <head|torso|leftArm|rightArm|leftLeg|rightLeg> <0-2>",
        [](const std::vector<std::string>& args) {
            if (args.size() != 2) {
                Terminal::instance().addLog("[ERROR] Usage: aim_pitch <limb> <0-2>");
                return;
            }
            const float v = std::clamp(std::strtof(args[1].c_str(), nullptr), 0.0f, 2.0f);
            AimBodyConfig::instance().setLimbPitch(args[0], v);
            dumpAimbody();
        }
    }, "2026-08-15", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "aim_roll", "Set a limb's roll gain (degrees of sideways tilt per degree of look)",
        "aim_roll <head|torso|leftArm|rightArm|leftLeg|rightLeg> <value>",
        [](const std::vector<std::string>& args) {
            if (args.size() != 2) {
                Terminal::instance().addLog("[ERROR] Usage: aim_roll <limb> <value>");
                return;
            }
            const float v = std::clamp(std::strtof(args[1].c_str(), nullptr), -2.0f, 2.0f);
            AimBodyConfig::instance().setLimbRoll(args[0], v);
            dumpAimbody();
        }
    }, "2026-08-15", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "aim_yaw", "Set a limb's yaw gain (degrees of turn per degree of look)",
        "aim_yaw <head|torso|leftArm|rightArm|leftLeg|rightLeg> <value>",
        [](const std::vector<std::string>& args) {
            if (args.size() != 2) {
                Terminal::instance().addLog("[ERROR] Usage: aim_yaw <limb> <value>");
                return;
            }
            const float v = std::clamp(std::strtof(args[1].c_str(), nullptr), -2.0f, 2.0f);
            AimBodyConfig::instance().setLimbYaw(args[0], v);
            dumpAimbody();
        }
    }, "2026-08-15", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "aimbody_dump", "Show active aimbody config and whether it applied last frame",
        "aimbody_dump",
        [](const std::vector<std::string>&) { dumpAimbody(); }
    }, "2026-08-15", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "aimbody_reload", "Reload config/aimbody.json",
        "aimbody_reload",
        [](const std::vector<std::string>&) {
            Terminal::instance().addLog(AimBodyConfig::instance().reload()
                ? "[AIMBODY] reloaded" : "[ERROR] aimbody reload failed");
            dumpAimbody();
        }
    }, "2026-08-15", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_root_mode",
        "Set the procedural limb translation mode: 1=as authored, 2=soft tether",
        "anim_root_mode <1|2|config>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[ANIM] root_translation_mode=" +
                    std::to_string(animationRootTranslationMode()));
                return;
            }
            int mode = 0;
            const bool useConfig = args[0] == "config";
            if (useConfig) {
                setAnimationRootTranslationModeOverride(0);
                mode = animationRootTranslationMode();
            } else {
                try { mode = std::stoi(args[0]); } catch (...) { mode = 0; }
                if (mode != 1 && mode != 2) {
                    Terminal::instance().addLog(
                        "[ANIM] usage: anim_root_mode <1|2|config>");
                    return;
                }
                setAnimationRootTranslationModeOverride(mode);
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.root_mode.changed", "animation-tether",
                "procedural root translation mode changed", 0,
                nlohmann::json{
                    {"mode", animationRootTranslationMode()},
                    {"override", !useConfig}});
            Terminal::instance().addLog(
                "[ANIM] root_translation_mode=" +
                std::to_string(animationRootTranslationMode()));
        }
    }, "2026-11-26", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_tether",
        "Set one limb's tether budget in metres, or clear it",
        "anim_tether <torso|head|leftArm|rightArm|leftLeg|rightLeg> <metres|clear>",
        [](const std::vector<std::string>& args) {
            if (args.size() != 2) {
                Terminal::instance().addLog(
                    "[ANIM] usage: anim_tether <part> <metres|clear>");
                return;
            }
            const bool clear = args[1] == "clear";
            float meters = -1.0f;
            if (!clear) {
                meters = std::strtof(args[1].c_str(), nullptr);
                if (!std::isfinite(meters) || meters < 0.0f) {
                    Terminal::instance().addLog(
                        "[ANIM] budget must be a finite value >= 0");
                    return;
                }
            }
            setAnimationTetherBudgetOverride(args[0], meters);
            const float applied = animationTetherBudget(args[0]);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.tether.budget", "animation-tether",
                "limb tether budget changed", 0,
                nlohmann::json{
                    {"part", args[0]}, {"budget", applied},
                    {"cleared", clear}, {"mode",
                        animationRootTranslationMode()}});
            Terminal::instance().addLog(
                "[ANIM] tether " + args[0] + "=" + std::to_string(applied));
        }
    }, "2026-11-26", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_tether_probe",
        "Emit tether settings and start per-second tether evidence for the local player",
        "anim_tether_probe",
        [](const std::vector<std::string>&) {
            const std::string actor = THE_PLAYER.username;
            setAnimationTetherDiagnosticActor(actor);
            const auto& s = animationRuntimeSettings();
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.tether.settings", "animation-tether",
                "tether proof started for local actor", 0,
                nlohmann::json{
                    {"actor", actor},
                    {"mode", animationRootTranslationMode()},
                    {"torso", animationTetherBudget("torso")},
                    {"head", animationTetherBudget("head")},
                    {"leftArm", animationTetherBudget("leftArm")},
                    {"rightArm", animationTetherBudget("rightArm")},
                    {"leftLeg", animationTetherBudget("leftLeg")},
                    {"rightLeg", animationTetherBudget("rightLeg")},
                    {"soft_saturation", "tanh"},
                    {"json_mode", s.rootTranslationMode}});
            Terminal::instance().addLog(
                "[ANIM] tether probe actor=" + actor +
                " mode=" + std::to_string(animationRootTranslationMode()));
        }
    }, "2026-11-26", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_lead_probe",
        "Start per-second grounded lead-foot evidence for the local player or a named actor",
        "anim_lead_probe [actor]",
        [](const std::vector<std::string>& args) {
            const std::string actor = args.empty() ? THE_PLAYER.username
                                                   : args[0];
            if (actor.empty()) {
                Terminal::instance().addLog(
                    "[ANIM] lead probe needs a local player or actor name");
                return;
            }
            setAnimationTetherDiagnosticActor(actor);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.lead.settings", "animation-lead",
                "lead-foot proof started for actor", 0,
                nlohmann::json{{"actor", actor}});
            Terminal::instance().addLog(
                "[ANIM] lead probe actor=" + actor);
        }
    }, "2026-12-03", CommandCategory::Player);

    // ── Animation editor backend (2026-11-27) ─────────────────────
    // GUI/stateful editor is the next layer; these commands are the stable
    // surface: list numbered clips, play/loop, stop, scrub a tick, choose gizmo.
    Terminal::instance().registerCommand({
        "anim_editor",
        "Toggle the animation editor preview surface (terminal backend)",
        "anim_editor [0|1]",
        [](const std::vector<std::string>& args) {
            const bool want = args.empty()
                ? !MapEditor::instance().animationOpen()
                : args[0] != "0";
            const bool active = MapEditor::instance().setAnimationOpen(want);
            Terminal::instance().addLog(std::string("[ANIM] editor ") +
                (active ? "ON" : "OFF") + " (map editor animation tab)");
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.editor", THE_PLAYER.avatarName(),
                "animation editor toggle", 0,
                {{"command", "toggle"}, {"active", active}});
        }
    }, "2026-11-27", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_target",
        "Select the animation editor target actor (local player or avatar preview)",
        "anim_target [local|preview]",
        [](const std::vector<std::string>& args) {
            const bool wantPreview = args.empty()
                ? !MapEditor::instance().animationTargetIsPreview()
                : (args[0] == "preview" || args[0] == "1" || args[0] == "avatar");
            const bool ok = MapEditor::instance().setAnimationTargetPreview(wantPreview);
            Terminal::instance().addLog(std::string("[ANIM] target ") +
                (ok ? (wantPreview ? "preview" : "local") : "failed"));
        }
    }, "2026-11-29", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_list",
        "List the local avatar animation clips by stable number and id",
        "anim_list",
        [](const std::vector<std::string>&) {
            const AvatarAnimationSet* set =
                AvatarAnimationRegistry::instance().getAnimationSet(
                    THE_PLAYER.avatarName());
            std::vector<std::string> ids;
            if (set) {
                ids.reserve(set->clips.size());
                for (const auto& entry : set->clips) ids.push_back(entry.first);
            }
            std::sort(ids.begin(), ids.end());
            if (ids.empty()) {
                Terminal::instance().addLog("[ANIM] no clips for avatar " +
                    THE_PLAYER.avatarName());
                return;
            }
            for (std::size_t i = 0; i < ids.size(); ++i)
                Terminal::instance().addLog("[ANIM] " + std::to_string(i + 1) +
                    "  " + ids[i]);
        }
    }, "2026-11-27", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_play",
        "Play/loop a local avatar animation by number or clip id",
        "anim_play <number|clip> [loop 0|1]",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[ANIM] usage: anim_play <number|clip> [loop 0|1]");
                return;
            }
            const AvatarAnimationSet* set =
                AvatarAnimationRegistry::instance().getAnimationSet(
                    THE_PLAYER.avatarName());
            std::string clip = args[0];
            if (set && !clip.empty() &&
                std::all_of(clip.begin(), clip.end(),
                    [](unsigned char c) { return std::isdigit(c) != 0; })) {
                std::vector<std::string> ids;
                for (const auto& entry : set->clips) ids.push_back(entry.first);
                std::sort(ids.begin(), ids.end());
                const int index = std::atoi(clip.c_str());
                if (index < 1 || index > (int)ids.size()) {
                    Terminal::instance().addLog("[ANIM] index out of range");
                    return;
                }
                clip = ids[(std::size_t)index - 1];
            }
            const bool loop = args.size() < 2 || args[1] != "0";
            MapEditor::instance().animationPlay(clip, loop);
            Terminal::instance().addLog("[ANIM] play " + clip +
                (loop ? " loop" : " once"));
        }
    }, "2026-11-27", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_stop",
        "Stop the animation editor preview",
        "anim_stop",
        [](const std::vector<std::string>&) {
            MapEditor::instance().animationStop();
            Terminal::instance().addLog("[ANIM] stop");
        }
    }, "2026-11-27", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_scrub",
        "Scrub the current preview clip to a tick",
        "anim_scrub <tick>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[ANIM] usage: anim_scrub <tick>");
                return;
            }
            const int tick = std::max(0, std::atoi(args[0].c_str()));
            const std::string clip = MapEditor::instance().animationClip();
            if (clip.empty()) {
                Terminal::instance().addLog("[ANIM] scrub: play a clip first");
                return;
            }
            MapEditor::instance().animationScrub(tick);
            Terminal::instance().addLog("[ANIM] scrub " + clip +
                " tick " + std::to_string(tick));
        }
    }, "2026-11-27", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_pause",
        "Pause the animation editor preview transport",
        "anim_pause",
        [](const std::vector<std::string>&) {
            const bool ok = MapEditor::instance().animationPause();
            Terminal::instance().addLog(ok ? "[ANIM] paused" : "[ANIM] pause: no clip");
        }
    }, "2026-12-22", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_resume",
        "Resume the paused animation editor preview transport",
        "anim_resume",
        [](const std::vector<std::string>&) {
            const bool ok = MapEditor::instance().animationResume();
            Terminal::instance().addLog(ok ? "[ANIM] resumed" : "[ANIM] resume: no clip");
        }
    }, "2026-12-22", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_speed",
        "Set animation editor preview transport speed (-8..8)",
        "anim_speed <multiplier>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[ANIM] usage: anim_speed <multiplier>");
                return;
            }
            const float speed = std::atof(args[0].c_str());
            const bool ok = MapEditor::instance().animationSetSpeed(speed);
            Terminal::instance().addLog(ok
                ? "[ANIM] speed " + std::to_string(MapEditor::instance().animationTransportSpeed())
                : "[ANIM] speed rejected (finite non-zero -8..8 required)");
        }
    }, "2026-12-22", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_step",
        "Step the animation editor preview transport by ticks",
        "anim_step <ticks>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[ANIM] usage: anim_step <ticks>");
                return;
            }
            const int ticks = std::atoi(args[0].c_str());
            const bool ok = MapEditor::instance().animationStep(ticks);
            Terminal::instance().addLog(ok
                ? "[ANIM] step " + std::to_string(ticks)
                : "[ANIM] step: no clip");
        }
    }, "2026-12-22", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_autokey",
        "Toggle animation editor auto-key for viewport/nudge edits",
        "anim_autokey [0|1]",
        [](const std::vector<std::string>& args) {
            const bool want = args.empty()
                ? !MapEditor::instance().animationAutoKey()
                : args[0] != "0";
            if (MapEditor::instance().animationAutoKey() != want)
                MapEditor::instance().animationToggleAutoKey();
            Terminal::instance().addLog(std::string("[ANIM] auto-key ") +
                (MapEditor::instance().animationAutoKey() ? "ON" : "OFF"));
        }
    }, "2026-12-22", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_part",
        "Select the animation edit part (name) or cycle next/prev",
        "anim_part <name|next|prev>",
        [](const std::vector<std::string>& args) {
            const std::string arg = args.empty() ? "next" : args[0];
            bool ok = false;
            if (arg == "next")
                ok = MapEditor::instance().animationNextPart(1);
            else if (arg == "prev")
                ok = MapEditor::instance().animationNextPart(-1);
            else
                ok = MapEditor::instance().animationSelectPart(arg);
            Terminal::instance().addLog(std::string("[ANIM] part ") +
                (ok ? MapEditor::instance().animationPart() : "not found"));
        }
    }, "2026-11-28", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_key",
        "Add or refresh an override keyframe for the selected part and tick",
        "anim_key",
        [](const std::vector<std::string>&) {
            if (!MapEditor::instance().animationKeyPart()) {
                Terminal::instance().addLog("[ANIM] key: open a clip first");
                return;
            }
            Terminal::instance().addLog("[ANIM] key " +
                MapEditor::instance().animationPart());
        }
    }, "2026-11-28", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_dense",
        "Bake one override key per tick for the selected part from the base clip",
        "anim_dense",
        [](const std::vector<std::string>&) {
            if (!MapEditor::instance().animationDenseKeys()) {
                Terminal::instance().addLog("[ANIM] dense: open a clip first");
                return;
            }
            Terminal::instance().addLog("[ANIM] dense keys " +
                MapEditor::instance().animationPart());
        }
    }, "2026-11-30", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_nudge",
        "Nudge an override channel at the selected tick",
        "anim_nudge <rotation|translation|scale> <x|y|z> <delta>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 3) {
                Terminal::instance().addLog(
                    "[ANIM] usage: anim_nudge <rotation|translation|scale> <x|y|z> <delta>");
                return;
            }
            const float delta = std::atof(args[2].c_str());
            if (!MapEditor::instance().animationNudge(args[0], args[1], delta)) {
                Terminal::instance().addLog("[ANIM] nudge: invalid channel/axis or no clip");
                return;
            }
            Terminal::instance().addLog("[ANIM] nudge " + args[0] + " " + args[1] +
                " " + std::to_string(delta));
        }
    }, "2026-11-28", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_save",
        "Save the current editable clip override",
        "anim_save",
        [](const std::vector<std::string>&) {
            if (!MapEditor::instance().animationSave())
                Terminal::instance().addLog("[ANIM] save failed");
        }
    }, "2026-11-28", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_reload",
        "Reload the current clip override from disk",
        "anim_reload",
        [](const std::vector<std::string>&) {
            MapEditor::instance().animationReload();
        }
    }, "2026-11-28", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_new",
        "Create a standalone authored animation clip for the preview avatar",
        "anim_new <clip> [duration_ticks=60] [loop 0|1]",
        [](const std::vector<std::string>& args) {
            if (args.empty() || args.size() > 3) {
                Terminal::instance().addLog(
                    "[ANIM] usage: anim_new <clip> [duration_ticks] [loop 0|1]");
                return;
            }
            const int duration = args.size() >= 2
                ? std::atoi(args[1].c_str()) : 60;
            const bool loop = args.size() < 3 || args[2] != "0";
            const bool ok = MapEditor::instance().animationNewClip(
                args[0], duration, loop);
            Terminal::instance().addLog(ok
                ? "[ANIM] created standalone clip " + args[0]
                : "[ANIM] new clip rejected");
        }
    }, "2026-12-22", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_assign",
        "Assign a clip id to the selected authored actor's NpcPreset animation",
        "anim_assign [clip]",
        [](const std::vector<std::string>& args) {
            const std::string clip = args.empty() ? std::string() : args[0];
            const bool ok = MapEditor::instance().animationAssignClip(clip);
            Terminal::instance().addLog(ok
                ? "[ANIM] assigned clip to authored actor preset"
                : "[ANIM] clip assignment rejected");
        }
    }, "2026-12-22", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "attack_edit",
        "Select or create an attack timeline draft for the preview avatar",
        "attack_edit <attack_id>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[ATTACK] usage: attack_edit <attack_id>");
                return;
            }
            if (!MapEditor::instance().attackEditorSelect(args[0])) {
                Terminal::instance().addLog(
                    "[ATTACK] select an animation target first");
                return;
            }
            Terminal::instance().addLog(
                "[ATTACK] " + MapEditor::instance().attackStatus());
        }
    }, "2026-11-30", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "attack_phase",
        "Set an attack phase tick count (windup/active/recovery/return)",
        "attack_phase <phase> <ticks>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) {
                Terminal::instance().addLog(
                    "[ATTACK] usage: attack_phase <windup|active|recovery|return> <ticks>");
                return;
            }
            if (!MapEditor::instance().attackSetPhase(
                    args[0], std::atoi(args[1].c_str()))) {
                Terminal::instance().addLog("[ATTACK] phase set failed");
                return;
            }
            Terminal::instance().addLog("[ATTACK] phase " + args[0] + "=" +
                                        args[1]);
        }
    }, "2026-11-30", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "attack_sphere_add",
        "Add an active sphere track to the attack timeline",
        "attack_sphere_add <sphere_id>",
        [](const std::vector<std::string>& args) {
            if (args.empty() ||
                !MapEditor::instance().attackAddSphere(args[0])) {
                Terminal::instance().addLog(
                    "[ATTACK] usage: attack_sphere_add <id> (unique, <=32)");
                return;
            }
            Terminal::instance().addLog("[ATTACK] sphere " + args[0]);
        }
    }, "2026-11-30", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "attack_sphere_center",
        "Set an attack sphere centre (actor-relative metres)",
        "attack_sphere_center <id> <x> <y> <z>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 4) {
                Terminal::instance().addLog(
                    "[ATTACK] usage: attack_sphere_center <id> <x> <y> <z>");
                return;
            }
            const glm::vec3 center(std::atof(args[1].c_str()),
                                   std::atof(args[2].c_str()),
                                   std::atof(args[3].c_str()));
            MapEditor::instance().attackSetSphereCenter(args[0], center);
        }
    }, "2026-11-30", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "attack_sphere_radius",
        "Set an attack sphere radius",
        "attack_sphere_radius <id> <radius>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) {
                Terminal::instance().addLog(
                    "[ATTACK] usage: attack_sphere_radius <id> <radius>");
                return;
            }
            MapEditor::instance().attackSetSphereRadius(
                args[0], (float)std::atof(args[1].c_str()));
        }
    }, "2026-11-30", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "attack_sphere_window",
        "Set an attack sphere active-phase window (start end, -1 = full)",
        "attack_sphere_window <id> <start> <end>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 3) {
                Terminal::instance().addLog(
                    "[ATTACK] usage: attack_sphere_window <id> <start> <end>");
                return;
            }
            MapEditor::instance().attackSetSphereWindow(
                args[0], std::atoi(args[1].c_str()),
                std::atoi(args[2].c_str()));
        }
    }, "2026-11-30", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "attack_sphere_remove",
        "Remove an attack sphere track",
        "attack_sphere_remove <id>",
        [](const std::vector<std::string>& args) {
            if (!args.empty())
                MapEditor::instance().attackRemoveSphere(args[0]);
        }
    }, "2026-11-30", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "attack_save",
        "Save the attack timeline to config/attacks/<avatar>/<id>.json",
        "attack_save",
        [](const std::vector<std::string>&) {
            if (!MapEditor::instance().attackSave())
                Terminal::instance().addLog(
                    "[ATTACK] " + MapEditor::instance().attackStatus());
            else
                Terminal::instance().addLog(
                    "[ATTACK] " + MapEditor::instance().attackStatus());
        }
    }, "2026-11-30", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "attack_reload",
        "Reload the attack timeline from disk",
        "attack_reload",
        [](const std::vector<std::string>&) {
            MapEditor::instance().attackReload();
            Terminal::instance().addLog(
                "[ATTACK] " + MapEditor::instance().attackStatus());
        }
    }, "2026-11-30", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_undo",
        "Undo the last animation override edit",
        "anim_undo",
        [](const std::vector<std::string>&) {
            if (!MapEditor::instance().animationUndo())
                Terminal::instance().addLog("[ANIM] undo: nothing to undo");
        }
    }, "2026-11-28", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_redo",
        "Redo the last animation override edit",
        "anim_redo",
        [](const std::vector<std::string>&) {
            if (!MapEditor::instance().animationRedo())
                Terminal::instance().addLog("[ANIM] redo: nothing to redo");
        }
    }, "2026-11-28", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_mode",
        "Select the animation editor gizmo mode",
        "anim_mode <move|rotate|scale>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[ANIM] usage: anim_mode <move|rotate|scale>");
                return;
            }
            const std::string& mode = args[0];
            const int key = mode == "move" ? 2 : mode == "scale" ? 3 :
                            mode == "rotate" ? 4 : 1;
            MapEditor::instance().setEditorGizmoMode(key);
            Terminal::instance().addLog("[ANIM] gizmo " + mode);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "anim.editor", THE_PLAYER.avatarName(),
                "animation editor gizmo mode", 0,
                {{"command", "mode"}, {"mode", mode}, {"key", key}});
        }
    }, "2026-11-27", CommandCategory::Player);

    // Socket = point, torso→part line = parent link, transform axes + quad =
    // orientation/face. Live preview applies to the local player immediately;
    // rig_editor_save persists per avatar in config/rig-sockets.json.
    Terminal::instance().registerCommand({
        "rig_editor",
        "Toggle the live body-socket rig editor (point/line/face overlay)",
        "rig_editor [0|1]",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                playerRigEditorToggle(THE_PLAYER);
            } else {
                const bool want = args[0] != "0";
                if (want != playerRigEditorActive())
                    playerRigEditorToggle(THE_PLAYER);
            }
            playerRigEditorPrint(THE_PLAYER);
        }
    }, "2026-11-27", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "rig_editor_select",
        "Select a body socket for editing",
        "rig_editor_select <head|leftArm|rightArm|leftLeg|rightLeg>",
        [](const std::vector<std::string>& args) {
            if (args.size() != 1) {
                Terminal::instance().addLog(
                    "[RIG] usage: rig_editor_select <head|leftArm|rightArm|leftLeg|rightLeg>");
                return;
            }
            playerRigEditorSelect(THE_PLAYER, args[0]);
        }
    }, "2026-11-27", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "rig_editor_move",
        "Move the selected socket in torso space (metres)",
        "rig_editor_move <dx> <dy> <dz>",
        [](const std::vector<std::string>& args) {
            if (args.size() != 3) {
                Terminal::instance().addLog("[RIG] usage: rig_editor_move <dx> <dy> <dz>");
                return;
            }
            playerRigEditorNudge(THE_PLAYER,
                glm::vec3(std::strtof(args[0].c_str(), nullptr),
                          std::strtof(args[1].c_str(), nullptr),
                          std::strtof(args[2].c_str(), nullptr)));
            playerRigEditorPrint(THE_PLAYER);
        }
    }, "2026-11-27", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "rig_editor_rot",
        "Rotate the selected socket about its point (degrees, XYZ)",
        "rig_editor_rot <rx> <ry> <rz>",
        [](const std::vector<std::string>& args) {
            if (args.size() != 3) {
                Terminal::instance().addLog("[RIG] usage: rig_editor_rot <rx> <ry> <rz>");
                return;
            }
            playerRigEditorRotate(THE_PLAYER,
                glm::vec3(std::strtof(args[0].c_str(), nullptr),
                          std::strtof(args[1].c_str(), nullptr),
                          std::strtof(args[2].c_str(), nullptr)));
            playerRigEditorPrint(THE_PLAYER);
        }
    }, "2026-11-27", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "rig_editor_save",
        "Save the current body sockets for this avatar/model",
        "rig_editor_save",
        [](const std::vector<std::string>&) {
            playerRigEditorSave(THE_PLAYER);
        }
    }, "2026-11-27", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "rig_editor_reset",
        "Restore the selected-model sockets (discard live edits)",
        "rig_editor_reset",
        [](const std::vector<std::string>&) {
            playerRigEditorReset(THE_PLAYER);
            playerRigEditorPrint(THE_PLAYER);
        }
    }, "2026-11-27", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "rig_editor_add",
        "Create and persist a custom rig joint under an existing skeleton node",
        "rig_editor_add <name> <parent> <dx> <dy> <dz> [rx ry rz]",
        [](const std::vector<std::string>& args) {
            if (args.size() < 5) {
                Terminal::instance().addLog(
                    "[RIG] usage: rig_editor_add <name> <parent> <dx> <dy> <dz> [rx ry rz]");
                return;
            }
            auto parseFloat = [](const std::string& text, float& out) {
                char* end = nullptr;
                const float value = std::strtof(text.c_str(), &end);
                if (end == text.c_str() || !std::isfinite(value)) return false;
                out = value;
                return true;
            };
            glm::vec3 offset(0.0f), rotation(0.0f);
            if (!parseFloat(args[2], offset.x) || !parseFloat(args[3], offset.y) ||
                !parseFloat(args[4], offset.z)) {
                Terminal::instance().addLog("[RIG] invalid joint offset");
                return;
            }
            if (args.size() >= 8) {
                if (!parseFloat(args[5], rotation.x) ||
                    !parseFloat(args[6], rotation.y) ||
                    !parseFloat(args[7], rotation.z)) {
                    Terminal::instance().addLog("[RIG] invalid joint rotation");
                    return;
                }
            }
            std::string error;
            if (!playerRigEditorAddJoint(THE_PLAYER, args[0], args[1], offset,
                                         rotation, error))
                Terminal::instance().addLog("[RIG] add joint rejected: " + error);
            else
                playerRigEditorPrint(THE_PLAYER);
        }
    }, "2026-12-22", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "rig_editor_parent",
        "Reparent a custom rig joint under another skeleton node",
        "rig_editor_parent <joint> <parent>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) {
                Terminal::instance().addLog(
                    "[RIG] usage: rig_editor_parent <joint> <parent>");
                return;
            }
            std::string error;
            if (!playerRigEditorReparentJoint(THE_PLAYER, args[0], args[1],
                                              error))
                Terminal::instance().addLog(
                    "[RIG] reparent rejected: " + error);
        }
    }, "2026-12-23", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "rig_editor_bind",
        "Bind a rigid or weighted multi-joint box mesh to a custom rig joint",
        "rig_editor_bind <joint> box <sx> <sy> <sz> [ox oy oz [bone:weight ...]]",
        [](const std::vector<std::string>& args) {
            if (args.size() < 5) {
                Terminal::instance().addLog(
                    "[RIG] usage: rig_editor_bind <joint> box <sx> <sy> <sz> [ox oy oz [bone:weight ...]]");
                return;
            }
            auto parseFloat = [](const std::string& text, float& out) {
                char* end = nullptr;
                const float value = std::strtof(text.c_str(), &end);
                if (end == text.c_str() || !std::isfinite(value)) return false;
                out = value;
                return true;
            };
            glm::vec3 size(0.18f), offset(0.0f);
            if (!parseFloat(args[2], size.x) || !parseFloat(args[3], size.y) ||
                !parseFloat(args[4], size.z)) {
                Terminal::instance().addLog("[RIG] invalid mesh size");
                return;
            }
            if (args.size() >= 8) {
                if (!parseFloat(args[5], offset.x) ||
                    !parseFloat(args[6], offset.y) ||
                    !parseFloat(args[7], offset.z)) {
                    Terminal::instance().addLog("[RIG] invalid mesh offset");
                    return;
                }
            }
            std::vector<std::pair<std::string, float>> weights;
            for (size_t i = 8; i < args.size(); ++i) {
                const std::string& token = args[i];
                const size_t colon = token.find(':');
                const std::string bone = colon == std::string::npos
                    ? token : token.substr(0, colon);
                float strength = 1.0f;
                if (colon != std::string::npos) {
                    if (!parseFloat(token.substr(colon + 1), strength)) {
                        Terminal::instance().addLog(
                            "[RIG] invalid weight token " + token);
                        return;
                    }
                }
                if (bone.empty()) {
                    Terminal::instance().addLog("[RIG] empty weight bone");
                    return;
                }
                weights.emplace_back(bone, strength);
            }
            std::string error;
            const bool ok = weights.empty()
                ? playerRigEditorBindJointMesh(THE_PLAYER, args[0], args[1],
                                               size, offset, error)
                : playerRigEditorBindJointMeshWeighted(
                      THE_PLAYER, args[0], args[1], size, offset, weights,
                      error);
            if (!ok)
                Terminal::instance().addLog("[RIG] bind rejected: " + error);
        }
    }, "2026-12-23", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "rig_editor_bind_clear",
        "Clear a custom rig joint's bound mesh",
        "rig_editor_bind_clear <joint>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[RIG] usage: rig_editor_bind_clear <joint>");
                return;
            }
            std::string error;
            if (!playerRigEditorClearJointMesh(THE_PLAYER, args[0], error))
                Terminal::instance().addLog("[RIG] clear rejected: " + error);
        }
    }, "2026-12-23", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "rig_editor_probe",
        "Sample a named skeleton node pose and bound mesh world center",
        "rig_editor_probe <joint>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[RIG] usage: rig_editor_probe <joint>");
                return;
            }
            playerRigEditorProbe(THE_PLAYER, args[0]);
        }
    }, "2026-12-23", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_phase_preview",
        "Scrub the animation editor to an authored attack phase for preview",
        "anim_phase_preview <windup|active|recovery|return>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[ANIM] usage: anim_phase_preview <windup|active|recovery|return>");
                return;
            }
            MapEditor& editor = MapEditor::instance();
            if (!editor.attackEditorActive()) {
                Terminal::instance().addLog(
                    "[ANIM] phase preview needs attack_edit <id> first");
                return;
            }
            const MimitaAttack::Definition& def = editor.attackDraft();
            const MimitaAttack::PhaseTicks& ph = def.phases;
            const std::string& phase = args[0];
            int tick = 0;
            int start = 0;
            int length = 0;
            if (phase == "windup") {
                start = 0; length = ph.windup;
                tick = length > 0 ? length / 2 : 0;
            } else if (phase == "active") {
                start = ph.windup; length = std::max(1, ph.active);
                tick = start + std::max(0, (length - 1) / 2);
            } else if (phase == "recovery") {
                start = ph.windup + ph.active; length = ph.recovery;
                tick = start + length / 2;
            } else if (phase == "return") {
                start = ph.windup + ph.active + ph.recovery;
                length = ph.returnTicks;
                tick = start + length / 2;
            } else {
                Terminal::instance().addLog(
                    "[ANIM] phase must be windup|active|recovery|return");
                return;
            }
            if (!editor.animationScrub(tick)) {
                Terminal::instance().addLog(
                    "[ANIM] phase preview needs an active animation clip");
                return;
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Animation, StructuredLevel::Important,
                "anim.editor.phase.preview", def.id,
                "attack phase preview scrubbed on animation editor", 0,
                nlohmann::json{{"clip", editor.animationClip()},
                               {"attack", def.id},
                               {"avatar", def.avatar},
                               {"phase", phase},
                               {"tick", tick},
                               {"phase_start", start},
                               {"phase_length", length},
                               {"total_ticks", ph.total()},
                               {"spheres", def.spheres.size()},
                               {"damage_authority", false}},
                __FILE__, __LINE__, __FUNCTION__);
            Terminal::instance().addLog(
                "[ANIM] phase preview " + phase + " tick=" +
                std::to_string(tick));
        }
    }, "2026-12-22", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_marker",
        "Add, rename, retime, or delete a timeline marker on the edited clip",
        "anim_marker <add <name> [tick]|delete <name>|rename <old> <new>|move <name> <tick>>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) {
                Terminal::instance().addLog(
                    "[ANIM] usage: anim_marker <add|delete|rename|move> ...");
                return;
            }
            MapEditor& editor = MapEditor::instance();
            const std::string& sub = args[0];
            bool ok = false;
            if (sub == "add" && args.size() >= 2)
                ok = editor.animationAddMarker(
                    args[1], args.size() >= 3 ? std::atoi(args[2].c_str()) : -1);
            else if (sub == "delete" && args.size() >= 2)
                ok = editor.animationDeleteMarker(args[1]);
            else if (sub == "rename" && args.size() >= 3)
                ok = editor.animationRenameMarker(args[1], args[2]);
            else if (sub == "move" && args.size() >= 3)
                ok = editor.animationMoveMarker(args[1],
                                                std::atoi(args[2].c_str()));
            Terminal::instance().addLog(std::string("[ANIM] marker ") +
                                        (ok ? "ok" : "rejected"));
        }
    }, "2026-12-22", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_key_select",
        "Select a timeline keyframe tick for the current part",
        "anim_key_select <tick>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[ANIM] usage: anim_key_select <tick>");
                return;
            }
            const bool ok = MapEditor::instance().animationSelectKey(
                std::atoi(args[0].c_str()));
            Terminal::instance().addLog(std::string("[ANIM] key select ") +
                                        (ok ? "ok" : "no key at tick"));
        }
    }, "2026-12-22", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_key_move",
        "Move a keyframe on the current part to another tick",
        "anim_key_move <from_tick> <to_tick>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) {
                Terminal::instance().addLog(
                    "[ANIM] usage: anim_key_move <from> <to>");
                return;
            }
            const bool ok = MapEditor::instance().animationMoveKey(
                std::atoi(args[0].c_str()), std::atoi(args[1].c_str()));
            Terminal::instance().addLog(std::string("[ANIM] key move ") +
                                        (ok ? "ok" : "rejected"));
        }
    }, "2026-12-22", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_key_interp",
        "Set interpolation for a keyframe (selected/current tick) or new keys",
        "anim_key_interp <linear|smooth|ease_in|ease_out|ease_in_out|step> [tick]",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[ANIM] usage: anim_key_interp <interp> [tick]");
                return;
            }
            const bool ok = MapEditor::instance().animationSetKeyInterp(
                args[0], args.size() >= 2 ? std::atoi(args[1].c_str()) : -1);
            Terminal::instance().addLog(std::string("[ANIM] interp ") +
                                        (ok ? "ok" : "rejected"));
        }
    }, "2026-12-22", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_curve",
        "Select the animation timeline curve channel and axis shown in the editor",
        "anim_curve <rotation|translation|scale> <x|y|z>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) {
                Terminal::instance().addLog(
                    "[ANIM] usage: anim_curve <rotation|translation|scale> <x|y|z>");
                return;
            }
            int channel = -1;
            if (args[0] == "rotation" || args[0] == "rotate" || args[0] == "r")
                channel = 0;
            else if (args[0] == "translation" || args[0] == "position" ||
                     args[0] == "move" || args[0] == "t")
                channel = 1;
            else if (args[0] == "scale" || args[0] == "s")
                channel = 2;
            const std::string axisName =
                args[1].empty() ? std::string() : args[1].substr(0, 1);
            const int axis = axisName == "x" || axisName == "X" ? 0
                : axisName == "y" || axisName == "Y" ? 1
                : axisName == "z" || axisName == "Z" ? 2 : -1;
            if (channel < 0 || axis < 0) {
                Terminal::instance().addLog(
                    "[ANIM] usage: anim_curve <rotation|translation|scale> <x|y|z>");
                return;
            }
            AnimationCurveUi::channel() = channel;
            AnimationCurveUi::axis() = axis;
            static const char* kChannels[] = {"rotation", "translation", "scale"};
            static const char* kAxes[] = {"x", "y", "z"};
            MapEditor& editor = MapEditor::instance();
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Animation, StructuredLevel::Important,
                "anim.editor.curve.channel", kChannels[channel],
                "animation curve editor channel selected", 0,
                nlohmann::json{{"clip", editor.animationClip()},
                               {"channel", kChannels[channel]},
                               {"axis", kAxes[axis]},
                               {"channel_index", channel},
                               {"axis_index", axis}});
            Terminal::instance().addLog(
                std::string("[ANIM] curve ") + kChannels[channel] + " " +
                kAxes[axis]);
        }
    }, "2026-12-23", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "anim_key_delete",
        "Delete the keyframe at a tick (or selected/current tick) on the current part",
        "anim_key_delete [tick]",
        [](const std::vector<std::string>& args) {
            const int tick = args.empty() ? -1 : std::atoi(args[0].c_str());
            const bool ok = MapEditor::instance().animationDeleteKey(tick);
            Terminal::instance().addLog(std::string("[ANIM] key delete ") +
                                        (ok ? "ok" : "no key at tick"));
        }
    }, "2026-12-23", CommandCategory::Player);

    Terminal::instance().registerCommand({
        "rig_editor_print",
        "Print the active body socket table",
        "rig_editor_print",
        [](const std::vector<std::string>&) {
            playerRigEditorPrint(THE_PLAYER);
        }
    }, "2026-11-27", CommandCategory::Player);
}
