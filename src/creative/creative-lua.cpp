// C01 creative kernel Luau bindings. Exposes the same operation envelope and
// query/undo/redo/fork migration surface as the console command.
#include "creative/creative-lua.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "creative/creative-audio.h"
#include "creative/creative-kernel.h"
#include "creative/creative-service.h"
#include "creative/creative-time.h"
#include "luau/capability-registry.h"
#include "lua.h"
#include "lualib.h"

namespace MimitaCreative {

namespace {

using json = nlohmann::json;

json luaValueToJson(lua_State* state, int index, int depth)
{
    if (depth > 16) return nullptr;
    const int type = lua_type(state, index);
    if (type == LUA_TNIL) return nullptr;
    if (type == LUA_TBOOLEAN) return lua_toboolean(state, index) != 0;
    if (type == LUA_TNUMBER) {
        const double value = lua_tonumber(state, index);
        if (std::isfinite(value) && std::floor(value) == value &&
            std::fabs(value) < 9.0e15)
            return static_cast<std::int64_t>(value);
        return value;
    }
    if (type == LUA_TSTRING) {
        std::size_t length = 0;
        const char* text = lua_tolstring(state, index, &length);
        return text ? std::string(text, length) : std::string();
    }
    if (type == LUA_TTABLE) {
        const int absolute = index < 0 ? lua_gettop(state) + index + 1 : index;
        bool allArray = true;
        int count = 0;
        lua_pushnil(state);
        while (lua_next(state, absolute) != 0) {
            ++count;
            if (lua_type(state, -2) != LUA_TNUMBER) allArray = false;
            lua_pop(state, 1);
        }
        if (allArray && count > 0) {
            json array = json::array();
            for (int i = 1; i <= count; ++i) {
                lua_rawgeti(state, absolute, i);
                array.push_back(luaValueToJson(state, -1, depth + 1));
                lua_pop(state, 1);
            }
            return array;
        }
        json object = json::object();
        lua_pushnil(state);
        while (lua_next(state, absolute) != 0) {
            std::string key;
            if (lua_type(state, -2) == LUA_TSTRING) {
                std::size_t length = 0;
                const char* text = lua_tolstring(state, -2, &length);
                key = text ? std::string(text, length) : std::string();
            } else {
                lua_pop(state, 1);
                continue;
            }
            object[key] = luaValueToJson(state, -1, depth + 1);
            lua_pop(state, 1);
        }
        return object;
    }
    return nullptr;
}

void jsonToLua(lua_State* state, const json& value)
{
    if (value.is_null()) {
        lua_pushnil(state);
    } else if (value.is_boolean()) {
        lua_pushboolean(state, value.get<bool>() ? 1 : 0);
    } else if (value.is_number_unsigned()) {
        lua_pushnumber(state, static_cast<double>(value.get<std::uint64_t>()));
    } else if (value.is_number_integer()) {
        lua_pushnumber(state, static_cast<double>(value.get<std::int64_t>()));
    } else if (value.is_number_float()) {
        lua_pushnumber(state, value.get<double>());
    } else if (value.is_string()) {
        lua_pushstring(state, value.get<std::string>().c_str());
    } else if (value.is_array()) {
        lua_createtable(state, static_cast<int>(value.size()), 0);
        int index = 1;
        for (const auto& item : value) {
            jsonToLua(state, item);
            lua_rawseti(state, -2, index++);
        }
    } else if (value.is_object()) {
        lua_createtable(state, 0, static_cast<int>(value.size()));
        for (auto it = value.begin(); it != value.end(); ++it) {
            lua_pushstring(state, it.key().c_str());
            jsonToLua(state, it.value());
            lua_settable(state, -3);
        }
    } else {
        lua_pushnil(state);
    }
}

std::string tableString(lua_State* state, int tableIndex, const char* key,
                        const std::string& fallback = "")
{
    lua_getfield(state, tableIndex, key);
    std::string out = fallback;
    if (lua_type(state, -1) == LUA_TSTRING) {
        std::size_t length = 0;
        const char* text = lua_tolstring(state, -1, &length);
        if (text) out.assign(text, length);
    }
    lua_pop(state, 1);
    return out;
}

bool tableNumber(lua_State* state, int tableIndex, const char* key,
                 double& out)
{
    lua_getfield(state, tableIndex, key);
    const bool present = lua_type(state, -1) == LUA_TNUMBER;
    if (present) out = lua_tonumber(state, -1);
    lua_pop(state, 1);
    return present;
}

json tableJson(lua_State* state, int tableIndex, const char* key)
{
    lua_getfield(state, tableIndex, key);
    json out = luaValueToJson(state, -1, 0);
    lua_pop(state, 1);
    return out;
}

void pushResult(lua_State* state, const OperationResult& result)
{
    bool ok = true;
    json parsed = json::parse(result.result_json.empty() ? "{}" : result.result_json,
                              nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) parsed = json::object();
    parsed["accepted"] = result.accepted;
    parsed["rejected"] = result.rejected;
    parsed["conflict"] = result.conflict;
    parsed["restored"] = result.restored;
    parsed["operation_id"] = result.operation_id;
    parsed["project_id"] = result.project_id;
    parsed["branch_id"] = result.branch_id;
    parsed["operation_type"] = result.operation_type;
    parsed["stage"] = result.stage;
    parsed["reason_code"] = result.reason_code;
    parsed["reason"] = result.reason;
    parsed["revision"] = result.revision;
    parsed["server_seq"] = result.server_seq;
    parsed["current_revision"] = result.current_revision;
    parsed["content_hash"] = result.content_hash;
    parsed["normalized_hash"] = result.normalized_hash;
    jsonToLua(state, parsed);
    (void)ok;
}

int lCreateProject(lua_State* state)
{
    if (lua_gettop(state) < 1 || lua_type(state, 1) != LUA_TTABLE) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "create_project requires an options table");
        return 2;
    }
    const int table = 1;
    const std::string projectId = tableString(state, table, "project_id");
    const std::string kind = tableString(state, table, "kind", "test");
    const std::string owner = tableString(state, table, "owner", "local");
    const std::string name = tableString(state, table, "name", projectId);
    const std::string client = tableString(state, table, "client_id", "lua");
    const std::string session = tableString(state, table, "session_id", "lua");
    const OperationResult result = CreativeKernel::instance().createProject(
        projectId, kind, owner, name, client, session, "lua");
    pushResult(state, result);
    return 1;
}

int lOpenProject(lua_State* state)
{
    std::string projectId;
    std::string branchId = "main";
    std::string client = "lua";
    std::string session = "lua";
    if (lua_gettop(state) >= 1 && lua_type(state, 1) == LUA_TSTRING) {
        std::size_t length = 0;
        const char* text = lua_tolstring(state, 1, &length);
        projectId = text ? std::string(text, length) : std::string();
        if (lua_gettop(state) >= 2 && lua_type(state, 2) == LUA_TSTRING) {
            const char* branch = lua_tolstring(state, 2, &length);
            branchId = branch ? std::string(branch, length) : "main";
        }
    } else if (lua_gettop(state) >= 1 && lua_type(state, 1) == LUA_TTABLE) {
        projectId = tableString(state, 1, "project_id");
        branchId = tableString(state, 1, "branch_id", "main");
        client = tableString(state, 1, "client_id", "lua");
        session = tableString(state, 1, "session_id", "lua");
    }
    pushResult(state, CreativeKernel::instance().openProject(
        projectId, branchId, client, session, "lua"));
    return 1;
}

int lSubmit(lua_State* state)
{
    if (lua_gettop(state) < 1 || lua_type(state, 1) != LUA_TTABLE) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "submit requires an operation table");
        return 2;
    }
    const int table = 1;
    OperationRequest request;
    request.schema_version = tableString(state, table, "schema_version", "2");
    request.operation_id = tableString(state, table, "operation_id");
    request.project_id = tableString(state, table, "project_id");
    request.branch_id = tableString(state, table, "branch_id", "main");
    request.operation_type = tableString(state, table, "operation_type");
    request.author = tableString(state, table, "author",
        tableString(state, table, "principal_id",
                    tableString(state, table, "author_user_id")));
    request.client_id = tableString(state, table, "client_id", "lua");
    request.session_id = tableString(state, table, "session_id", "lua");
    request.interface_name = "lua";
    request.target_object_id = tableString(state, table, "target_object_id");
    request.target_property = tableString(state, table, "target_property");
    double number = 0.0;
    if (tableNumber(state, table, "client_tick", number))
        request.client_tick = static_cast<std::uint64_t>(number);
    if (tableNumber(state, table, "base_revision", number)) {
        request.base_revision = static_cast<std::uint64_t>(number);
    } else {
        const ProjectQuery query = CreativeKernel::instance().queryProject(
            request.project_id, request.branch_id);
        request.base_revision = query.found ? query.revision : 0;
    }
    if (lua_getfield(state, table, "args") == LUA_TTABLE) {
        request.args_json = luaValueToJson(state, -1, 0).dump();
    } else if (lua_type(state, -1) == LUA_TSTRING) {
        std::size_t length = 0;
        const char* text = lua_tolstring(state, -1, &length);
        request.args_json = text ? std::string(text, length) : "{}";
    }
    lua_pop(state, 1);
    if (request.args_json.empty()) request.args_json = "{}";
    pushResult(state, CreativeKernel::instance().submit(request));
    return 1;
}

int lHash(lua_State* state)
{
    const std::string projectId = lua_gettop(state) >= 1 && lua_type(state, 1) == LUA_TSTRING
        ? lua_tolstring(state, 1, nullptr) : "";
    const std::string branch = lua_gettop(state) >= 2 && lua_type(state, 2) == LUA_TSTRING
        ? lua_tolstring(state, 2, nullptr) : "main";
    const ProjectQuery query = CreativeKernel::instance().queryProject(projectId, branch);
    lua_pushstring(state, query.found ? query.content_hash.c_str() : "");
    return 1;
}

int lRevision(lua_State* state)
{
    const std::string projectId = lua_gettop(state) >= 1 && lua_type(state, 1) == LUA_TSTRING
        ? lua_tolstring(state, 1, nullptr) : "";
    const std::string branch = lua_gettop(state) >= 2 && lua_type(state, 2) == LUA_TSTRING
        ? lua_tolstring(state, 2, nullptr) : "main";
    const ProjectQuery query = CreativeKernel::instance().queryProject(projectId, branch);
    lua_pushnumber(state, static_cast<double>(query.found ? query.revision : 0));
    return 1;
}

int lInfo(lua_State* state)
{
    const std::string projectId = lua_gettop(state) >= 1 && lua_type(state, 1) == LUA_TSTRING
        ? lua_tolstring(state, 1, nullptr) : "";
    const std::string branch = lua_gettop(state) >= 2 && lua_type(state, 2) == LUA_TSTRING
        ? lua_tolstring(state, 2, nullptr) : "main";
    const ProjectQuery query = CreativeKernel::instance().queryProject(projectId, branch);
    json parsed = json::parse(query.info_json.empty() ? "{}" : query.info_json,
                              nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) parsed = json::object();
    parsed["found"] = query.found;
    jsonToLua(state, parsed);
    return 1;
}

int lState(lua_State* state)
{
    const std::string projectId = lua_gettop(state) >= 1 && lua_type(state, 1) == LUA_TSTRING
        ? lua_tolstring(state, 1, nullptr) : "";
    const std::string branch = lua_gettop(state) >= 2 && lua_type(state, 2) == LUA_TSTRING
        ? lua_tolstring(state, 2, nullptr) : "main";
    const ProjectQuery query = CreativeKernel::instance().queryProject(projectId, branch);
    lua_pushstring(state, query.found ? query.state_json.c_str() : "");
    return 1;
}

int lHistory(lua_State* state)
{
    const std::string projectId = lua_gettop(state) >= 1 && lua_type(state, 1) == LUA_TSTRING
        ? lua_tolstring(state, 1, nullptr) : "";
    const std::string branch = lua_gettop(state) >= 2 && lua_type(state, 2) == LUA_TSTRING
        ? lua_tolstring(state, 2, nullptr) : "main";
    const ProjectQuery query = CreativeKernel::instance().queryProject(projectId, branch, true);
    lua_pushstring(state, query.found ? query.history_json.c_str() : "");
    return 1;
}

int lUndo(lua_State* state)
{
    const std::string projectId = lua_gettop(state) >= 1 && lua_type(state, 1) == LUA_TSTRING
        ? lua_tolstring(state, 1, nullptr) : "";
    const std::string author = lua_gettop(state) >= 2 && lua_type(state, 2) == LUA_TSTRING
        ? lua_tolstring(state, 2, nullptr) : "";
    std::string branch = "main";
    std::string target;
    if (lua_gettop(state) >= 3 && lua_type(state, 3) == LUA_TSTRING) {
        const char* third = lua_tolstring(state, 3, nullptr);
        std::string value = third ? third : "";
        if (value == "main" || value.find('/') == std::string::npos)
            branch = value;
    }
    if (lua_gettop(state) >= 4 && lua_type(state, 4) == LUA_TSTRING)
        target = lua_tolstring(state, 4, nullptr);
    pushResult(state, CreativeKernel::instance().undo(
        projectId, author, branch, target, "lua", "lua", 0));
    return 1;
}

int lRedo(lua_State* state)
{
    const std::string projectId = lua_gettop(state) >= 1 && lua_type(state, 1) == LUA_TSTRING
        ? lua_tolstring(state, 1, nullptr) : "";
    const std::string author = lua_gettop(state) >= 2 && lua_type(state, 2) == LUA_TSTRING
        ? lua_tolstring(state, 2, nullptr) : "";
    std::string branch = "main";
    std::string target;
    if (lua_gettop(state) >= 3 && lua_type(state, 3) == LUA_TSTRING) {
        const char* third = lua_tolstring(state, 3, nullptr);
        std::string value = third ? third : "";
        if (value.find('/') == std::string::npos) branch = value;
    }
    if (lua_gettop(state) >= 4 && lua_type(state, 4) == LUA_TSTRING)
        target = lua_tolstring(state, 4, nullptr);
    pushResult(state, CreativeKernel::instance().redo(
        projectId, author, branch, target, "lua", "lua", 0));
    return 1;
}

int lFork(lua_State* state)
{
    if (lua_gettop(state) < 1 || lua_type(state, 1) != LUA_TTABLE) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "fork requires an options table");
        return 2;
    }
    const int table = 1;
    const std::string source = tableString(state, table, "source_project_id");
    const std::string newProject = tableString(state, table, "new_project_id");
    const std::string author = tableString(state, table, "author", "local");
    const std::string sourceBranch = tableString(state, table, "source_branch", "main");
    const std::string targetBranch = tableString(state, table, "target_branch", "main");
    double base = 0.0;
    tableNumber(state, table, "base_revision", base);
    pushResult(state, CreativeKernel::instance().forkProject(
        source, newProject, author, sourceBranch, targetBranch,
        "lua", "lua", static_cast<std::uint64_t>(base)));
    return 1;
}

int lSetView(lua_State* state)
{
    const std::string projectId = lua_gettop(state) >= 1 && lua_type(state, 1) == LUA_TSTRING
        ? lua_tolstring(state, 1, nullptr) : "";
    const std::string session = lua_gettop(state) >= 2 && lua_type(state, 2) == LUA_TSTRING
        ? lua_tolstring(state, 2, nullptr) : "lua";
    const std::string key = lua_gettop(state) >= 3 && lua_type(state, 3) == LUA_TSTRING
        ? lua_tolstring(state, 3, nullptr) : "";
    const json value = lua_gettop(state) >= 4
        ? luaValueToJson(state, 4, 0) : json(nullptr);
    lua_pushboolean(state, CreativeKernel::instance().setView(
        projectId, session, key, value.dump()) ? 1 : 0);
    return 1;
}

int lMigrate(lua_State* state)
{
    const std::string projectId = lua_gettop(state) >= 1 && lua_type(state, 1) == LUA_TSTRING
        ? lua_tolstring(state, 1, nullptr) : "";
    double target = 2.0;
    if (lua_gettop(state) >= 2) target = lua_tonumber(state, 2);
    pushResult(state, CreativeKernel::instance().migrateProject(
        projectId, static_cast<int>(target), "lua", 0));
    return 1;
}

int lList(lua_State* state)
{
    const auto projects = CreativeKernel::instance().listProjects();
    jsonToLua(state, json(projects));
    return 1;
}

json luaOptionsToArgs(lua_State* state, int table, const std::set<std::string>& reserved)
{
    json out = json::object();
    const int absolute = table < 0 ? lua_gettop(state) + table + 1 : table;
    lua_pushnil(state);
    while (lua_next(state, absolute) != 0) {
        if (lua_type(state, -2) == LUA_TSTRING) {
            std::size_t length = 0;
            const char* keyText = lua_tolstring(state, -2, &length);
            const std::string key = keyText ? std::string(keyText, length) : std::string();
            if (reserved.count(key) == 0) {
                const int valueType = lua_type(state, -1);
                if (valueType != LUA_TFUNCTION && valueType != LUA_TNIL)
                    out[key] = luaValueToJson(state, -1, 0);
            }
        }
        lua_pop(state, 1);
    }
    return out;
}

void emitCreativeCapability(const std::string& name, bool ok,
                            const json& extra = json::object())
{
    CapabilityRegistry::Principal principal;
    principal.id = "lua-local";
    principal.permissions.insert("*");
    json fields = extra.is_object() ? extra : json::object();
    fields["accepted"] = ok;
    fields["result"] = ok ? "ok" : "rejected";
    CapabilityRegistry::emitCalled(name, principal, "lua",
                                   CapabilityRegistry::argsDigest(fields.dump()),
                                   0.0, 0, fields);
}

OperationRequest luaRequestFromTable(lua_State* state, int table,
                                     const std::string& operationType)
{
    static std::uint64_t generatedCounter = 0;
    OperationRequest request;
    request.schema_version = tableString(state, table, "schema_version", "2");
    request.operation_type = operationType;
    request.project_id = tableString(state, table, "project_id");
    request.operation_id = tableString(state, table, "operation_id");
    if (request.operation_id.empty())
        request.operation_id = "lua-" + operationType + "-" + std::to_string(++generatedCounter);
    request.branch_id = tableString(state, table, "branch_id", "main");
    request.author = tableString(state, table, "author",
        tableString(state, table, "principal_id", tableString(state, table, "author_user_id", "local")));
    request.client_id = tableString(state, table, "client_id", "lua");
    request.session_id = tableString(state, table, "session_id", "lua");
    request.interface_name = "lua";
    request.target_object_id = tableString(state, table, "target_object_id",
        tableString(state, table, "target_id"));
    request.target_property = tableString(state, table, "target_property",
        tableString(state, table, "property"));
    double number = 0.0;
    if (tableNumber(state, table, "base_revision", number))
        request.base_revision = static_cast<std::uint64_t>(number);
    else {
        const ProjectQuery query = CreativeKernel::instance().queryProject(
            request.project_id, request.branch_id);
        request.base_revision = query.found ? query.revision : 0;
    }
    bool hasExplicitArgs = false;
    lua_getfield(state, table, "args");
    if (lua_istable(state, -1)) {
        request.args_json = luaValueToJson(state, -1, 0).dump();
        hasExplicitArgs = true;
    } else if (lua_isstring(state, -1)) {
        request.args_json = lua_tostring(state, -1);
        hasExplicitArgs = true;
    }
    lua_pop(state, 1);
    if (!hasExplicitArgs) {
        static const std::set<std::string> reserved = {
            "project_id", "operation_id", "author", "principal_id",
            "author_user_id", "branch_id", "client_id", "session_id",
            "interface_name", "base_revision", "target_id", "target_object_id",
            "property", "target_property", "args", "interpolator"};
        request.args_json = luaOptionsToArgs(state, table, reserved).dump();
    }
    return request;
}

int lSubmitConvenience(lua_State* state, const char* operationType,
                       const char* capabilityName)
{
    if (lua_gettop(state) < 1 || lua_type(state, 1) != LUA_TTABLE) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "operation requires an options table");
        return 2;
    }
    const OperationRequest request = luaRequestFromTable(state, 1, operationType);
    const OperationResult result = CreativeKernel::instance().submit(request);
    emitCreativeCapability(capabilityName, result.accepted,
                           json{{"operation_id", request.operation_id},
                                {"project_id", request.project_id},
                                {"operation_type", request.operation_type},
                                {"revision", result.revision},
                                {"reason_code", result.reason_code}});
    pushResult(state, result);
    return 1;
}

int lPropertyDefine(lua_State* state)
{
    return lSubmitConvenience(state, "property.define", "creative.property_define");
}

int lPropertyKeyframe(lua_State* state)
{
    return lSubmitConvenience(state, "property.keyframe", "creative.property_keyframe");
}

int lTimelineCreate(lua_State* state)
{
    return lSubmitConvenience(state, "timeline.create", "creative.timeline_create");
}

int lTimelineTrack(lua_State* state)
{
    return lSubmitConvenience(state, "timeline.track", "creative.timeline_track");
}

int lTimelineClip(lua_State* state)
{
    return lSubmitConvenience(state, "timeline.clip", "creative.timeline_clip");
}

int lTimelineMarker(lua_State* state)
{
    return lSubmitConvenience(state, "timeline.marker", "creative.timeline_marker");
}

int lTimelineRemap(lua_State* state)
{
    return lSubmitConvenience(state, "timeline.remap", "creative.timeline_remap");
}

double parseRationalDouble(const std::string& text)
{
    std::size_t slash = text.find('/');
    try {
        if (slash == std::string::npos) return std::stod(text);
        const double num = std::stod(text.substr(0, slash));
        const double den = std::stod(text.substr(slash + 1));
        return den == 0.0 ? 0.0 : num / den;
    } catch (...) {
        return 0.0;
    }
}

bool callLuaInterpolator(lua_State* state, int ref, const json& from,
                         const json& to, double t, const std::string& id,
                         json& out, std::string& error)
{
    lua_getref(state, ref);
    jsonToLua(state, from);
    jsonToLua(state, to);
    lua_pushnumber(state, t);
    lua_pushlstring(state, id.c_str(), id.size());
    const int status = lua_pcall(state, 4, 1, 0);
    if (status != 0) {
        const char* message = lua_tostring(state, -1);
        error = message ? message : "custom Lua interpolator failed";
        lua_pop(state, 1);
        return false;
    }
    out = luaValueToJson(state, -1, 0);
    lua_pop(state, 1);
    return true;
}

int lEvaluateProperty(lua_State* state)
{
    if (lua_gettop(state) < 1 || lua_type(state, 1) != LUA_TTABLE) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "evaluate_property requires an options table");
        return 2;
    }
    const int table = 1;
    const std::string projectId = tableString(state, table, "project_id");
    const std::string targetId = tableString(state, table, "target_id",
        tableString(state, table, "target_object_id"));
    const std::string property = tableString(state, table, "property",
        tableString(state, table, "target_property"));
    const std::string branchId = tableString(state, table, "branch_id", "main");
    double timeNumber = 0.0;
    if (!tableNumber(state, table, "time_us", timeNumber)) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "evaluate_property requires numeric time_us");
        return 2;
    }
    int interpolatorRef = LUA_NOREF;
    if (lua_gettop(state) >= 2 && lua_isfunction(state, 2)) {
        lua_pushvalue(state, 2);
        interpolatorRef = lua_ref(state, -1);
        lua_pop(state, 1);
    } else {
        lua_getfield(state, table, "interpolator");
        if (lua_isfunction(state, -1)) {
            interpolatorRef = lua_ref(state, -1);
            lua_pop(state, 1);
        } else {
            lua_pop(state, 1);
        }
    }
    CustomInterpolationFn luaInterpolator;
    const CustomInterpolationFn* callback = nullptr;
    if (interpolatorRef != LUA_NOREF) {
        luaInterpolator = [state, interpolatorRef](const json& from, const json& to,
                                                   double t, const std::string& id) {
            json first;
            json second;
            std::string error;
            if (!callLuaInterpolator(state, interpolatorRef, from, to, t, id, first, error))
                throw std::runtime_error(error);
            if (!callLuaInterpolator(state, interpolatorRef, from, to, t, id, second, error))
                throw std::runtime_error(error);
            if (first != second)
                throw std::runtime_error("custom Lua interpolator is not deterministic");
            return first;
        };
        callback = &luaInterpolator;
    }
    const PropertyEvaluation evaluation = evaluateProperty(
        projectId, targetId, property,
        static_cast<std::int64_t>(timeNumber), branchId, callback);
    if (interpolatorRef != LUA_NOREF)
        lua_unref(state, interpolatorRef);
    emitCreativeCapability("creative.evaluate_property", evaluation.ok,
                           json{{"project_id", projectId},
                                {"target_id", targetId},
                                {"property", property},
                                {"time_us", static_cast<std::int64_t>(timeNumber)},
                                {"error", evaluation.error}});
    json result;
    if (evaluation.ok) {
        result = json{{"ok", true},
                      {"value_json", evaluation.value_json},
                      {"value", json::parse(evaluation.value_json)},
                      {"type", evaluation.type},
                      {"interpolation", evaluation.interpolation},
                      {"target_id", targetId},
                      {"property", property},
                      {"time_us", static_cast<std::int64_t>(timeNumber)},
                      {"revision", evaluation.revision},
                      {"content_hash", evaluation.content_hash}};
    } else {
        result = json{{"ok", false}, {"error", evaluation.error},
                      {"target_id", targetId}, {"property", property},
                      {"time_us", static_cast<std::int64_t>(timeNumber)}};
    }
    jsonToLua(state, result);
    return 1;
}

int lTimelineSeek(lua_State* state)
{
    if (lua_gettop(state) < 1 || lua_type(state, 1) != LUA_TTABLE) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "timeline_seek requires an options table");
        return 2;
    }
    const int table = 1;
    const std::string projectId = tableString(state, table, "project_id");
    const std::string timelineId = tableString(state, table, "timeline_id");
    const std::string trackId = tableString(state, table, "track_id");
    const std::string branchId = tableString(state, table, "branch_id", "main");
    double timelineNumber = 0.0;
    if (!tableNumber(state, table, "timeline_us", timelineNumber)) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "timeline_seek requires numeric timeline_us");
        return 2;
    }
    std::string fpsText = "24";
    lua_getfield(state, table, "fps");
    if (lua_type(state, -1) == LUA_TSTRING) {
        std::size_t length = 0;
        const char* text = lua_tolstring(state, -1, &length);
        if (text) fpsText.assign(text, length);
    } else if (lua_type(state, -1) == LUA_TNUMBER) {
        const double value = lua_tonumber(state, -1);
        if (std::isfinite(value) && std::floor(value) == value)
            fpsText = std::to_string(static_cast<long long>(value));
        else
            fpsText = std::to_string(value);
    }
    lua_pop(state, 1);
    const TimelineSeekResult seek = seekTimeline(
        projectId, timelineId,
        static_cast<std::int64_t>(timelineNumber), trackId, fpsText, branchId);
    emitCreativeCapability("creative.timeline_seek", seek.ok,
                           json{{"project_id", projectId},
                                {"timeline_id", timelineId},
                                {"timeline_us", static_cast<std::int64_t>(timelineNumber)},
                                {"error", seek.error}});
    json result;
    if (seek.ok) {
        result = json{{"ok", true},
                      {"project_id", seek.project_id},
                      {"timeline_id", seek.timeline_id},
                      {"track_id", seek.track_id},
                      {"clip_id", seek.clip_id},
                      {"timeline_us", seek.timeline_us},
                      {"timeline_time", seek.timeline_time},
                      {"timeline_seconds", Rational(seek.timeline_us, 1000000).toDouble()},
                      {"source_time", seek.source_time},
                      {"source_seconds", parseRationalDouble(seek.source_time)},
                      {"source_us", seek.source_us},
                      {"output_frame", seek.output_frame},
                      {"fps", seek.fps},
                      {"has_remap", seek.has_remap},
                      {"revision", seek.revision},
                      {"content_hash", seek.content_hash}};
    } else {
        result = json{{"ok", false}, {"error", seek.error}};
    }
    jsonToLua(state, result);
    return 1;
}

int lAudioImport(lua_State* state)
{
    return lSubmitConvenience(state, "audio.import", "creative.audio_import");
}

int lAudioClip(lua_State* state)
{
    return lSubmitConvenience(state, "audio.clip", "creative.audio_clip");
}

int lAudioAnnotation(lua_State* state)
{
    return lSubmitConvenience(state, "audio.annotation", "creative.audio_annotation");
}

int lAudioWaveform(lua_State* state)
{
    if (lua_gettop(state) < 1 || lua_type(state, 1) != LUA_TTABLE) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "audio_waveform requires an options table");
        return 2;
    }
    const int table = 1;
    const std::string projectId = tableString(state, table, "project_id");
    const std::string assetId = tableString(state, table, "asset_id");
    const std::string branchId = tableString(state, table, "branch_id", "main");
    double bucketsNumber = 256.0;
    tableNumber(state, table, "buckets", bucketsNumber);
    const AudioWaveformResult result = generateWaveformForAsset(
        projectId, assetId,
        static_cast<std::uint32_t>(std::max(1.0, bucketsNumber)), branchId);
    emitCreativeCapability("creative.audio_waveform", result.ok,
                           json{{"project_id", projectId}, {"asset_id", assetId},
                                {"error", result.error}});
    json out = result.ok ? result.waveform
                         : json{{"ok", false}, {"error", result.error}};
    out["ok"] = result.ok;
    out["asset_id"] = assetId;
    jsonToLua(state, out);
    return 1;
}

int lAudioMix(lua_State* state)
{
    if (lua_gettop(state) < 1 || lua_type(state, 1) != LUA_TTABLE) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "audio_mix requires an options table");
        return 2;
    }
    const int table = 1;
    const std::string projectId = tableString(state, table, "project_id");
    const std::string timelineId = tableString(state, table, "timeline_id");
    const std::string branchId = tableString(state, table, "branch_id", "main");
    double startNumber = 0.0;
    double endNumber = 0.0;
    tableNumber(state, table, "start_us", startNumber);
    tableNumber(state, table, "end_us", endNumber);
    const AudioMixRuntimeResult result = mixProjectAudio(
        projectId, timelineId, static_cast<std::int64_t>(startNumber),
        static_cast<std::int64_t>(endNumber), branchId);
    emitCreativeCapability("creative.audio_mix", result.ok,
                           json{{"project_id", projectId},
                                {"timeline_id", timelineId},
                                {"error", result.error}});
    json out = result.ok ? result.stats
                         : json{{"ok", false}, {"error", result.error}};
    out["ok"] = result.ok;
    jsonToLua(state, out);
    return 1;
}

int lAudioSeek(lua_State* state)
{
    if (lua_gettop(state) < 1 || lua_type(state, 1) != LUA_TTABLE) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "audio_seek requires an options table");
        return 2;
    }
    const int table = 1;
    const std::string projectId = tableString(state, table, "project_id");
    const std::string clipId = tableString(state, table, "clip_id");
    const std::string fpsText = tableString(state, table, "fps", "24");
    const std::string branchId = tableString(state, table, "branch_id", "main");
    double timelineNumber = 0.0;
    if (!tableNumber(state, table, "timeline_us", timelineNumber)) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "audio_seek requires numeric timeline_us");
        return 2;
    }
    const AudioSyncResult result = audioProjectSync(
        projectId, clipId, static_cast<std::int64_t>(timelineNumber), fpsText,
        branchId);
    emitCreativeCapability("creative.audio_seek", result.ok,
                           json{{"project_id", projectId}, {"clip_id", clipId},
                                {"timeline_us", static_cast<std::int64_t>(timelineNumber)},
                                {"error", result.error}});
    json out = result.ok ? result.fields
                         : json{{"ok", false}, {"error", result.error}};
    out["ok"] = result.ok;
    jsonToLua(state, out);
    return 1;
}

int lAudioPlay(lua_State* state)
{
    if (lua_gettop(state) < 1 || lua_type(state, 1) != LUA_TTABLE) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "audio_play requires an options table");
        return 2;
    }
    const int table = 1;
    const std::string projectId = tableString(state, table, "project_id");
    const std::string clipId = tableString(state, table, "clip_id");
    const std::string branchId = tableString(state, table, "branch_id", "main");
    double timelineNumber = 0.0;
    tableNumber(state, table, "timeline_us", timelineNumber);
    const AudioTransportResult result = audioTransportPlay(
        projectId, clipId, static_cast<std::int64_t>(timelineNumber), branchId);
    emitCreativeCapability("creative.audio_play", result.ok,
                           json{{"project_id", projectId}, {"clip_id", clipId},
                                {"error", result.error}});
    json out = result.ok ? result.fields
                         : json{{"ok", false}, {"error", result.error}};
    out["ok"] = result.ok;
    jsonToLua(state, out);
    return 1;
}

int lAudioTransportSeek(lua_State* state)
{
    if (lua_gettop(state) < 1 || lua_type(state, 1) != LUA_TTABLE) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "audio_transport_seek requires an options table");
        return 2;
    }
    const int table = 1;
    const std::string projectId = tableString(state, table, "project_id");
    const std::string clipId = tableString(state, table, "clip_id");
    const std::string branchId = tableString(state, table, "branch_id", "main");
    double timelineNumber = 0.0;
    tableNumber(state, table, "timeline_us", timelineNumber);
    const AudioTransportResult result = audioTransportSeek(
        projectId, clipId, static_cast<std::int64_t>(timelineNumber), branchId);
    emitCreativeCapability("creative.audio_transport_seek", result.ok,
                           json{{"project_id", projectId}, {"clip_id", clipId},
                                {"error", result.error}});
    json out = result.ok ? result.fields
                         : json{{"ok", false}, {"error", result.error}};
    out["ok"] = result.ok;
    jsonToLua(state, out);
    return 1;
}

int lAudioStop(lua_State* state)
{
    const AudioTransportResult result = audioTransportStop();
    emitCreativeCapability("creative.audio_stop", result.ok);
    jsonToLua(state, result.fields);
    return 1;
}

int lAudioExport(lua_State* state)
{
    if (lua_gettop(state) < 1 || lua_type(state, 1) != LUA_TTABLE) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "audio_export requires an options table");
        return 2;
    }
    const int table = 1;
    const std::string projectId = tableString(state, table, "project_id");
    const std::string timelineId = tableString(state, table, "timeline_id");
    const std::string path = tableString(state, table, "path");
    const std::string branchId = tableString(state, table, "branch_id", "main");
    double startNumber = 0.0;
    double endNumber = 0.0;
    tableNumber(state, table, "start_us", startNumber);
    tableNumber(state, table, "end_us", endNumber);
    const AudioExportResult result = exportProjectAudio(
        projectId, timelineId, path, static_cast<std::int64_t>(startNumber),
        static_cast<std::int64_t>(endNumber), branchId);
    emitCreativeCapability("creative.audio_export", result.ok,
                           json{{"project_id", projectId},
                                {"timeline_id", timelineId},
                                {"path", path},
                                {"error", result.error}});
    json out = result.ok
        ? json{{"ok", true}, {"path", result.path}, {"sha256", result.sha256},
               {"mix_hash", result.mix_hash}, {"output_frames", result.frames},
               {"bytes", result.bytes}, {"sample_rate", result.sample_rate},
               {"channels", result.channels}, {"duration_us", result.duration_us},
               {"duration_ms", result.duration_ms},
               {"clipped_samples", result.clipped_samples},
               {"peak", result.peak}, {"rms", result.rms},
               {"full_decode", result.full_decode}, {"elapsed_ms", result.elapsed_ms}}
        : json{{"ok", false}, {"error", result.error}};
    jsonToLua(state, out);
    return 1;
}

} // anonymous namespace

void installLuauBindings(lua_State* state)
{
    lua_createtable(state, 0, 16);
    lua_pushcfunction(state, lCreateProject, "creative.create_project");
    lua_setfield(state, -2, "create_project");
    lua_pushcfunction(state, lOpenProject, "creative.open_project");
    lua_setfield(state, -2, "open_project");
    lua_pushcfunction(state, lSubmit, "creative.submit");
    lua_setfield(state, -2, "submit");
    lua_pushcfunction(state, lHash, "creative.hash");
    lua_setfield(state, -2, "hash");
    lua_pushcfunction(state, lRevision, "creative.revision");
    lua_setfield(state, -2, "revision");
    lua_pushcfunction(state, lInfo, "creative.info");
    lua_setfield(state, -2, "info");
    lua_pushcfunction(state, lState, "creative.state");
    lua_setfield(state, -2, "state");
    lua_pushcfunction(state, lHistory, "creative.history");
    lua_setfield(state, -2, "history");
    lua_pushcfunction(state, lUndo, "creative.undo");
    lua_setfield(state, -2, "undo");
    lua_pushcfunction(state, lRedo, "creative.redo");
    lua_setfield(state, -2, "redo");
    lua_pushcfunction(state, lFork, "creative.fork");
    lua_setfield(state, -2, "fork");
    lua_pushcfunction(state, lSetView, "creative.set_view");
    lua_setfield(state, -2, "set_view");
    lua_pushcfunction(state, lMigrate, "creative.migrate");
    lua_setfield(state, -2, "migrate");
    lua_pushcfunction(state, lList, "creative.list");
    lua_setfield(state, -2, "list");
    lua_pushcfunction(state, lPropertyDefine, "creative.property_define");
    lua_setfield(state, -2, "property_define");
    lua_pushcfunction(state, lPropertyKeyframe, "creative.property_keyframe");
    lua_setfield(state, -2, "property_keyframe");
    lua_pushcfunction(state, lTimelineCreate, "creative.timeline_create");
    lua_setfield(state, -2, "timeline_create");
    lua_pushcfunction(state, lTimelineTrack, "creative.timeline_track");
    lua_setfield(state, -2, "timeline_track");
    lua_pushcfunction(state, lTimelineClip, "creative.timeline_clip");
    lua_setfield(state, -2, "timeline_clip");
    lua_pushcfunction(state, lTimelineMarker, "creative.timeline_marker");
    lua_setfield(state, -2, "timeline_marker");
    lua_pushcfunction(state, lTimelineRemap, "creative.timeline_remap");
    lua_setfield(state, -2, "timeline_remap");
    lua_pushcfunction(state, lEvaluateProperty, "creative.evaluate_property");
    lua_setfield(state, -2, "evaluate_property");
    lua_pushcfunction(state, lTimelineSeek, "creative.timeline_seek");
    lua_setfield(state, -2, "timeline_seek");
    lua_pushcfunction(state, lAudioImport, "creative.audio_import");
    lua_setfield(state, -2, "audio_import");
    lua_pushcfunction(state, lAudioClip, "creative.audio_clip");
    lua_setfield(state, -2, "audio_clip");
    lua_pushcfunction(state, lAudioAnnotation, "creative.audio_annotation");
    lua_setfield(state, -2, "audio_annotation");
    lua_pushcfunction(state, lAudioWaveform, "creative.audio_waveform");
    lua_setfield(state, -2, "audio_waveform");
    lua_pushcfunction(state, lAudioMix, "creative.audio_mix");
    lua_setfield(state, -2, "audio_mix");
    lua_pushcfunction(state, lAudioSeek, "creative.audio_seek");
    lua_setfield(state, -2, "audio_seek");
    lua_pushcfunction(state, lAudioPlay, "creative.audio_play");
    lua_setfield(state, -2, "audio_play");
    lua_pushcfunction(state, lAudioTransportSeek, "creative.audio_transport_seek");
    lua_setfield(state, -2, "audio_transport_seek");
    lua_pushcfunction(state, lAudioStop, "creative.audio_stop");
    lua_setfield(state, -2, "audio_stop");
    lua_pushcfunction(state, lAudioExport, "creative.audio_export");
    lua_setfield(state, -2, "audio_export");
    lua_setglobal(state, "creative");
}

} // namespace MimitaCreative
