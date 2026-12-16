#include "devtools/terminal.h"
#include "devtools/command-search.h"
#include "debug/structured-log.h"
#include "luau/capability-registry.h"
#include "luau/luau-script-host.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

namespace {

double capabilityNowMs()
{
    using namespace std::chrono;
    return duration<double, std::milli>(
        steady_clock::now().time_since_epoch()).count();
}

std::string joinFrom(const std::vector<std::string>& args, size_t start,
                     const char* separator = " ")
{
    std::string out;
    for (size_t i = start; i < args.size(); ++i)
    {
        if (!out.empty())
            out += separator;
        out += args[i];
    }
    return out;
}

std::string formatCapabilityArgs(const CapabilityRegistry::Capability& cap)
{
    if (cap.args.empty())
        return "(none)";
    std::string out;
    for (const auto& arg : cap.args)
    {
        if (!out.empty())
            out += ", ";
        out += arg.name + ": " + arg.type;
        if (!arg.required)
            out += "?=" + (arg.defaultValue.empty() ? "nil" : arg.defaultValue);
    }
    return out;
}

std::string formatCapabilityEvents(const CapabilityRegistry::Capability& cap)
{
    std::string out;
    for (const std::string& event : cap.emittedEvents)
    {
        if (!out.empty())
            out += ", ";
        out += event;
    }
    return out;
}

std::string formatCapabilityContexts(const CapabilityRegistry::Capability& cap)
{
    std::string out;
    for (const std::string& context : cap.contexts)
    {
        if (!out.empty())
            out += ",";
        out += context;
    }
    return out;
}

void printCapabilitySummary(const CapabilityRegistry::Capability& cap,
                            Terminal& terminal)
{
    char line[1024];
    snprintf(line, sizeof(line), "  %-34s %-7s %-14s remote_safe=%-5s %s",
             cap.name.c_str(), cap.kind.c_str(),
             cap.namespaceName.c_str(),
             cap.remoteSafe ? "true" : "false",
             cap.description.c_str());
    terminal.addLog(line);
}

void printCapabilityDetails(const CapabilityRegistry::Capability& cap,
                            Terminal& terminal)
{
    terminal.addLog("--- " + cap.name + " ---");
    terminal.addLog("  Namespace: " + cap.namespaceName);
    terminal.addLog("  Kind: " + cap.kind);
    terminal.addLog("  Source: " + cap.sourceLocation);
    terminal.addLog("  Owner: " + cap.owner);
    terminal.addLog("  Description: " + cap.description);
    terminal.addLog("  Context: " + formatCapabilityContexts(cap));
    terminal.addLog("  Permission: " + cap.permission);
    terminal.addLog(std::string("  Remote-safe: ") +
                    (cap.remoteSafe ? "true" : "false"));
    terminal.addLog("  Arguments: " + formatCapabilityArgs(cap));
    for (const auto& arg : cap.args)
    {
        std::string text = "    - " + arg.name + ": " + arg.type;
        if (!arg.required)
            text += " default=" + (arg.defaultValue.empty() ? "nil" : arg.defaultValue);
        else
            text += " required";
        if (!arg.description.empty())
            text += " - " + arg.description;
        terminal.addLog(text);
    }
    terminal.addLog("  Returns: " + cap.returnType);
    terminal.addLog("  Side effects: " + cap.sideEffects);
    terminal.addLog("  Reversibility: " + cap.reversibility);
    terminal.addLog(std::string("  Persistent state: ") +
                    (cap.persistentState ? "true" : "false"));
    terminal.addLog("  Emitted events: " + formatCapabilityEvents(cap));
    terminal.addLog("  Example: " + cap.example);
}

CapabilityRegistry::Principal parseRemotePrincipal(
    const std::vector<std::string>& args, size_t principalIndex,
    size_t permissionsIndex)
{
    CapabilityRegistry::Principal principal;
    principal.remote = true;
    principal.id = principalIndex < args.size() ? args[principalIndex]
                                                : std::string("remote");
    if (permissionsIndex < args.size())
    {
        std::string permissions = args[permissionsIndex];
        for (char& c : permissions)
            if (c == ',')
                c = ' ';
        std::istringstream stream(permissions);
        std::string token;
        while (stream >> token)
            principal.permissions.insert(token);
    }
    if (principal.permissions.empty())
        principal.permissions.insert("none");
    return principal;
}

void emitLuauApiDenied(const std::string& capability,
                       const CapabilityRegistry::Principal& principal,
                       const std::string& context,
                       const std::string& reasonCode,
                       const std::string& requiredCapability)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, StructuredLevel::Important,
        "luau.api.denied", "capability-denied", reasonCode, 0,
        nlohmann::json{{"api", capability},
                       {"capability", capability},
                       {"principal_id", principal.id},
                       {"context", context},
                       {"reason", reasonCode},
                       {"reason_code", reasonCode},
                       {"required_capability", requiredCapability},
                       {"remote", principal.remote}},
        __FILE__, __LINE__, __func__);
}

void registerFunctionsCommand(Terminal& term)
{
    ConsoleCommand command;
    command.name = "functions";
    command.description =
        "Discover and execute callable capabilities from the unified registry";
    command.usage =
        "functions <list|describe|call|validate|remote|remote_call> [args]";
    command.category = CommandCategory::Editor;
    command.owner = "src/terminal/terminal-help-commands.cpp";
    command.sourceLocation = "src/terminal/terminal-help-commands.cpp";
    command.permission = "console.local";
    command.remoteSafe = false;
    command.sideEffects = "console output; call/remote_call invoke the selected capability";
    command.reversibility = "nontransactional";
    command.persistentState = false;
    command.emittedEvents = {
        "creative.capability.described", "creative.capability.called",
        "creative.capability.denied", "luau.api.denied"
    };
    command.example = "functions describe world.get_time";
    command.contexts = {"console"};
    command.fn = [](const std::vector<std::string>& args) {
        auto& t = Terminal::instance();
        const std::string sub = args.empty() ? std::string("list") : args[0];
        if (sub == "help" || sub == "--help")
        {
            t.addLog("Usage: functions list [filter] | functions describe <name> | "
                     "functions call <name> [args] | functions validate | "
                     "functions remote <principal> <permissions> [filter] | "
                     "functions remote_call <principal> <permissions> <name> [args]");
            return;
        }
        CapabilityRegistry::Principal local;
        local.id = "local-console";
        local.permissions.insert("*");
        local.remote = false;

        if (sub == "list")
        {
            const std::string filter = joinFrom(args, 1);
            const auto entries = CapabilityRegistry::list(filter, local, false);
            t.addLog("Capabilities (" + std::to_string(entries.size()) +
                     " matching '" + filter + "'):");
            for (const auto& entry : entries)
                printCapabilitySummary(entry, t);
            CapabilityRegistry::emitListEvents("list", filter, entries, local,
                                               false, 0);
            return;
        }

        if (sub == "describe")
        {
            if (args.size() < 2)
            {
                t.addLog("Usage: functions describe <name>");
                return;
            }
            const std::string name = args[1];
            CapabilityRegistry::Capability entry;
            std::string reasonCode;
            std::string requiredCapability;
            if (!CapabilityRegistry::describe(name, local, false, entry,
                                              reasonCode, requiredCapability))
            {
                t.addLog("[CAPABILITY] describe failed for '" + name + "': " +
                         reasonCode);
                return;
            }
            printCapabilityDetails(entry, t);
            CapabilityRegistry::emitDescribed(entry, local, "describe", 0);
            return;
        }

        if (sub == "validate")
        {
            const CapabilityRegistry::ValidationResult validation =
                CapabilityRegistry::validate();
            t.addLog("Capability registry validation: " +
                     std::string(validation.ok ? "PASS" : "FAIL") +
                     " entries=" + std::to_string(validation.entryCount) +
                     " lua=" + std::to_string(validation.luaEntryCount) +
                     " console=" + std::to_string(validation.consoleEntryCount) +
                     " native=" + std::to_string(validation.nativeEntryCount));
            for (const std::string& issue : validation.issues)
                t.addLog("  ISSUE: " + issue);
            CapabilityRegistry::emitListEvents(
                validation.ok ? "validate_ok" : "validate_failed", "",
                CapabilityRegistry::all(), local, false, 0);
            return;
        }

        if (sub == "remote")
        {
            if (args.size() < 3)
            {
                t.addLog("Usage: functions remote <principal> <permissions> [filter]");
                return;
            }
            const CapabilityRegistry::Principal principal =
                parseRemotePrincipal(args, 1, 2);
            const std::string filter = joinFrom(args, 3);
            const auto entries =
                CapabilityRegistry::list(filter, principal, true);
            t.addLog("Remote capabilities for principal '" + principal.id +
                     "' (" + std::to_string(entries.size()) + "):");
            for (const auto& entry : entries)
                printCapabilitySummary(entry, t);
            CapabilityRegistry::emitListEvents("remote_list", filter, entries,
                                               principal, true, 0);
            return;
        }

        if (sub == "call")
        {
            if (args.size() < 2)
            {
                t.addLog("Usage: functions call <name> [args...]");
                return;
            }
            const std::string name = args[1];
            std::vector<std::string> callArgs(args.begin() + 2, args.end());
            const std::string callArgsText = joinFrom(callArgs, 0);
            const std::string callDigest =
                CapabilityRegistry::argsDigest(callArgsText);
            CapabilityRegistry::Capability entry;
            std::string reasonCode;
            std::string requiredCapability;
            if (!CapabilityRegistry::authorizeCall(name, local, "console",
                                                   false, entry, reasonCode,
                                                   requiredCapability))
            {
                CapabilityRegistry::emitDenied(name, local, "console",
                                               reasonCode, requiredCapability,
                                               callDigest, 0);
                emitLuauApiDenied(name, local, "console", reasonCode,
                                  requiredCapability);
                t.addLog("[CAPABILITY] denied '" + name + "': " + reasonCode);
                return;
            }
            const double start = capabilityNowMs();
            if (entry.kind == "console")
            {
                if (name == "functions")
                {
                    CapabilityRegistry::emitDenied(name, local, "console",
                                                   "recursive-console-command",
                                                   entry.permission, callDigest, 0);
                    t.addLog("[CAPABILITY] recursive console dispatch denied");
                    return;
                }
                try
                {
                    if (!t.invokeRegisteredCommand(name, callArgs))
                    {
                        CapabilityRegistry::emitDenied(name, local, "console",
                                                       "binding-missing",
                                                       entry.permission,
                                                       callDigest, 0);
                        t.addLog("[CAPABILITY] binding missing for '" + name + "'");
                        return;
                    }
                    CapabilityRegistry::emitCalled(name, local, "console",
                                                   callDigest,
                                                   capabilityNowMs() - start, 0);
                }
                catch (const std::exception& error)
                {
                    CapabilityRegistry::emitDenied(name, local, "console",
                                                   "execution-error",
                                                   entry.permission, callDigest, 0);
                    t.addLog(std::string("[CAPABILITY] call failed: ") + error.what());
                }
                return;
            }
            if (entry.kind == "native")
            {
                std::string error;
                if (!CapabilityRegistry::invokeNativeCapability(name, callArgs,
                                                                 error))
                {
                    CapabilityRegistry::emitDenied(name, local, "console",
                                                   "execution-error",
                                                   entry.permission, callDigest, 0);
                    t.addLog("[CAPABILITY] native call failed for '" + name +
                             "': " + error);
                    return;
                }
                CapabilityRegistry::emitCalled(name, local, "console",
                                               callDigest,
                                               capabilityNowMs() - start, 0);
                t.addLog("[CAPABILITY] " + name + " -> ok");
                return;
            }
            if (entry.kind == "lua")
            {
                const std::string rawArgs = joinFrom(args, 2);
                std::string result;
                std::string error;
                const bool ok = LuauScriptHost::invokeFromConsole(
                    name, rawArgs, result, error);
                if (!ok)
                {
                    CapabilityRegistry::emitDenied(name, local, "console",
                                                   "execution-error",
                                                   entry.permission, callDigest, 0);
                    t.addLog("[CAPABILITY] Lua call failed for '" + name + "': " +
                             error);
                    return;
                }
                CapabilityRegistry::emitCalled(name, local, "console",
                                               callDigest,
                                               capabilityNowMs() - start, 0,
                                               {{"result_preview",
                                                 result.substr(0, 128)}});
                t.addLog("[CAPABILITY] " + name + " -> " +
                         (result.empty() ? "ok" : result));
                return;
            }
            t.addLog("[CAPABILITY] unsupported kind for '" + name + "'");
            return;
        }

        if (sub == "remote_call")
        {
            if (args.size() < 4)
            {
                t.addLog("Usage: functions remote_call <principal> <permissions> "
                         "<name> [args...]");
                return;
            }
            const CapabilityRegistry::Principal principal =
                parseRemotePrincipal(args, 1, 2);
            const std::string name = args[3];
            std::vector<std::string> callArgs(args.begin() + 4, args.end());
            const std::string callDigest = CapabilityRegistry::argsDigest(
                joinFrom(callArgs, 0));
            CapabilityRegistry::Capability entry;
            std::string reasonCode;
            std::string requiredCapability;
            if (!CapabilityRegistry::authorizeCall(name, principal, "remote",
                                                   true, entry, reasonCode,
                                                   requiredCapability))
            {
                CapabilityRegistry::emitDenied(name, principal, "remote",
                                               reasonCode, requiredCapability,
                                               callDigest, 0);
                emitLuauApiDenied(name, principal, "remote", reasonCode,
                                  requiredCapability);
                t.addLog("[CAPABILITY] remote denied '" + name + "': " +
                         reasonCode);
                return;
            }
            const double start = capabilityNowMs();
            if (entry.kind == "lua")
            {
                std::string result;
                std::string error;
                const bool ok = LuauScriptHost::invokeFromConsole(
                    name, joinFrom(args, 4), result, error);
                if (!ok)
                {
                    CapabilityRegistry::emitDenied(name, principal, "remote",
                                                   "execution-error",
                                                   requiredCapability,
                                                   callDigest, 0);
                    t.addLog("[CAPABILITY] remote Lua call failed: " + error);
                    return;
                }
                CapabilityRegistry::emitCalled(name, principal, "remote",
                                               callDigest,
                                               capabilityNowMs() - start, 0);
                t.addLog("[CAPABILITY] remote " + name + " -> " +
                         (result.empty() ? "ok" : result));
                return;
            }
            if (entry.kind == "console")
            {
                if (name == "functions" ||
                    !t.invokeRegisteredCommand(name, callArgs))
                {
                    CapabilityRegistry::emitDenied(name, principal, "remote",
                                                   "binding-missing",
                                                   requiredCapability,
                                                   callDigest, 0);
                    return;
                }
                CapabilityRegistry::emitCalled(name, principal, "remote",
                                               callDigest,
                                               capabilityNowMs() - start, 0);
                return;
            }
            return;
        }

        t.addLog("Unknown functions subcommand '" + sub +
                 "'. Try 'functions help'.");
    };
    term.registerCommand(command);
}

} // namespace

void registerHelpCommands()
{
    auto& term = Terminal::instance();

    term.registerCommand({
        "help",
        "Show command info. help <name> for details, help <category> to filter.",
        "help [name|category]",
        [](const std::vector<std::string>& args) {
            auto& t = Terminal::instance();
            if (args.empty()) {
                std::vector<const ConsoleCommand*> commands;
                commands.reserve(t.mCommands.size());
                for (const auto& pair : t.mCommands) commands.push_back(&pair.second);
                std::sort(commands.begin(), commands.end(), [](const ConsoleCommand* a, const ConsoleCommand* b) {
                    return a->name < b->name;
                });
                t.addLog("Available commands (help <name> for details, help <Category> to filter):");
                std::string lastCat;
                for (const ConsoleCommand* cmd : commands) {
                    std::string cat = categoryName(cmd->category);
                    if (cat != lastCat) {
                        char hdr[64];
                        snprintf(hdr, sizeof(hdr), "--- %s ---", cat.c_str());
                        t.addLog(hdr);
                        lastCat = cat;
                    }
                    char buf[256];
                    snprintf(buf, sizeof(buf), "  %-24s %s", cmd->name.c_str(), cmd->description.c_str());
                    t.addLog(buf);
                }
                return;
            }
            std::string a = args[0];
            std::string aLower = a;
            std::transform(aLower.begin(), aLower.end(), aLower.begin(), ::tolower);
            auto it = t.mCommands.find(a);
            if (it != t.mCommands.end()) {
                const ConsoleCommand& cmd = it->second;
                t.addLog("--- " + cmd.name + " ---");
                t.addLog("  Description: " + cmd.description);
                t.addLog("  Usage: " + cmd.usage);
                t.addLog("  Category: " + std::string(categoryName(cmd.category)));
                if (!cmd.dateAdded.empty())
                    t.addLog("  Added: " + cmd.dateAdded);
                return;
            }
            for (int c = (int)CommandCategory::Uncategorized; c <= (int)CommandCategory::UI; ++c) {
                std::string cn = categoryName((CommandCategory)c);
                std::transform(cn.begin(), cn.end(), cn.begin(), ::tolower);
                if (cn == aLower) {
                    std::string filterCat = categoryName((CommandCategory)c);
                    std::vector<const ConsoleCommand*> commands;
                    commands.reserve(t.mCommands.size());
                    for (const auto& pair : t.mCommands) commands.push_back(&pair.second);
                    std::sort(commands.begin(), commands.end(), [](const ConsoleCommand* a, const ConsoleCommand* b) {
                        return a->name < b->name;
                    });
                    t.addLog("--- " + filterCat + " ---");
                    for (const ConsoleCommand* cmd : commands) {
                        if (categoryName(cmd->category) == filterCat) {
                            char buf[256];
                            snprintf(buf, sizeof(buf), "  %-24s %s", cmd->name.c_str(), cmd->description.c_str());
                            t.addLog(buf);
                        }
                    }
                    return;
                }
            }
            t.rebuildCache();
            MatchResult mr;
            std::vector<const ConsoleCommand*> fuzzyResults;
            for (const auto& cc : t.mCachedCommands) {
                if (fuzzyMatch(aLower, cc.lowerName, mr) > 0)
                    fuzzyResults.push_back(cc.cmd);
            }
            std::sort(fuzzyResults.begin(), fuzzyResults.end(), [](const ConsoleCommand* a, const ConsoleCommand* b) {
                return a->name < b->name;
            });
            if (!fuzzyResults.empty()) {
                t.addLog("No exact match found for \"" + a + "\". Did you mean:");
                for (size_t i = 0; i < std::min(fuzzyResults.size(), (size_t)20); i++) {
                    char buf[256];
                    snprintf(buf, sizeof(buf), "  %-24s %s",
                             fuzzyResults[i]->name.c_str(),
                             fuzzyResults[i]->description.c_str());
                    t.addLog(buf);
                }
                if (fuzzyResults.size() > 20) {
                    char buf[64];
                    snprintf(buf, sizeof(buf), "  ... and %zu more", fuzzyResults.size() - 20);
                    t.addLog(buf);
                }
            } else {
                t.addLog("Unknown command or category: " + a + ". Try 'help' for a list.");
            }
        }
    }, CommandCategory::UI);

    term.registerCommand({
        "help2",
        "List commands grouped by category (newest at bottom of each)",
        "help2",
        [](const std::vector<std::string>&) {
            auto& t = Terminal::instance();
            std::unordered_map<std::string, std::vector<const ConsoleCommand*>> byCat;
            std::vector<std::string> catOrder;
            for (const auto& pair : t.mCommands) {
                std::string cat = categoryName(pair.second.category);
                if (byCat.find(cat) == byCat.end()) catOrder.push_back(cat);
                byCat[cat].push_back(&pair.second);
            }
            for (auto& kv : byCat) {
                std::sort(kv.second.begin(), kv.second.end(),
                    [&t](const ConsoleCommand* a, const ConsoleCommand* b) {
                        auto ia = std::find(t.mRegistrationOrder.begin(), t.mRegistrationOrder.end(), a->name);
                        auto ib = std::find(t.mRegistrationOrder.begin(), t.mRegistrationOrder.end(), b->name);
                        return (ia != t.mRegistrationOrder.end() && ib != t.mRegistrationOrder.end()) ? ia < ib : a->name < b->name;
                    });
            }
            t.addLog("=== COMMANDS BY CATEGORY ===");
            for (const auto& cat : catOrder) {
                char hdr[64];
                snprintf(hdr, sizeof(hdr), "--- %s ---", cat.c_str());
                t.addLog(hdr);
                for (const ConsoleCommand* cmd : byCat[cat]) {
                    char buf[256];
                    if (!cmd->dateAdded.empty()) {
                        snprintf(buf, sizeof(buf), "  %-24s %s  (%s)",
                                 cmd->name.c_str(), cmd->description.c_str(),
                                 cmd->dateAdded.c_str());
                    } else {
                        snprintf(buf, sizeof(buf), "  %-24s %s",
                                 cmd->name.c_str(), cmd->description.c_str());
                    }
                    t.addLog(buf);
                }
            }
        }
    }, CommandCategory::UI);

    term.registerCommand({
        "help_recent",
        "Show last 20 added commands",
        "help_recent",
        [](const std::vector<std::string>&) {
            auto& t = Terminal::instance();
            std::vector<const ConsoleCommand*> commands;
            commands.reserve(t.mCommands.size());
            for (const auto& pair : t.mCommands) {
                if (!pair.second.dateAdded.empty())
                    commands.push_back(&pair.second);
            }
            std::sort(commands.begin(), commands.end(), [](const ConsoleCommand* a, const ConsoleCommand* b) {
                if (a->dateAdded != b->dateAdded)
                    return a->dateAdded > b->dateAdded;
                return a->name < b->name;
            });
            int count = 0;
            t.addLog("=== RECENTLY ADDED COMMANDS ===");
            for (const ConsoleCommand* command : commands) {
                if (count >= 20) break;
                char buf[256];
                snprintf(buf, sizeof(buf), "  [NEW] %-20s %s  (added: %s)",
                         command->name.c_str(), command->description.c_str(),
                         command->dateAdded.c_str());
                t.addLog(std::string(buf));
                count++;
            }
        }
    });

    term.registerCommand({
        "help_today",
        "Show commands added in the current session",
        "help_today",
        [](const std::vector<std::string>&) {
            auto& t = Terminal::instance();
            std::vector<const ConsoleCommand*> commands;
            commands.reserve(t.mCommands.size());
            for (const auto& pair : t.mCommands) {
                if (!pair.second.dateAdded.empty())
                    commands.push_back(&pair.second);
            }
            std::sort(commands.begin(), commands.end(), [](const ConsoleCommand* a, const ConsoleCommand* b) {
                if (a->dateAdded != b->dateAdded)
                    return a->dateAdded > b->dateAdded;
                return a->name < b->name;
            });
            t.addLog("=== ALL DATED COMMANDS ===");
            for (const ConsoleCommand* command : commands) {
                char buf[256];
                snprintf(buf, sizeof(buf), "  [%s] %-20s %s",
                         command->dateAdded.c_str(), command->name.c_str(),
                         command->description.c_str());
                t.addLog(std::string(buf));
            }
        }
    });

    term.registerCommand({
        "help_since",
        "Show commands added after a date (e.g. help_since 2026-06-10)",
        "help_since <YYYY-MM-DD>",
        [](const std::vector<std::string>& args) {
            auto& t = Terminal::instance();
            std::string since = args.empty() ? "2026-06-01" : args[0];
            std::vector<const ConsoleCommand*> commands;
            commands.reserve(t.mCommands.size());
            for (const auto& pair : t.mCommands) {
                if (!pair.second.dateAdded.empty() && pair.second.dateAdded >= since)
                    commands.push_back(&pair.second);
            }
            std::sort(commands.begin(), commands.end(), [](const ConsoleCommand* a, const ConsoleCommand* b) {
                if (a->dateAdded != b->dateAdded)
                    return a->dateAdded > b->dateAdded;
                return a->name < b->name;
            });
            char header[128];
            snprintf(header, sizeof(header), "=== COMMANDS ADDED SINCE %s ===", since.c_str());
            t.addLog(header);
            for (const ConsoleCommand* command : commands) {
                char buf[256];
                snprintf(buf, sizeof(buf), "  [NEW] %-20s %s  (added: %s)",
                         command->name.c_str(), command->description.c_str(),
                         command->dateAdded.c_str());
                t.addLog(std::string(buf));
            }
            if (commands.empty()) {
                char buf[128];
                snprintf(buf, sizeof(buf), "  (no commands found since %s)", since.c_str());
                t.addLog(buf);
            }
        }
    });

    registerFunctionsCommand(term);
}
