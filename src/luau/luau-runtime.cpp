#include "luau/luau-runtime.h"

#include "creative/creative-lua.h"
#include "gui/ui-scale.h"
#include "gui/ui-typography.h"
#include <cstdio>
#include "replay/replay-world.h"
#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "editor/creative-authoring.h"

#include <nlohmann/json.hpp>
#include <unordered_map>

#include "Luau/Compiler.h"
#include "lua.h"
#include "lualib.h"

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <new>
#include <string>

namespace {

struct RuntimeLimits {
    std::size_t usedBytes = 0;
    std::size_t maximumBytes = 0;
    std::uint64_t safepoints = 0;
    std::uint64_t maximumSafepoints = 0;
    std::string context = "luau_eval";
    std::vector<std::string> capabilities;
};

void* boundedAllocator(void* userdata, void* pointer, std::size_t oldSize,
                       std::size_t newSize)
{
    auto& limits = *static_cast<RuntimeLimits*>(userdata);
    if (newSize == 0) {
        std::free(pointer);
        limits.usedBytes -= std::min(limits.usedBytes, oldSize);
        return nullptr;
    }
    const std::size_t previousSize = pointer ? oldSize : 0;
    const std::size_t retained = limits.usedBytes
        - std::min(limits.usedBytes, previousSize);
    if (newSize > limits.maximumBytes - std::min(limits.maximumBytes, retained))
        return nullptr;
    void* replacement = std::realloc(pointer, newSize);
    if (replacement) {
        limits.usedBytes = retained + newSize;
        return replacement;
    }
    return nullptr;
}

void enforceSafepointLimit(lua_State* state, int)
{
    auto* limits = static_cast<RuntimeLimits*>(lua_callbacks(state)->userdata);
    if (!limits || ++limits->safepoints > limits->maximumSafepoints)
        luaL_error(state, "script exceeded its execution budget");
}

void emit(const char* event, const char* reason, const std::string& message,
          std::size_t sourceBytes, const RuntimeLimits& limits)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important, event, "", reason,
        0,
        {{"source_bytes", sourceBytes}, {"memory_bytes", limits.usedBytes},
         {"memory_limit_bytes", limits.maximumBytes},
         {"safepoints", limits.safepoints},
         {"safepoint_limit", limits.maximumSafepoints},
         {"context", limits.context}, {"message", message}},
        __FILE__, __LINE__, __func__);
}

std::string stackMessage(lua_State* state)
{
    std::size_t length = 0;
    const char* value = lua_tolstring(state, -1, &length);
    return value ? std::string(value, length) : std::string("Luau runtime error");
}

void stripUnsafeLibraries(lua_State* state)
{
    const char* names[] = {"io", "os", "package", "debug", "require",
                           "dofile", "loadfile", "load", "loadstring",
                           "getfenv", "setfenv"};
    for (const char* name : names) {
        lua_pushnil(state);
        lua_setglobal(state, name);
    }
}

bool capabilityAllowed(const RuntimeLimits& limits, const std::string& name)
{
    for (const std::string& granted : limits.capabilities) {
        if (granted == "*" || granted == name)
            return true;
        if (granted.size() >= 3 &&
            granted.compare(granted.size() - 2, 2, ".*") == 0) {
            const std::string prefix = granted.substr(0, granted.size() - 1);
            if (name.rfind(prefix, 0) == 0)
                return true;
        }
    }
    return false;
}

// Wraps one C01 creative.* binding with the runtime capability manifest.
// Empty capability list is default-deny, not allow-all. Upvalue 1 is the
// capability name, upvalue 2 is the original C function.
int gatedCreativeCall(lua_State* state)
{
    auto* limits = static_cast<RuntimeLimits*>(lua_callbacks(state)->userdata);
    std::size_t length = 0;
    const char* nameValue = lua_tolstring(state, lua_upvalueindex(1), &length);
    const std::string name = nameValue
        ? std::string(nameValue, length) : std::string("creative.unknown");
    if (!limits || !capabilityAllowed(*limits, name)) {
        const std::string context = limits ? limits->context : "luau_eval";
        nlohmann::json fields = {
            {"capability", name}, {"api", name},
            {"principal_id", context}, {"context", context},
            {"reason_code", "capability-not-declared"}, {"script_id", context}};
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "luau.api.denied", name, "capability-not-declared", 0, fields,
            __FILE__, __LINE__, __func__);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "creative.capability.denied", name, "capability-not-declared", 0,
            fields, __FILE__, __LINE__, __func__);
        lua_pushnil(state);
        lua_pushstring(state, "capability not declared by this execution context");
        return 2;
    }
    const int args = lua_gettop(state);
    lua_pushvalue(state, lua_upvalueindex(2));
    for (int i = 1; i <= args; ++i)
        lua_pushvalue(state, i);
    lua_call(state, args, LUA_MULTRET);
    const int results = lua_gettop(state) - args;
    for (int i = 0; i < results; ++i) {
        lua_pushvalue(state, args + 1 + i);
        lua_replace(state, 1 + i);
    }
    lua_settop(state, results);
    return results;
}

void pushEditorJson(lua_State* state, const nlohmann::json& value)
{
    if (value.is_null()) { lua_pushnil(state); return; }
    if (value.is_boolean()) { lua_pushboolean(state, value.get<bool>() ? 1 : 0); return; }
    if (value.is_number_integer()) { lua_pushnumber(state, (double)value.get<long long>()); return; }
    if (value.is_number_unsigned()) { lua_pushnumber(state, (double)value.get<unsigned long long>()); return; }
    if (value.is_number_float()) { lua_pushnumber(state, value.get<double>()); return; }
    if (value.is_string()) {
        const std::string text = value.get<std::string>();
        lua_pushlstring(state, text.data(), text.size());
        return;
    }
    if (value.is_array()) {
        lua_newtable(state);
        int index = 1;
        for (const auto& item : value) {
            pushEditorJson(state, item);
            lua_rawseti(state, -2, index++);
        }
        return;
    }
    if (value.is_object()) {
        lua_newtable(state);
        for (auto it = value.begin(); it != value.end(); ++it) {
            lua_pushlstring(state, it.key().data(), it.key().size());
            pushEditorJson(state, it.value());
            lua_rawset(state, -3);
        }
        return;
    }
    lua_pushnil(state);
}

// R-MAP-EDITOR-AGENT-01: Luau editor context endpoint over the same shared
// structured request bridge used by terminal/agent/GUI callers.
int rawEditorRequest(lua_State* state)
{
    std::string payload;
    if (lua_isstring(state, 1)) {
        payload = lua_tostring(state, 1);
    } else if (lua_istable(state, 1)) {
        nlohmann::json request = nlohmann::json::object();
        lua_pushnil(state);
        while (lua_next(state, 1) != 0) {
            if (lua_type(state, -2) == LUA_TSTRING) {
                const std::string key = lua_tostring(state, -2);
                if (lua_isstring(state, -1))
                    request[key] = lua_tostring(state, -1);
                else if (lua_isboolean(state, -1))
                    request[key] = lua_toboolean(state, -1) != 0;
                else if (lua_isnumber(state, -1))
                    request[key] = lua_tonumber(state, -1);
                else if (lua_istable(state, -1)) {
                    request[key] = nlohmann::json::array();
                    const int len = (int)lua_objlen(state, -1);
                    for (int i = 1; i <= len; ++i) {
                        lua_rawgeti(state, -1, i);
                        if (lua_isstring(state, -1))
                            request[key].push_back(lua_tostring(state, -1));
                        lua_pop(state, 1);
                    }
                }
            }
            lua_pop(state, 1);
        }
        payload = request.dump();
    } else {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "editor.request requires JSON string or table");
        return 2;
    }
    Terminal::instance().executeWithRequestId("editor " + payload, "luau-editor");
    nlohmann::json result;
    try {
        result = nlohmann::json::parse(MimitaEditor::lastEditorResultJson());
    } catch (...) {
        result = nlohmann::json{{"ok", false}, {"error", "no_structured_result"}};
    }
    pushEditorJson(state, result);
    return 1;
}

void installEditorBindings(lua_State* state)
{
    lua_newtable(state);
    lua_pushcfunction(state, rawEditorRequest, "editor.request");
    lua_setfield(state, -2, "request");
    lua_setglobal(state, "editor");
}

void wrapCreativeBindings(lua_State* state)
{
    lua_getglobal(state, "creative");
    if (!lua_istable(state, -1)) {
        lua_pop(state, 1);
        return;
    }
    const int table = lua_gettop(state);
    lua_pushnil(state);
    while (lua_next(state, table) != 0) {
        if (lua_type(state, -2) == LUA_TSTRING &&
            lua_type(state, -1) == LUA_TFUNCTION) {
            std::size_t length = 0;
            const char* key = lua_tolstring(state, -2, &length);
            const std::string fieldName = key ? std::string(key, length)
                                              : std::string("unknown");
            // Capability names are registry-qualified (creative.submit), while
            // the C01 table keys are bare (submit). Prefix the capability name so
            // an explicit `creative.*` grant matches and empty manifests deny.
            const std::string capability = "creative." + fieldName;
            lua_pushstring(state, capability.c_str());
            lua_pushvalue(state, table + 2);
            lua_pushcclosure(state, gatedCreativeCall, capability.c_str(), 2);
            lua_setfield(state, table, fieldName.c_str());
        }
        lua_pop(state, 1);
    }
    lua_pop(state, 1);
}

int rawUiGetScale(lua_State* state)
{
    lua_pushnumber(state, UiScale::current());
    return 1;
}

int rawUiSetScale(lua_State* state)
{
    const double requested = luaL_checknumber(state, 1);
    const float actual = UiScale::set(static_cast<float>(requested), "luau_eval", true);
    lua_pushnumber(state, actual);
    return 1;
}

int rawUiGetTypography(lua_State* state)
{
    const nlohmann::json s = UiTypography::status();
    lua_newtable(state);
    lua_pushnumber(state, s.value("text_scale", 1.0)); lua_setfield(state, -2, "text_scale");
    lua_pushnumber(state, s.value("dpi_scale", 1.0)); lua_setfield(state, -2, "dpi_scale");
    lua_pushstring(state, s.value("font_family", "default").c_str()); lua_setfield(state, -2, "font_family");
    const auto& typo = s["typography"];
    lua_pushnumber(state, typo.value("body_size", 16.0)); lua_setfield(state, -2, "body_size");
    lua_pushnumber(state, typo.value("label_size", 16.0)); lua_setfield(state, -2, "label_size");
    lua_pushnumber(state, typo.value("button_size", 16.0)); lua_setfield(state, -2, "button_size");
    lua_pushnumber(state, typo.value("heading_size", 24.0)); lua_setfield(state, -2, "heading_size");
    lua_pushnumber(state, typo.value("small_text_size", 14.0)); lua_setfield(state, -2, "small_text_size");
    lua_pushnumber(state, typo.value("minimum_readable_size", 14.0)); lua_setfield(state, -2, "minimum_readable_size");
    return 1;
}

int rawUiSetTypography(lua_State* state)
{
    if (!lua_istable(state, 1)) {
        lua_pushnil(state);
        return 1;
    }
    auto field = [&](const char* key) -> double {
        lua_getfield(state, 1, key);
        double v = lua_isnumber(state, -1) ? lua_tonumber(state, -1) : 0.0;
        lua_pop(state, 1);
        return v;
    };
    lua_getfield(state, 1, "text_scale");
    if (lua_isnumber(state, -1)) UiTypography::setTextScale(static_cast<float>(lua_tonumber(state, -1)), "luau_eval", true);
    lua_pop(state, 1);
    const char* roles[] = {"body", "label", "button", "heading", "small", nullptr};
    for (int i = 0; roles[i]; ++i) {
        char key[32];
        std::snprintf(key, sizeof(key), "%s_size", roles[i]);
        const double v = field(key);
        if (v > 0.0) UiTypography::setRoleSize(roles[i], static_cast<float>(v), "luau_eval", true);
    }
    lua_getfield(state, 1, "font_family");
    bool familyOk = true;
    if (lua_isstring(state, -1))
        familyOk = UiTypography::setFontFamily(lua_tostring(state, -1), "luau_eval", true);
    lua_pop(state, 1);
    if (!familyOk) {
        lua_pushnil(state);
        return 1;
    }
    lua_pushnumber(state, UiTypography::textScale());
    return 1;
}

void installUiBindings(lua_State* state)
{
    lua_newtable(state);
    lua_pushstring(state, "ui.get_scale");
    lua_pushcfunction(state, rawUiGetScale, "ui.get_scale");
    lua_pushcclosure(state, gatedCreativeCall, "ui.get_scale", 2);
    lua_setfield(state, -2, "get_scale");
    lua_pushstring(state, "ui.set_scale");
    lua_pushcfunction(state, rawUiSetScale, "ui.set_scale");
    lua_pushcclosure(state, gatedCreativeCall, "ui.set_scale", 2);
    lua_setfield(state, -2, "set_scale");
    lua_pushstring(state, "ui.get_typography");
    lua_pushcfunction(state, rawUiGetTypography, "ui.get_typography");
    lua_pushcclosure(state, gatedCreativeCall, "ui.get_typography", 2);
    lua_setfield(state, -2, "get_typography");
    lua_pushstring(state, "ui.set_typography");
    lua_pushcfunction(state, rawUiSetTypography, "ui.set_typography");
    lua_pushcclosure(state, gatedCreativeCall, "ui.set_typography", 2);
    lua_setfield(state, -2, "set_typography");
    lua_setglobal(state, "ui");
}

} // namespace

namespace LuauRuntime {

RunResult execute(const std::string& source, std::size_t memoryLimitBytes,
                  std::uint64_t safepointLimit, const std::string& context,
                  const std::vector<std::string>& capabilities)
{
    RunResult result;
    RuntimeLimits limits{0, std::max<std::size_t>(memoryLimitBytes, 64 * 1024),
                         0, std::max<std::uint64_t>(safepointLimit, 1),
                         context, capabilities};
    if (source.size() > 256 * 1024) {
        result.message = "script source exceeds 256 KiB";
        emit("luau.runtime.compile.failed", "source_limit", result.message,
             source.size(), limits);
        return result;
    }
    std::string bytecode;
    try {
        bytecode = Luau::compile(source);
    } catch (const std::exception& error) {
        result.message = error.what();
        emit("luau.runtime.compile.failed", "compile_error", result.message,
             source.size(), limits);
        return result;
    }
    emit("luau.runtime.compile.succeeded", "compiled", "", source.size(), limits);

    lua_State* state = lua_newstate(boundedAllocator, &limits);
    if (!state) {
        result.message = "script memory limit prevented VM creation";
        emit("luau.runtime.execution.failed", "memory_limit", result.message,
             source.size(), limits);
        return result;
    }
    lua_callbacks(state)->userdata = &limits;
    lua_callbacks(state)->interrupt = enforceSafepointLimit;
    luaL_openlibs(state);
    stripUnsafeLibraries(state);
    MimitaCreative::installLuauBindings(state);
    ReplayWorld::installLuauBindings(state);
    wrapCreativeBindings(state);
    installUiBindings(state);
    installEditorBindings(state);
    luaL_sandbox(state);

    const int loadStatus = luau_load(state, "=mimita-script", bytecode.data(),
                                     bytecode.size(), 0);
    const int callStatus = loadStatus == 0 ? lua_pcall(state, 0, LUA_MULTRET, 0)
                                          : loadStatus;
    result.succeeded = callStatus == 0;
    if (!result.succeeded)
        result.message = stackMessage(state);
    result.memoryBytes = limits.usedBytes;
    result.safepoints = limits.safepoints;
    emit(result.succeeded ? "luau.runtime.execution.succeeded"
                          : "luau.runtime.execution.failed",
         result.succeeded ? "executed" : "runtime_error", result.message,
         source.size(), limits);
    lua_close(state);
    return result;
}

} // namespace LuauRuntime
