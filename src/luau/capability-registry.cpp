#include "luau/capability-registry.h"

#include "debug/structured-log.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace CapabilityRegistry {

namespace {

constexpr const char* kRegistryPath = "config/luau/capabilities.json";
constexpr int kRegistryVersion = 2;

struct State
{
    std::mutex mutex;
    bool loaded = false;
    bool loadAttempted = false;
    std::string loadError;
    std::vector<Capability> entries;
    std::unordered_map<std::string, std::size_t> byName;
    std::set<std::string> luaBindings;
    std::unordered_map<std::string, NativeCallHandler> nativeHandlers;
};

State& state()
{
    static State value;
    return value;
}

std::string lowerCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

std::string trimCopy(std::string value)
{
    std::size_t first = 0;
    while (first < value.size() &&
           std::isspace(static_cast<unsigned char>(value[first])))
        ++first;
    std::size_t last = value.size();
    while (last > first &&
           std::isspace(static_cast<unsigned char>(value[last - 1])))
        --last;
    return value.substr(first, last - first);
}

std::vector<std::string> splitContexts(const std::string& label)
{
    std::vector<std::string> out;
    std::string current;
    for (char c : label)
    {
        if (c == '+' || c == ',' || c == '|')
        {
            const std::string token = trimCopy(current);
            if (!token.empty())
                out.push_back(token);
            current.clear();
        }
        else
        {
            current.push_back(c);
        }
    }
    const std::string token = trimCopy(current);
    if (!token.empty())
        out.push_back(token);
    return out;
}

bool isForbiddenNamespace(const std::string& value)
{
    const std::string lowered = lowerCopy(value);
    static const std::unordered_set<std::string> blocked = {
        "os", "io", "fs", "filesystem", "file", "process", "shell",
        "native", "debug", "require", "package", "exec", "system"
    };
    if (blocked.count(lowered) != 0)
        return true;
    if (lowered.rfind("native.", 0) == 0 || lowered.rfind("os.", 0) == 0 ||
        lowered.rfind("io.", 0) == 0 || lowered.rfind("fs.", 0) == 0)
        return true;
    return false;
}

std::string deriveNamespace(const std::string& name)
{
    const std::size_t dot = name.find('.');
    if (dot == std::string::npos || dot == 0)
        return "root";
    return name.substr(0, dot);
}

std::string jsonString(const nlohmann::json& object, const char* key,
                       const std::string& fallback = std::string())
{
    if (!object.is_object() || !object.contains(key))
        return fallback;
    const auto& value = object.at(key);
    if (value.is_string())
        return value.get<std::string>();
    return fallback;
}

bool parseArgs(const nlohmann::json& raw, std::vector<ArgumentInfo>& out,
               std::vector<std::string>& issues, const std::string& entryName)
{
    out.clear();
    if (!raw.is_array())
    {
        issues.push_back(entryName + ": args must be an array");
        return false;
    }
    for (const auto& item : raw)
    {
        ArgumentInfo info;
        if (item.is_object())
        {
            info.name = jsonString(item, "name");
            info.type = jsonString(item, "type");
            info.required = item.value("required", true);
            if (item.contains("default") && !item.at("default").is_null())
            {
                if (item.at("default").is_string())
                    info.defaultValue = item.at("default").get<std::string>();
                else
                    info.defaultValue = item.at("default").dump();
            }
            info.description = jsonString(item, "description");
        }
        else if (item.is_string())
        {
            const std::string text = item.get<std::string>();
            const std::size_t colon = text.find(':');
            std::string namePart = colon == std::string::npos
                ? text : text.substr(0, colon);
            std::string typePart = colon == std::string::npos
                ? std::string("any") : text.substr(colon + 1);
            namePart = trimCopy(namePart);
            typePart = trimCopy(typePart);
            if (!namePart.empty() && namePart.back() == '?')
            {
                info.required = false;
                namePart.pop_back();
            }
            info.name = trimCopy(namePart);
            info.type = typePart.empty() ? std::string("any") : typePart;
            if (!info.required)
                info.defaultValue = "nil";
        }
        else
        {
            issues.push_back(entryName + ": args entries must be objects or strings");
            continue;
        }
        if (info.name.empty())
            issues.push_back(entryName + ": arg is missing name");
        if (info.type.empty())
            issues.push_back(entryName + ": arg '" + info.name + "' is missing type");
        out.push_back(std::move(info));
    }
    return true;
}

std::vector<std::string> parseStringArray(const nlohmann::json& value)
{
    std::vector<std::string> out;
    if (!value.is_array())
        return out;
    for (const auto& item : value)
        if (item.is_string())
            out.push_back(item.get<std::string>());
    return out;
}

bool loadLocked(State& s, const std::string& path, std::string& error,
                std::vector<std::string>& issues)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        error = "cannot open capability registry: " + path;
        return false;
    }
    nlohmann::json root;
    try
    {
        file >> root;
    }
    catch (const std::exception& parseError)
    {
        error = std::string("invalid JSON in ") + path + ": " + parseError.what();
        return false;
    }
    if (!root.is_object())
    {
        error = "capability registry root must be an object";
        return false;
    }
    const int schemaVersion = root.value("schema_version", 0);
    if (schemaVersion != kRegistryVersion)
    {
        error = "capability registry schema_version must be " +
                std::to_string(kRegistryVersion) + " (found " +
                std::to_string(schemaVersion) + ")";
        return false;
    }
    if (!root.contains("entries") || !root.at("entries").is_array())
    {
        error = "capability registry has no entries array";
        return false;
    }

    std::vector<Capability> parsed;
    std::unordered_map<std::string, std::size_t> byName;
    for (const auto& item : root.at("entries"))
    {
        if (!item.is_object())
        {
            issues.push_back("registry entry is not an object");
            continue;
        }
        Capability capability;
        capability.name = jsonString(item, "name");
        capability.namespaceName = jsonString(item, "namespace");
        if (capability.namespaceName.empty())
            capability.namespaceName = deriveNamespace(capability.name);
        capability.kind = jsonString(item, "kind", "lua");
        capability.contextLabel = jsonString(item, "context");
        capability.contexts = parseStringArray(item.value("contexts", nlohmann::json::array()));
        if (capability.contexts.empty() && !capability.contextLabel.empty())
            capability.contexts = splitContexts(capability.contextLabel);
        capability.permission = jsonString(item, "permission");
        if (capability.permission.empty())
            capability.permission = jsonString(item, "capability");
        capability.sourceLocation = jsonString(item, "source_location");
        capability.owner = jsonString(item, "owner");
        capability.description = jsonString(item, "description");
        capability.returnType = jsonString(item, "result");
        if (capability.returnType.empty())
            capability.returnType = jsonString(item, "returns");
        capability.sideEffects = jsonString(item, "side_effects");
        capability.reversibility = jsonString(item, "reversibility");
        capability.persistentState = item.value("persistent_state", false);
        capability.emittedEvents = parseStringArray(
            item.value("emitted_events", nlohmann::json::array()));
        capability.example = jsonString(item, "example");
        capability.remoteSafe = item.value("remote_safe", false);
        capability.authority = jsonString(item, "authority");
        capability.failure = jsonString(item, "failure");
        capability.usage = jsonString(item, "usage");
        capability.category = jsonString(item, "category");
        capability.aliases = parseStringArray(
            item.value("aliases", nlohmann::json::array()));
        capability.dateAdded = jsonString(item, "date_added");
        parseArgs(item.value("args", nlohmann::json::array()), capability.args,
                  issues, capability.name.empty() ? "?" : capability.name);

        if (capability.name.empty())
        {
            issues.push_back("registry entry is missing name");
            continue;
        }
        if (byName.count(capability.name) != 0)
        {
            issues.push_back("duplicate capability name: " + capability.name);
            continue;
        }
        byName[capability.name] = parsed.size();
        parsed.push_back(std::move(capability));
    }
    if (!issues.empty())
    {
        error = issues.front();
        return false;
    }
    // ConsoleCommand and native adapter registrations can happen before the
    // JSON registry is loaded. Preserve them across a reload so all runtime
    // owners remain in the one unified registry.
    for (const Capability& existing : s.entries)
    {
        if (existing.kind == "lua")
            continue;
        if (byName.count(existing.name) != 0)
        {
            issues.push_back("duplicate capability name: " + existing.name);
            continue;
        }
        byName[existing.name] = parsed.size();
        parsed.push_back(existing);
    }
    if (!issues.empty())
    {
        error = issues.front();
        return false;
    }
    s.entries = std::move(parsed);
    s.byName = std::move(byName);
    s.loaded = true;
    s.loadError.clear();
    return true;
}

std::string metadataDigestLocked(const Capability& capability)
{
    // FNV-1a over the deterministic metadata projection; stable across runs.
    const nlohmann::json projection = {
        {"name", capability.name},
        {"namespace", capability.namespaceName},
        {"kind", capability.kind},
        {"source_location", capability.sourceLocation},
        {"owner", capability.owner},
        {"description", capability.description},
        {"args", [&]() {
             nlohmann::json out = nlohmann::json::array();
             for (const auto& arg : capability.args)
                 out.push_back({{"name", arg.name}, {"type", arg.type},
                                {"required", arg.required},
                                {"default", arg.defaultValue}});
             return out;
         }()},
        {"returns", capability.returnType},
        {"permission", capability.permission},
        {"side_effects", capability.sideEffects},
        {"reversibility", capability.reversibility},
        {"persistent_state", capability.persistentState},
        {"emitted_events", capability.emittedEvents},
        {"example", capability.example},
        {"contexts", capability.contexts},
        {"remote_safe", capability.remoteSafe}
    };
    return argsDigest(projection.dump());
}

std::string fnv1aHex(const std::string& text)
{
    std::uint64_t hash = 1469598103934665603ULL;
    for (unsigned char c : text)
    {
        hash ^= static_cast<std::uint64_t>(c);
        hash *= 1099511628211ULL;
    }
    static const char* digits = "0123456789abcdef";
    std::string out(16, '0');
    for (int i = 15; i >= 0; --i)
    {
        out[i] = digits[hash & 0xF];
        hash >>= 4;
    }
    return out;
}

std::uint64_t nextCounter()
{
    static std::atomic<std::uint64_t> counter{0};
    return ++counter;
}

void emitCapabilityEvent(const std::string& eventName, const std::string& reason,
                         const std::string& correlationId, std::uint32_t tick,
                         const nlohmann::json& fields)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important, eventName,
        correlationId, reason, tick, fields, __FILE__, __LINE__, __func__);
}

bool matchesFilter(const Capability& capability, const std::string& needle)
{
    if (needle.empty())
        return true;
    std::ostringstream haystack;
    haystack << capability.name << " " << capability.namespaceName << " "
             << capability.kind << " " << capability.sourceLocation << " "
             << capability.owner << " " << capability.description << " "
             << capability.category << " " << capability.usage << " "
             << capability.permission;
    return lowerCopy(haystack.str()).find(needle) != std::string::npos;
}

} // namespace

void ensureLoaded()
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    if (s.loadAttempted)
        return;
    s.loadAttempted = true;
    std::string error;
    std::vector<std::string> issues;
    if (!loadLocked(s, kRegistryPath, error, issues))
    {
        s.loadError = error;
        s.loaded = true;
    }
}

bool reload(std::string* errorOut)
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    s.loadAttempted = true;
    std::string error;
    std::vector<std::string> issues;
    const bool ok = loadLocked(s, kRegistryPath, error, issues);
    if (!ok)
    {
        s.loadError = error;
        s.loaded = true;
        if (errorOut)
            *errorOut = error;
        return false;
    }
    if (errorOut)
        errorOut->clear();
    return true;
}

bool isLoaded()
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    return s.loaded;
}

std::string loadError()
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    return s.loadError;
}

int registryVersion()
{
    return kRegistryVersion;
}

const std::vector<Capability>& all()
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    return s.entries;
}

void registerLuaBindings(const std::vector<std::string>& names)
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    s.luaBindings.clear();
    for (const std::string& name : names)
        if (!name.empty())
            s.luaBindings.insert(name);
}

void registerConsoleCapability(const Capability& capability)
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    auto found = s.byName.find(capability.name);
    if (found != s.byName.end())
    {
        Capability& existing = s.entries[found->second];
        if (existing.kind == capability.kind)
            existing = capability;
        else
        {
            // Keep the collision visible to validate() instead of silently
            // overwriting the Lua or console owner.
            s.entries.push_back(capability);
            s.byName[capability.name + "#dup" + std::to_string(s.entries.size())] =
                s.entries.size() - 1;
        }
        return;
    }
    s.byName[capability.name] = s.entries.size();
    s.entries.push_back(capability);
}

void registerNativeCapability(const Capability& capability,
                              NativeCallHandler handler)
{
    Capability entry = capability;
    if (entry.kind.empty())
        entry.kind = "native";
    if (entry.namespaceName.empty())
        entry.namespaceName = deriveNamespace(entry.name);
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    auto found = s.byName.find(entry.name);
    if (found != s.byName.end())
    {
        Capability& existing = s.entries[found->second];
        if (existing.kind == entry.kind)
            existing = entry;
        else
        {
            s.entries.push_back(entry);
            s.byName[entry.name + "#dup" + std::to_string(s.entries.size())] =
                s.entries.size() - 1;
        }
    }
    else
    {
        s.byName[entry.name] = s.entries.size();
        s.entries.push_back(entry);
    }
    if (handler)
        s.nativeHandlers[entry.name] = std::move(handler);
}

bool invokeNativeCapability(const std::string& name,
                            const std::vector<std::string>& args,
                            std::string& error)
{
    NativeCallHandler handler;
    {
        State& s = state();
        std::lock_guard<std::mutex> lock(s.mutex);
        auto found = s.nativeHandlers.find(name);
        if (found == s.nativeHandlers.end())
        {
            error = "native capability has no handler";
            return false;
        }
        handler = found->second;
    }
    return handler && handler(args, error);
}

std::vector<Capability> list(const std::string& filter,
                             const Principal& principal, bool remote)
{
    ensureLoaded();
    const std::string needle = lowerCopy(trimCopy(filter));
    std::lock_guard<std::mutex> lock(state().mutex);
    std::vector<Capability> out;
    for (const Capability& entry : state().entries)
    {
        if (!matchesFilter(entry, needle))
            continue;
        if (remote)
        {
            if (!entry.remoteSafe)
                continue;
            if (!principal.has(entry.permission))
                continue;
        }
        else if (!principal.has(entry.permission))
        {
            continue;
        }
        out.push_back(entry);
    }
    std::sort(out.begin(), out.end(),
              [](const Capability& a, const Capability& b) {
                  return a.name < b.name;
              });
    return out;
}

bool find(const std::string& name, Capability* out)
{
    ensureLoaded();
    std::lock_guard<std::mutex> lock(state().mutex);
    auto found = state().byName.find(name);
    if (found == state().byName.end())
    {
        if (out)
            *out = Capability{};
        return false;
    }
    if (out)
        *out = state().entries[found->second];
    return true;
}

bool contextAllowed(const Capability& capability, const std::string& context)
{
    if (context.empty())
        return true;
    if (capability.contexts.empty())
        return true;
    for (const std::string& allowed : capability.contexts)
    {
        if (allowed == "*" || allowed == context)
            return true;
        if (allowed == "server+client" &&
            (context == "server" || context == "client"))
            return true;
    }
    return false;
}

bool describe(const std::string& name, const Principal& principal, bool remote,
              Capability& out, std::string& reasonCode,
              std::string& requiredCapability)
{
    ensureLoaded();
    reasonCode.clear();
    requiredCapability.clear();
    std::lock_guard<std::mutex> lock(state().mutex);
    auto found = state().byName.find(name);
    if (found == state().byName.end())
    {
        reasonCode = "unknown-capability";
        return false;
    }
    const Capability& entry = state().entries[found->second];
    requiredCapability = entry.permission;
    if (remote && !entry.remoteSafe)
    {
        reasonCode = "not-remote-safe";
        return false;
    }
    if (!principal.has(entry.permission))
    {
        reasonCode = "permission-denied";
        return false;
    }
    out = entry;
    return true;
}

bool authorizeCall(const std::string& name, const Principal& principal,
                   const std::string& context, bool remote, Capability& out,
                   std::string& reasonCode, std::string& requiredCapability)
{
    ensureLoaded();
    reasonCode.clear();
    requiredCapability.clear();
    std::lock_guard<std::mutex> lock(state().mutex);
    auto found = state().byName.find(name);
    if (found == state().byName.end())
    {
        reasonCode = "unknown-capability";
        return false;
    }
    const Capability& entry = state().entries[found->second];
    requiredCapability = entry.permission;
    if (remote && !entry.remoteSafe)
    {
        reasonCode = "not-remote-safe";
        return false;
    }
    if (!principal.has(entry.permission))
    {
        reasonCode = "permission-denied";
        return false;
    }
    const bool localConsole = context == "console" && !remote;
    const bool remoteSafeCall = context == "remote" && remote && entry.remoteSafe;
    if (!context.empty() && !localConsole && !remoteSafeCall &&
        !contextAllowed(entry, context))
    {
        reasonCode = "context-not-allowed";
        return false;
    }
    out = entry;
    return true;
}

ValidationResult validate()
{
    ensureLoaded();
    ValidationResult result;
    std::lock_guard<std::mutex> lock(state().mutex);
    State& s = state();
    result.entryCount = s.entries.size();
    if (!s.loadError.empty())
        result.issues.push_back("load: " + s.loadError);

    std::unordered_set<std::string> names;
    for (const Capability& entry : s.entries)
    {
        if (entry.kind == "lua")
            ++result.luaEntryCount;
        else if (entry.kind == "console")
            ++result.consoleEntryCount;
        else if (entry.kind == "native")
            ++result.nativeEntryCount;
        else
            result.issues.push_back(entry.name + ": unknown kind '" + entry.kind + "'");

        if (!names.insert(entry.name).second)
            result.issues.push_back("duplicate name: " + entry.name);
        if (entry.namespaceName.empty())
            result.issues.push_back(entry.name + ": missing namespace");
        if (entry.sourceLocation.empty())
            result.issues.push_back(entry.name + ": missing source_location");
        else
        {
            std::string path = entry.sourceLocation;
            const std::size_t colon = path.find(':');
            if (colon != std::string::npos)
                path = path.substr(0, colon);
            std::error_code ec;
            if (!std::filesystem::exists(path, ec))
                result.issues.push_back(entry.name + ": source_location does not exist: " + path);
        }
        if (entry.owner.empty())
            result.issues.push_back(entry.name + ": missing owner");
        if (entry.description.empty())
            result.issues.push_back(entry.name + ": missing description");
        if (entry.permission.empty())
            result.issues.push_back(entry.name + ": missing permission");
        if (entry.returnType.empty())
            result.issues.push_back(entry.name + ": missing result/returns");
        if (entry.sideEffects.empty())
            result.issues.push_back(entry.name + ": missing side_effects");
        if (entry.reversibility.empty())
            result.issues.push_back(entry.name + ": missing reversibility");
        if (entry.emittedEvents.empty())
            result.issues.push_back(entry.name + ": missing emitted_events");
        if (entry.example.empty())
            result.issues.push_back(entry.name + ": missing example");
        if (entry.contexts.empty())
            result.issues.push_back(entry.name + ": missing contexts");
        for (const auto& arg : entry.args)
        {
            if (arg.name.empty() || arg.type.empty())
                result.issues.push_back(entry.name + ": incomplete argument metadata");
        }
        if ((entry.kind == "lua" || entry.remoteSafe) &&
            (isForbiddenNamespace(entry.namespaceName) ||
             isForbiddenNamespace(entry.name)))
            result.issues.push_back(entry.name + ": exposes forbidden native/OS/filesystem namespace");
        if (entry.remoteSafe && entry.kind == "lua" && isForbiddenNamespace(entry.namespaceName))
            result.issues.push_back(entry.name + ": forbidden remote-safe native capability");
        if (entry.remoteSafe &&
            (entry.reversibility != "read-only" || entry.persistentState))
            result.issues.push_back(
                entry.name + ": remote_safe capability must be read-only and non-persistent");
    }

    // Lua binding drift in both directions.
    std::unordered_set<std::string> luaEntries;
    for (const Capability& entry : s.entries)
        if (entry.kind == "lua")
            luaEntries.insert(entry.name);
    for (const std::string& bound : s.luaBindings)
        if (luaEntries.count(bound) == 0)
            result.issues.push_back("undocumented binding: " + bound);
    for (const std::string& entry : luaEntries)
        if (s.luaBindings.count(entry) == 0)
            result.issues.push_back("registry entry without binding: " + entry);

    result.ok = result.issues.empty();
    if (!result.ok)
        result.error = result.issues.front();
    return result;
}

nlohmann::json capabilityJson(const Capability& capability)
{
    nlohmann::json args = nlohmann::json::array();
    for (const auto& arg : capability.args)
    {
        args.push_back({
            {"name", arg.name},
            {"type", arg.type},
            {"required", arg.required},
            {"default", arg.required ? nlohmann::json(nullptr)
                                     : nlohmann::json(arg.defaultValue)},
            {"description", arg.description}
        });
    }
    return nlohmann::json{
        {"name", capability.name},
        {"namespace", capability.namespaceName},
        {"kind", capability.kind},
        {"source_location", capability.sourceLocation},
        {"owner", capability.owner},
        {"description", capability.description},
        {"arguments", args},
        {"args", args},
        {"returns", capability.returnType},
        {"result", capability.returnType},
        {"permission", capability.permission},
        {"capability", capability.permission},
        {"side_effects", capability.sideEffects},
        {"reversibility", capability.reversibility},
        {"persistent_state", capability.persistentState},
        {"emitted_events", capability.emittedEvents},
        {"example", capability.example},
        {"contexts", capability.contexts},
        {"context", capability.contextLabel.empty()
                        ? [&]() {
                              std::string joined;
                              for (const auto& c : capability.contexts)
                              {
                                  if (!joined.empty()) joined += "+";
                                  joined += c;
                              }
                              return joined;
                          }()
                        : capability.contextLabel},
        {"remote_safe", capability.remoteSafe},
        {"authority", capability.authority},
        {"failure", capability.failure},
        {"usage", capability.usage},
        {"category", capability.category},
        {"aliases", capability.aliases},
        {"date_added", capability.dateAdded},
        {"registry_version", kRegistryVersion}
    };
}

std::string metadataDigest(const Capability& capability)
{
    return metadataDigestLocked(capability);
}

std::string argsDigest(const std::string& text)
{
    return fnv1aHex(text);
}

std::uint64_t nextCallId()
{
    return nextCounter();
}

void emitDescribed(const Capability& capability, const Principal& principal,
                   const std::string& query, std::uint32_t tick,
                   const nlohmann::json& extra)
{
    const nlohmann::json payload = capabilityJson(capability);
    nlohmann::json fields = payload;
    fields["query"] = query;
    fields["requester_principal"] = principal.id;
    fields["requester_remote"] = principal.remote;
    fields["args_digest"] = fnv1aHex(payload["arguments"].dump());
    fields["returns_digest"] = fnv1aHex(capability.returnType);
    fields["metadata_digest"] = metadataDigestLocked(capability);
    fields["tick"] = tick;
    if (extra.is_object())
        for (auto it = extra.begin(); it != extra.end(); ++it)
            fields[it.key()] = it.value();
    const std::string correlation = "capability:" + capability.name;
    emitCapabilityEvent("creative.capability.described", "capability-describe",
                        correlation, tick, fields);
}

void emitDescribedSummary(const std::string& query, const std::string& filter,
                          const std::vector<Capability>& entries,
                          const Principal& principal, bool remote,
                          std::uint32_t tick,
                          const nlohmann::json& extra)
{
    nlohmann::json names = nlohmann::json::array();
    std::size_t emitted = 0;
    for (const Capability& entry : entries)
    {
        if (emitted >= 64)
            break;
        names.push_back(entry.name);
        ++emitted;
    }
    nlohmann::json fields = {
        {"name", "*"},
        {"namespace", filter.empty() ? "*" : filter},
        {"kind", "query"},
        {"source_location", "config/luau/capabilities.json"},
        {"owner", "CapabilityRegistry"},
        {"description", "capability list query summary"},
        {"arguments", nlohmann::json::array()},
        {"args", nlohmann::json::array()},
        {"returns", "array<capability_descriptor>"},
        {"result", "array<capability_descriptor>"},
        {"permission", "functions.read"},
        {"capability", "functions.read"},
        {"side_effects", "none (read-only metadata query)"},
        {"reversibility", "read-only"},
        {"persistent_state", false},
        {"emitted_events", nlohmann::json::array({"creative.capability.described"})},
        {"example", "functions list"},
        {"contexts", remote ? nlohmann::json::array({"remote"})
                            : nlohmann::json::array({"console", "lua"})},
        {"context", remote ? "remote" : "console+lua"},
        {"remote_safe", remote},
        {"registry_version", kRegistryVersion},
        {"query", query},
        {"filter", filter},
        {"result_count", entries.size()},
        {"names", names},
        {"names_truncated", entries.size() > emitted},
        {"requester_principal", principal.id},
        {"requester_remote", remote},
        {"args_digest", fnv1aHex(filter)},
        {"returns_digest", fnv1aHex("array<capability_descriptor>")},
        {"metadata_digest", fnv1aHex(query + ":" + filter)},
        {"tick", tick}
    };
    if (extra.is_object())
        for (auto it = extra.begin(); it != extra.end(); ++it)
            fields[it.key()] = it.value();
    emitCapabilityEvent("creative.capability.described", "capability-list",
                        "capability:" + query, tick, fields);
}

void emitListEvents(const std::string& query, const std::string& filter,
                    const std::vector<Capability>& entries,
                    const Principal& principal, bool remote,
                    std::uint32_t tick, const nlohmann::json& extra)
{
    if (!remote)
    {
        emitDescribedSummary(query, filter, entries, principal, false, tick,
                             extra);
        return;
    }
    // Remote discovery emits one bounded descriptor per allowed entry so a
    // scenario can prove that a non-remote-safe entry is absent by name.
    for (const Capability& entry : entries)
    {
        nlohmann::json merged = extra.is_object()
            ? extra : nlohmann::json::object();
        merged["filter"] = filter;
        merged["result_count"] = entries.size();
        merged["remote_list"] = true;
        emitDescribed(entry, principal, query, tick, merged);
    }
    if (entries.empty())
        emitDescribedSummary(query, filter, entries, principal, true, tick,
                             extra);
}

void emitCalled(const std::string& capability, const Principal& principal,
                const std::string& context, const std::string& argsDigestValue,
                double durationMs, std::uint32_t tick,
                const nlohmann::json& extra)
{
    const std::uint64_t callId = nextCallId();
    nlohmann::json fields = {
        {"capability", capability},
        {"principal_id", principal.id},
        {"context", context},
        {"args_digest", argsDigestValue},
        {"result", "ok"},
        {"duration_ms", durationMs},
        {"tick", tick},
        {"call_id", callId},
        {"remote", principal.remote}
    };
    if (extra.is_object())
        for (auto it = extra.begin(); it != extra.end(); ++it)
            fields[it.key()] = it.value();
    emitCapabilityEvent("creative.capability.called", "capability-call",
                        "capability-call-" + std::to_string(callId), tick, fields);
}

void emitDenied(const std::string& capability, const Principal& principal,
                const std::string& context, const std::string& reasonCode,
                const std::string& requiredCapability,
                const std::string& argsDigestValue, std::uint32_t tick,
                const nlohmann::json& extra)
{
    const std::uint64_t callId = nextCallId();
    nlohmann::json fields = {
        {"capability", capability},
        {"principal_id", principal.id},
        {"context", context},
        {"reason_code", reasonCode},
        {"required_capability", requiredCapability},
        {"args_digest", argsDigestValue},
        {"call_id", callId},
        {"tick", tick},
        {"remote", principal.remote}
    };
    if (extra.is_object())
        for (auto it = extra.begin(); it != extra.end(); ++it)
            fields[it.key()] = it.value();
    emitCapabilityEvent("creative.capability.denied", "capability-denied",
                        "capability-denied-" + std::to_string(callId), tick, fields);
}

void emitLuauApiCall(const std::string& api, const nlohmann::json& scriptExtra,
                     std::uint64_t calls, std::uint64_t denied,
                     std::uint32_t tick)
{
    nlohmann::json fields = scriptExtra.is_object()
        ? scriptExtra : nlohmann::json::object();
    fields["api"] = api;
    fields["calls"] = calls;
    fields["denied"] = denied;
    fields["tick"] = tick;
    emitCapabilityEvent("luau.api.call", "api-use", "luau-api:" + api, tick, fields);
}

} // namespace CapabilityRegistry
