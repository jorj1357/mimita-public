#include "luau/luau-runtime.h"

#include "debug/structured-log.h"

#include "Luau/Compiler.h"
#include "lua.h"
#include "lualib.h"

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <new>

namespace {

struct RuntimeLimits {
    std::size_t usedBytes = 0;
    std::size_t maximumBytes = 0;
    std::uint64_t safepoints = 0;
    std::uint64_t maximumSafepoints = 0;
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
    if (replacement)
        limits.usedBytes = retained + newSize;
    return replacement;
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
        StructuredCategory::General, StructuredLevel::Important, event, "",
        reason, 0,
        {{"source_bytes", sourceBytes}, {"memory_bytes", limits.usedBytes},
         {"memory_limit_bytes", limits.maximumBytes},
         {"safepoints", limits.safepoints},
         {"safepoint_limit", limits.maximumSafepoints}, {"message", message}},
        __FILE__, __LINE__, __func__);
}

std::string stackMessage(lua_State* state)
{
    std::size_t length = 0;
    const char* value = lua_tolstring(state, -1, &length);
    return value ? std::string(value, length) : std::string("Luau runtime error");
}

} // namespace

namespace LuauRuntime {

RunResult execute(const std::string& source, std::size_t memoryLimitBytes,
                  std::uint64_t safepointLimit)
{
    RunResult result;
    RuntimeLimits limits{0, std::max<std::size_t>(memoryLimitBytes, 64 * 1024),
                         0, std::max<std::uint64_t>(safepointLimit, 1)};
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
