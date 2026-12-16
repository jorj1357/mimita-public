// 2026-12-15
/* purpose
 * One authoritative discoverable capability registry for console commands and
 * Lua/Luau bindings. It loads config/luau/capabilities.json, unifies
 * ConsoleCommand registrations, validates metadata against installed bindings,
 * filters discovery by principal/permission/remote-safe policy, and emits the
 * canonical creative.capability.{described,called,denied} proof events.
 * It never executes native/OS/filesystem primitives; callers dispatch through
 * their existing owner after authorizeCall() succeeds.
 */
#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace CapabilityRegistry {

struct ArgumentInfo
{
    std::string name;
    std::string type;
    bool required = true;
    std::string defaultValue;
    std::string description;
};

struct Capability
{
    std::string name;
    std::string namespaceName;
    std::string kind; // "lua" | "console"
    std::string sourceLocation;
    std::string owner;
    std::string description;
    std::vector<ArgumentInfo> args;
    std::string returnType;
    std::string permission;
    std::string sideEffects;
    std::string reversibility;
    bool persistentState = false;
    std::vector<std::string> emittedEvents;
    std::string example;
    std::vector<std::string> contexts;
    bool remoteSafe = false;
    std::string contextLabel;
    std::string authority;
    std::string failure;
    std::string usage;
    std::string category;
    std::vector<std::string> aliases;
    std::string dateAdded;
};

struct Principal
{
    std::string id = "local-console";
    std::set<std::string> permissions;
    bool remote = false;

    bool has(const std::string& permission) const
    {
        return permissions.count("*") != 0 || permissions.count(permission) != 0;
    }
};

struct ValidationResult
{
    bool ok = false;
    std::string error;
    std::vector<std::string> issues;
    std::size_t entryCount = 0;
    std::size_t luaEntryCount = 0;
    std::size_t consoleEntryCount = 0;
    std::size_t nativeEntryCount = 0;
};

using NativeCallHandler = std::function<bool(const std::vector<std::string>&,
                                             std::string&)>;

void ensureLoaded();
bool reload(std::string* error = nullptr);
bool isLoaded();
std::string loadError();
int registryVersion();
const std::vector<Capability>& all();

void registerLuaBindings(const std::vector<std::string>& names);
void registerConsoleCapability(const Capability& capability);
// Generic adapter hook for native subsystems (for example creative operation
// capabilities under src/creative) to register one reviewable capability entry
// and its call handler in the shared discoverable registry.
void registerNativeCapability(const Capability& capability,
                              NativeCallHandler handler = {});
bool invokeNativeCapability(const std::string& name,
                            const std::vector<std::string>& args,
                            std::string& error);

std::vector<Capability> list(const std::string& filter,
                             const Principal& principal, bool remote);
bool find(const std::string& name, Capability* out = nullptr);
bool describe(const std::string& name, const Principal& principal, bool remote,
              Capability& out, std::string& reasonCode,
              std::string& requiredCapability);
bool authorizeCall(const std::string& name, const Principal& principal,
                   const std::string& context, bool remote, Capability& out,
                   std::string& reasonCode, std::string& requiredCapability);
bool contextAllowed(const Capability& capability, const std::string& context);

ValidationResult validate();

nlohmann::json capabilityJson(const Capability& capability);
std::string metadataDigest(const Capability& capability);
std::string argsDigest(const std::string& text);
std::uint64_t nextCallId();

void emitDescribed(const Capability& capability, const Principal& principal,
                   const std::string& query, std::uint32_t tick,
                   const nlohmann::json& extra = nlohmann::json::object());
void emitDescribedSummary(const std::string& query, const std::string& filter,
                          const std::vector<Capability>& entries,
                          const Principal& principal, bool remote,
                          std::uint32_t tick,
                          const nlohmann::json& extra = nlohmann::json::object());
void emitListEvents(const std::string& query, const std::string& filter,
                    const std::vector<Capability>& entries,
                    const Principal& principal, bool remote,
                    std::uint32_t tick,
                    const nlohmann::json& extra = nlohmann::json::object());
void emitCalled(const std::string& capability, const Principal& principal,
                const std::string& context, const std::string& argsDigestValue,
                double durationMs, std::uint32_t tick,
                const nlohmann::json& extra = nlohmann::json::object());
void emitDenied(const std::string& capability, const Principal& principal,
                const std::string& context, const std::string& reasonCode,
                const std::string& requiredCapability,
                const std::string& argsDigestValue, std::uint32_t tick,
                const nlohmann::json& extra = nlohmann::json::object());
void emitLuauApiCall(const std::string& api, const nlohmann::json& scriptExtra,
                     std::uint64_t calls, std::uint64_t denied,
                     std::uint32_t tick);

} // namespace CapabilityRegistry
