#include "luau/luau-runtime.h"
#include "luau/luau-code-editor.h"
#include "mapeditor/map-editor.h"

#include "devtools/terminal.h"

#include <string>
#include <vector>

void registerLuauCommands()
{
    Terminal::instance().registerCommand({
        "code_editor", "Control the in-game Luau editor",
        "code_editor [open|close|run|auto_reload on|off]",
        [](const std::vector<std::string>& args) {
            if (!MapEditor::instance().active()) {
                Terminal::instance().addLog("Open the map editor before opening the Luau scratchpad.");
                return;
            }
            const std::string action = args.empty() ? "toggle" : args.front();
            if (action == "auto_reload") {
                if (args.size() != 2 || (args[1] != "on" && args[1] != "off")) {
                    Terminal::instance().addLog("Usage: code_editor auto_reload on|off");
                    return;
                }
                LuauCodeEditor::setLuaAutoReloadEnabled(args[1] == "on");
                Terminal::instance().addLog(args[1] == "on"
                    ? "Lua auto reload enabled." : "Lua auto reload disabled.");
                return;
            }
            if (action == "close") {
                LuauCodeEditor::close();
                return;
            }
            if (action == "run") {
                if (!LuauCodeEditor::isOpen()) {
                    Terminal::instance().addLog("Open the Luau scratchpad before running its buffer.");
                    return;
                }
                LuauCodeEditor::run();
                return;
            }
            if (action == "open") {
                LuauCodeEditor::open(MapEditor::instance().mapId());
                return;
            }
            if (action == "toggle")
                LuauCodeEditor::toggle(MapEditor::instance().mapId());
            else
                Terminal::instance().addLog("Usage: code_editor [open|close|run|auto_reload on|off]");
        }}, CommandCategory::Editor);

    Terminal::instance().registerCommand({
        "luau_eval", "Compile and run sandboxed Luau in the game process",
        "luau_eval <source>",
        [](const std::vector<std::string>& args) {
            std::string source;
            for (const std::string& part : args) {
                if (!source.empty()) source.push_back(' ');
                source += part;
            }
            if (source.empty()) {
                Terminal::instance().addLog("Usage: luau_eval <source>");
                return;
            }
            // Console `luau_eval` is an explicit reviewed grant for the C01
            // creative.* kernel surface; the scratchpad context stays empty.
            const LuauRuntime::RunResult result = LuauRuntime::execute(
                source, 8 * 1024 * 1024, 100000, "luau_eval",
                {"creative.*", "ui.get_scale", "ui.set_scale",
                 "ui.get_typography", "ui.set_typography"});
            Terminal::instance().addLog(result.succeeded
                ? "Luau script completed."
                : "Luau script failed: " + result.message);
        }}, CommandCategory::Editor);
}
