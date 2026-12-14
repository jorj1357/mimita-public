// R-RL-LAB-05/07/08/10/12/19/20: terminal entry point for the lab-core
// fixture self-test. This does not expose a fake physics backend to gameplay.

#include "terminal/rl-lab-commands.h"

#include <functional>
#include <sstream>
#include <string>
#include <vector>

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
}

} // namespace

void registerRlLabCommands()
{
    registerRlLabSelfTest();
    registerRlLabProductionSelfTest();
    registerRlLabRuntimeCommands();
}
