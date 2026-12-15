// R-RL-LAB-05/07/08/10/12/19/20: terminal entry point for the lab-core
// fixture self-test. This does not expose a fake physics backend to gameplay.

#include "terminal/rl-lab-commands.h"

#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "rl_lab/rl_lab_production.h"
#include "rl_lab/rl_lab_runtime_ui.h"
#include "rl_lab/rl_lab_selftest.h"

namespace {

void registerRlLabSelfTest()
{
    Terminal::instance().registerCommand({
        "rl_lab_selftest",
        "Run focused Physics Lab time/branch/checkpoint fixture checks",
        "rl_lab_selftest",
        [](const std::vector<std::string>&) {
            std::string report;
            const bool passed = rl_lab::run_lab_selftest(&report);
            std::istringstream lines(report);
            std::string line;
            int passed_checks = 0;
            int failed_checks = 0;
            while (std::getline(lines, line)) {
                if (line.empty()) {
                    continue;
                }
                Terminal::instance().addLog("[RL_LAB_SELFTEST] " + line);
                if (line.rfind("PASS ", 0) == 0) {
                    ++passed_checks;
                } else if (line.rfind("FAIL ", 0) == 0) {
                    ++failed_checks;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::General, StructuredLevel::Important,
                        "rl_lab.selftest.failed", "rl-lab-selftest", line, 0,
                        {{"line", line}}, __FILE__, __LINE__, __func__);
                }
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "rl_lab.selftest.result", "rl-lab-selftest",
                passed ? "Physics Lab core fixture self-test passed"
                       : "Physics Lab core fixture self-test failed",
                0,
                {{"result", passed ? "PASS" : "FAIL"},
                 {"passed", passed_checks},
                 {"failed", failed_checks},
                 {"fixture", "trace-double-not-production-physics"}},
                __FILE__, __LINE__, __func__);
            if (!passed) {
                Terminal::instance().addLog(
                    "[RL_LAB_SELFTEST] RESULT FAIL - see failed assertions above");
            }
        },
        "2026-12-14", CommandCategory::Debug
    });
}

void registerRlLabProductionSelfTest()
{
    Terminal::instance().registerCommand({
        "rl_lab_production_selftest",
        "Run Physics Lab mechanics checks against the real production RocketGPU solver",
        "rl_lab_production_selftest",
        [](const std::vector<std::string>&) {
            std::string report;
            const bool passed = rl_lab::run_production_lab_selftest(&report);
            std::istringstream lines(report);
            std::string line;
            int passedChecks = 0;
            int failedChecks = 0;
            while (std::getline(lines, line)) {
                if (line.empty()) {
                    continue;
                }
                Terminal::instance().addLog("[RL_LAB_PRODUCTION] " + line);
                if (line.rfind("PASS ", 0) == 0) {
                    ++passedChecks;
                } else if (line.rfind("FAIL ", 0) == 0) {
                    ++failedChecks;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::General, StructuredLevel::Important,
                        "rl_lab.production_selftest.failed", "rl-lab-production",
                        line, 0, {{"line", line}}, __FILE__, __LINE__, __func__);
                }
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "rl_lab.production_selftest.result", "rl-lab-production",
                passed ? "Physics Lab production RocketGPU mechanics self-test passed"
                       : "Physics Lab production RocketGPU mechanics self-test failed",
                0,
                {{"result", passed ? "PASS" : "FAIL"},
                 {"passed", passedChecks},
                 {"failed", failedChecks},
                 {"fixture", "none"},
                 {"solver", "production-rocketgpu-session"}},
                __FILE__, __LINE__, __func__);
            if (!passed) {
                Terminal::instance().addLog(
                    "[RL_LAB_PRODUCTION] RESULT FAIL - see failed assertions above");
            }
        },
        "2026-12-14", CommandCategory::Debug
    });
}

void registerRlLabRuntimeCommands()
{
    auto add = [](const char* name, const char* help, const char* usage,
                  std::function<void(const std::vector<std::string>&)> handler) {
        Terminal::instance().registerCommand(
            {name, help, usage, std::move(handler), "2026-12-14",
             CommandCategory::Debug});
    };
    add("rl_lab_open", "Open Physics Lab on a production RocketGPU session",
        "rl_lab_open", [](const std::vector<std::string>&) {
            const bool ok = rl_lab::openProductionLab();
            Terminal::instance().addLog(ok ? "[RL_LAB] " + rl_lab::productionLabStatus()
                                           : "[RL_LAB] open failed: " + rl_lab::productionLabStatus());
        });
    add("rl_lab_close", "Close the Physics Lab", "rl_lab_close",
        [](const std::vector<std::string>&) {
            rl_lab::closeProductionLab();
            Terminal::instance().addLog("[RL_LAB] closed");
        });
    add("rl_lab_status", "Show Physics Lab tick/branch/backend status", "rl_lab_status",
        [](const std::vector<std::string>&) {
            Terminal::instance().addLog("[RL_LAB] " + rl_lab::productionLabStatus());
        });
    add("rl_lab_play", "Start/resume production lab playback", "rl_lab_play",
        [](const std::vector<std::string>&) {
            rl_lab::productionLabPlay();
            Terminal::instance().addLog("[RL_LAB] " + rl_lab::productionLabStatus());
        });
    add("rl_lab_pause", "Pause production lab playback", "rl_lab_pause",
        [](const std::vector<std::string>&) {
            rl_lab::productionLabPause();
            Terminal::instance().addLog("[RL_LAB] " + rl_lab::productionLabStatus());
        });
    add("rl_lab_step", "Advance Physics Lab by one real RocketGPU tick", "rl_lab_step",
        [](const std::vector<std::string>&) {
            rl_lab::productionLabStep();
            Terminal::instance().addLog("[RL_LAB] " + rl_lab::productionLabStatus());
        });
    add("rl_lab_rewind", "Rewind one real solver tick (restore + resimulate)", "rl_lab_rewind",
        [](const std::vector<std::string>&) {
            rl_lab::productionLabRewind();
            Terminal::instance().addLog("[RL_LAB] " + rl_lab::productionLabStatus());
        });
    add("rl_lab_restart", "Restart the lab segment from its initial state", "rl_lab_restart",
        [](const std::vector<std::string>&) {
            rl_lab::productionLabRestart();
            Terminal::instance().addLog("[RL_LAB] " + rl_lab::productionLabStatus());
        });
    add("rl_lab_take_control", "Take Control at the current production sim tick", "rl_lab_take_control",
        [](const std::vector<std::string>&) {
            rl_lab::productionLabTakeControl();
            Terminal::instance().addLog("[RL_LAB] " + rl_lab::productionLabStatus());
        });
    add("rl_lab_speed", "Set Physics Lab playback speed 0.01..10", "rl_lab_speed <multiplier>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[RL_LAB] usage: rl_lab_speed <multiplier>");
                return;
            }
            try {
                rl_lab::productionLabSetSpeed(std::stod(args[0]));
            } catch (...) {
                Terminal::instance().addLog("[RL_LAB] invalid speed");
                return;
            }
            Terminal::instance().addLog("[RL_LAB] " + rl_lab::productionLabStatus());
        });
    add("rl_lab_ghost", "Show or hide expected-state truth ghosts", "rl_lab_ghost <on|off>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[RL_LAB] usage: rl_lab_ghost <on|off>");
                return;
            }
            const bool on = args[0] == "on" || args[0] == "1" || args[0] == "true";
            const bool off = args[0] == "off" || args[0] == "0" || args[0] == "false";
            if (!on && !off) {
                Terminal::instance().addLog("[RL_LAB] usage: rl_lab_ghost <on|off>");
                return;
            }
            rl_lab::productionLabSetGhost(on);
            Terminal::instance().addLog("[RL_LAB] " + rl_lab::productionLabStatus());
        });
    add("rl_lab_verify_package", "Replay the recorded d01 package and count exact fields vs Newton truth",
        "rl_lab_verify_package", [](const std::vector<std::string>&) {
            std::string report;
            const bool ok = rl_lab::productionLabVerifyPackage(&report);
            Terminal::instance().addLog("[RL_LAB] " + report);
            if (!ok)
                Terminal::instance().addLog("[RL_LAB] package verify failed");
        });
    add("rl_lab_fault", "Dev-only: perturb in-memory expected truth to prove divergence/auto-pause",
        "rl_lab_fault <tick> <car0|car1|ball> <field> <delta>",
        [](const std::vector<std::string>& args) {
            if (args.size() != 4) {
                Terminal::instance().addLog(
                    "[RL_LAB] usage: rl_lab_fault <tick> <car0|car1|ball> <field> <delta>");
                return;
            }
            try {
                const uint64_t tick = std::stoull(args[0]);
                const double delta = std::stod(args[3]);
                const bool ok = rl_lab::productionLabInjectFault(tick, args[1], args[2], delta);
                Terminal::instance().addLog(ok ? "[RL_LAB] fault injected"
                                               : "[RL_LAB] fault injection failed");
            } catch (...) {
                Terminal::instance().addLog("[RL_LAB] invalid fault arguments");
            }
        });
}

nlohmann::json replayCarJson(const rl_lab::CarView& car)
{
    return nlohmann::json{
        {"position", {car.position.x, car.position.y, car.position.z}},
        {"orientation", {car.orientation_xyzw[0], car.orientation_xyzw[1],
                         car.orientation_xyzw[2], car.orientation_xyzw[3]}},
        {"velocity", {car.velocity.x, car.velocity.y, car.velocity.z}},
        {"angular_velocity", {car.angular_velocity.x, car.angular_velocity.y,
                              car.angular_velocity.z}},
        {"on_ground", car.on_ground},
        {"wheel_contact", {car.wheel_contacts[0], car.wheel_contacts[1],
                           car.wheel_contacts[2], car.wheel_contacts[3]}},
        {"boost", car.boost},
        {"dodge_available", car.dodge_available}};
}

void writeReplayRow(std::ostream& out, const rl_lab::SimulationView& view)
{
    nlohmann::json cars = nlohmann::json::array();
    for (const rl_lab::CarView& car : view.cars)
        cars.push_back(replayCarJson(car));
    const rl_lab::BallView& ball = view.ball;
    nlohmann::json row{
        {"tick", view.tick},
        {"cars", std::move(cars)},
        {"ball", nlohmann::json{
            {"position", {ball.position.x, ball.position.y, ball.position.z}},
            {"orientation", {ball.orientation_xyzw[0], ball.orientation_xyzw[1],
                             ball.orientation_xyzw[2], ball.orientation_xyzw[3]}},
            {"velocity", {ball.velocity.x, ball.velocity.y, ball.velocity.z}},
            {"angular_velocity",
             {ball.angular_velocity.x, ball.angular_velocity.y,
              ball.angular_velocity.z}}}}};
    out << row.dump() << "\n";
}

void registerRlLabReplayEquiv()
{
    auto add = [](const char* name, const char* help, const char* usage,
                  std::function<void(const std::vector<std::string>&)> handler) {
        Terminal::instance().registerCommand(
            {name, help, usage, std::move(handler), "2026-12-14",
             CommandCategory::Debug});
    };
    add("rl_lab_replay_equiv",
        "Replay native full-state with recorded controls through the production lab session and write actual MiMITA states",
        "rl_lab_replay_equiv <fullstate.bin> <truth.jsonl> <actual.jsonl>",
        [](const std::vector<std::string>& args) {
            std::string error;
            uint64_t ticksDone = 0;
            std::string tick0Hash;
            std::string finalHash;
            bool ok = false;
            if (args.size() < 3) {
                error = "usage: rl_lab_replay_equiv <fullstate.bin> <truth.jsonl> <actual.jsonl>";
            } else {
                const std::string& fullStatePath = args[0];
                const std::string& truthPath = args[1];
                const std::string& actualPath = args[2];
                std::ifstream stateFile(fullStatePath,
                                        std::ios::binary | std::ios::ate);
                std::vector<uint8_t> stateBytes;
                if (!stateFile) {
                    error = "cannot open full-state: " + fullStatePath;
                } else {
                    const std::streamsize size = stateFile.tellg();
                    stateFile.seekg(0, std::ios::beg);
                    if (size <= 0) {
                        error = "empty full-state: " + fullStatePath;
                    } else {
                        stateBytes.resize(static_cast<size_t>(size));
                        stateFile.read(
                            reinterpret_cast<char*>(stateBytes.data()), size);
                        if (!stateFile) error = "cannot read full-state";
                    }
                }
                std::map<uint64_t, std::vector<rl_lab::PlayerControls>> controls;
                if (error.empty()) {
                    std::ifstream truthFile(truthPath);
                    std::string line;
                    if (!truthFile) {
                        error = "cannot open truth/controls: " + truthPath;
                    } else {
                        while (error.empty() && std::getline(truthFile, line)) {
                            if (line.find_first_not_of(" \t\r\n") ==
                                std::string::npos)
                                continue;
                            nlohmann::json row =
                                nlohmann::json::parse(line, nullptr, false);
                            if (row.is_discarded() || !row.is_object())
                                continue;
                            if (!row.contains("controls") ||
                                !row.contains("tick") ||
                                row["controls"].is_null())
                                continue;
                            const uint64_t tick =
                                row["tick"].get<uint64_t>();
                            std::vector<rl_lab::PlayerControls> cars;
                            for (const nlohmann::json& jc :
                                 row["controls"]) {
                                rl_lab::PlayerControls pc;
                                pc.throttle =
                                    jc.value("throttle", 0.0f);
                                pc.steer = jc.value("steer", 0.0f);
                                pc.pitch = jc.value("pitch", 0.0f);
                                pc.yaw = jc.value("yaw", 0.0f);
                                pc.roll = jc.value("roll", 0.0f);
                                pc.jump = jc.value("jump", false);
                                pc.boost = jc.value("boost", false);
                                pc.handbrake =
                                    jc.value("handbrake", false);
                                cars.push_back(pc);
                            }
                            if (cars.size() > rl_lab::kPlayerCount) {
                                error = "controls exceed lab player count";
                                break;
                            }
                            controls[tick] = std::move(cars);
                        }
                    }
                }
                std::unique_ptr<rl_lab::SimulationSession> session;
                if (error.empty()) {
                    session = rl_lab::createProductionRocketGpuSessionFromFullState(
                        stateBytes, &error);
                    if (!session) {
                        if (error.empty())
                            error = "production session loadFullState failed";
                    }
                }
                if (session && error.empty()) {
                    tick0Hash = session->state_hash();
                    std::ofstream out(actualPath,
                                      std::ios::trunc);
                    if (!out) {
                        error = "cannot open actual output: " + actualPath;
                    } else {
                        out << nlohmann::json{
                                   {"schema", "mimita.rl.truth.v1"},
                                   {"kind", "actual_header"},
                                   {"source", "rl_lab_replay_equiv"},
                                   {"simulation_instance",
                                    "in-game-production"},
                                   {"backend", session->backend_label()},
                                   {"tick_rate_hz", 120}}
                                   .dump()
                            << "\n";
                        writeReplayRow(out, session->view());
                        for (const auto& entry : controls) {
                            const uint64_t tick = entry.first;
                            if (session->tick() != tick) {
                                error = "controls tick mismatch: expected " +
                                        std::to_string(session->tick()) +
                                        " got " + std::to_string(tick);
                                break;
                            }
                            rl_lab::TickInputs inputs;
                            for (size_t i = 0;
                                 i < entry.second.size() &&
                                 i < rl_lab::kPlayerCount;
                                 ++i)
                                inputs.players[i] = entry.second[i];
                            rl_lab::StepResult result;
                            const rl_lab::SimulationResult status =
                                session->step(inputs, tick, &result);
                            if (!status.ok()) {
                                error = status.message.empty()
                                            ? "production step failed"
                                            : status.message;
                                break;
                            }
                            writeReplayRow(out, session->view());
                            ++ticksDone;
                        }
                        out.flush();
                        if (error.empty() && !out) {
                            error = "failed writing actual output";
                        }
                        finalHash = session->state_hash();
                    }
                }
                ok = error.empty() && session;
            }
            const std::string& actualPath =
                args.size() >= 3 ? args[2] : std::string();
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "rl_lab.replay_equiv.result", "rl-lab-replay",
                ok ? "production RocketGPU replay completed"
                   : "production RocketGPU replay failed",
                0,
                {{"ok", ok},
                 {"ticks", ticksDone},
                 {"actual_path", actualPath},
                 {"tick0_hash", tick0Hash},
                 {"final_hash", finalHash},
                 {"error", error}},
                __FILE__, __LINE__, __func__);
            Terminal::instance().addLog(
                ok ? "[RL_LAB_REPLAY] ok ticks=" + std::to_string(ticksDone)
                   : "[RL_LAB_REPLAY] failed: " + error);
        });
}

} // namespace

void registerRlLabCommands()
{
    registerRlLabSelfTest();
    registerRlLabProductionSelfTest();
    registerRlLabRuntimeCommands();
    registerRlLabReplayEquiv();
}
