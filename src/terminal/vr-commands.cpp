// VR terminal commands: `vr status`, `vr 1`, `vr 0`, `vr preference <auto|desktop>`.
#include "devtools/terminal.h"
#include "game/vr-bridge-module.h"

#include <cstddef>
#include <string>
#include <vector>

void registerVrCommands() {
    Terminal::instance().registerCommand({
        "vr", "PC VR status/enter/exit/preference",
        "vr [status|1|0|preference auto|desktop]",
        [](const std::vector<std::string>& args) {
            auto& term = Terminal::instance();
            if (!mimita::game::hostVrAvailable()) {
                term.addLog("[VR] resident VR capability unavailable");
                return;
            }
            if (args.empty() || args[0] == "status") {
                term.addLog("[VR] " + mimita::game::hostVrStatus());
                return;
            }
            if (args[0] == "1") {
                const bool ok = mimita::game::hostVrRequestEnter();
                term.addLog(ok ? "[VR] entry requested" :
                                 "[VR] entry request rejected (see vr.session.failed)");
                return;
            }
            if (args[0] == "0") {
                const bool ok = mimita::game::hostVrRequestExit();
                term.addLog(ok ? "[VR] exit requested" : "[VR] exit request failed");
                return;
            }
            if (args[0] == "preference") {
                if (args.size() < 2) {
                    term.addLog("[VR] preference=" + mimita::game::hostVrPreference());
                    return;
                }
                if (args[1] != "auto" && args[1] != "desktop") {
                    term.addLog("[ERROR] Usage: vr preference <auto|desktop>");
                    return;
                }
                if (mimita::game::hostVrSetPreference(args[1])) {
                    term.addLog("[VR] preference saved: " + args[1]);
                } else {
                    term.addLog("[ERROR] failed to save VR preference");
                }
                return;
            }
            term.addLog("[ERROR] Usage: vr [status|1|0|preference auto|desktop]");
        },
        "2026-12-26",
        CommandCategory::Debug
    });
}
