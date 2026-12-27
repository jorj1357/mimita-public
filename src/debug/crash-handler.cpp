// 07 31 2026, 00 00
/* purpose
* Installs a process-wide unhandled-exception filter that writes a text crash
* report and a minidump to %LOCALAPPDATA%\MiMITA\crashes.
* Creates the crash directory recursively at startup and verifies it with a
* probe file, so crash-time file creation never fails with ERROR_PATH_NOT_FOUND.
* Falls back to %TEMP%\MiMITA\crashes when the primary location is unusable.
* Does NOT suppress the exception — the process still terminates after the
* handler returns EXCEPTION_CONTINUE_SEARCH.
* Does NOT handle structured exceptions raised inside the handler itself.
*/
// Owner rule R-ANALYTICS-PRIVACY-01
#include "debug/crash-handler.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <dbghelp.h>
#include <psapi.h>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <cstdlib>
#include <exception>
#include <cxxabi.h>
#include <typeinfo>

namespace {

// When enabled, the crash dialog is suppressed (for deterministic tests).
bool g_testMode = false;
bool g_showCrashDialog = true;
// When enabled, force the TEMP fallback path (for deterministic tests).
bool g_forceTempFallback = false;

// ── Crash breadcrumbs ────────────────────────────────────────────────
// A fixed-size, heap-free ring of the most recent subsystem operations. The
// crash report dumps it so a crash names the failing subsystem even without a
// debugger. Writes are allocation-free and lock-free (single interlocked
// cursor); a torn slot during a crash is tolerated.
constexpr int kBreadcrumbCount = 32;
constexpr int kBreadcrumbLen = 200;
char g_breadcrumbs[kBreadcrumbCount][kBreadcrumbLen] = {};
volatile LONG g_breadcrumbCursor = 0;

void appendBreadcrumb(const char* subsystem, const char* body)
{
    const LONG idx = InterlockedIncrement(&g_breadcrumbCursor) - 1;
    char* slot = g_breadcrumbs[(unsigned)idx % (unsigned)kBreadcrumbCount];
    snprintf(slot, kBreadcrumbLen, "[%s] %s", subsystem ? subsystem : "?", body ? body : "");
}

void formatBreadcrumbs(char* out, DWORD size)
{
    out[0] = '\0';
    DWORD used = 0;
    const LONG written = g_breadcrumbCursor;
    const int total = written < kBreadcrumbCount ? (int)written : kBreadcrumbCount;
    // Retain the latest entries when the output cannot hold the whole ring.
    int retained = 0;
    DWORD needed = 1;
    for (int i = total - 1; i >= 0; --i) {
        unsigned slot = (unsigned)((written - total + i) % kBreadcrumbCount);
        size_t length = 0;
        while (length < kBreadcrumbLen - 1 && g_breadcrumbs[slot][length]) ++length;
        if (needed + length + 3 >= size) break;
        needed += static_cast<DWORD>(length + 3);
        ++retained;
    }
    for (int i = total - retained; i < total; ++i) {
        unsigned slot = (unsigned)((written - total + i) % kBreadcrumbCount);
        const char* text = g_breadcrumbs[slot];
        if (!text[0]) continue;
        int n = snprintf(out + used, size - used, "  %.*s\n", kBreadcrumbLen - 1, text);
        if (n < 0 || (DWORD)n >= size - used) break;
        used += (DWORD)n;
    }
}

// ── Best-effort symbolized stack ─────────────────────────────────────
bool g_dbgHelpInitialized = false;

void getExceptionAddressInfo(void* address, char* moduleName, DWORD moduleNameSize,
                             char* offsetStr, DWORD offsetStrSize);

// The exe's link-time (preferred) image base, read from the on-disk PE header at
// startup. Windows relocates the in-memory header under ASLR, so this is the
// only reliable value for offline `addr2line -e mimita.exe 0x<base + rva>`.
uintptr_t g_preferredExeBase = 0;

void capturePreferredExeBase()
{
    if (g_preferredExeBase) return;
    char path[MAX_PATH];
    if (!GetModuleFileNameA(nullptr, path, MAX_PATH)) return;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD read = 0;
    IMAGE_DOS_HEADER dos{};
    if (ReadFile(h, &dos, sizeof(dos), &read, nullptr) && read == sizeof(dos) &&
        dos.e_magic == IMAGE_DOS_SIGNATURE)
    {
        SetFilePointer(h, dos.e_lfanew, nullptr, FILE_BEGIN);
        DWORD signature = 0;
        IMAGE_FILE_HEADER fileHeader{};
        IMAGE_OPTIONAL_HEADER64 optional{};
        if (ReadFile(h, &signature, sizeof(signature), &read, nullptr) &&
            signature == IMAGE_NT_SIGNATURE &&
            ReadFile(h, &fileHeader, sizeof(fileHeader), &read, nullptr) &&
            ReadFile(h, &optional, sizeof(optional), &read, nullptr))
        {
            g_preferredExeBase = static_cast<uintptr_t>(optional.ImageBase);
        }
    }
    CloseHandle(h);
}

uintptr_t modulePreferredBase(HMODULE module)
{
    if (!module) return 0;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(
        reinterpret_cast<const char*>(module) + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;
    return static_cast<uintptr_t>(nt->OptionalHeader.ImageBase);
}

void appendSymbolizedStack(char* out, DWORD size, CONTEXT* context, HANDLE thread)
{
    if (!context) return;

#ifdef _WIN64
    if (!g_dbgHelpInitialized)
    {
        SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
        SymInitialize(GetCurrentProcess(), nullptr, TRUE);
        g_dbgHelpInitialized = true;
    }

    HANDLE process = GetCurrentProcess();
    // StackWalk64 may modify its context. Keep the original fault context
    // intact for MiniDumpWriteDump.
    CONTEXT walkContext = *context;
    STACKFRAME64 frame{};
    frame.AddrPC.Offset = context->Rip;
    frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Offset = context->Rbp;
    frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Offset = context->Rsp;
    frame.AddrStack.Mode = AddrModeFlat;

    DWORD used = (DWORD)strlen(out);
    for (int i = 0; i < 32; ++i)
    {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, thread, &frame, &walkContext,
                         nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr))
            break;
        if (frame.AddrPC.Offset == 0)
            break;

        char storage[sizeof(SYMBOL_INFO) + 256] = {};
        SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(storage);
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 255;

        DWORD64 displacement = 0;
        int n;
        if (SymFromAddr(process, frame.AddrPC.Offset, &displacement, symbol))
        {
            // Demangle C++ names so the failing function is readable.
            const char* name = symbol->Name;
            char demangled[256];
            if (name[0] == '_' && name[1] == 'Z')
            {
                size_t demLen = 0;
                int demStatus = 0;
                if (char* dem = abi::__cxa_demangle(name, nullptr, &demLen, &demStatus))
                {
                    snprintf(demangled, sizeof(demangled), "%s", dem);
                    free(dem);
                    name = demangled;
                }
            }
            IMAGEHLP_LINE64 line{};
            line.SizeOfStruct = sizeof(line);
            DWORD lineDisplacement = 0;
            if (SymGetLineFromAddr64(process, frame.AddrPC.Offset, &lineDisplacement, &line))
                n = snprintf(out + used, size - used, "  %02d %s  %s:%lu\n",
                             i, name, line.FileName, line.LineNumber);
            else
                n = snprintf(out + used, size - used, "  %02d %s+0x%llx\n",
                             i, name, (unsigned long long)displacement);
        }
        else
        {
            // dbghelp cannot read MinGW DWARF for our own frames; fall back to
            // module+offset and the link-time address, which can be resolved
            // offline with `addr2line -e <module> 0x<link address>`.
            char moduleName[128];
            char offsetStr[64];
            getExceptionAddressInfo((void*)(uintptr_t)frame.AddrPC.Offset,
                                    moduleName, sizeof(moduleName),
                                    offsetStr, sizeof(offsetStr));
            HMODULE module = nullptr;
            uintptr_t linkAddress = frame.AddrPC.Offset;
            if (GetModuleHandleExA(
                    GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                    (LPCSTR)(uintptr_t)frame.AddrPC.Offset, &module) && module)
            {
                const bool isMainExe = (module == GetModuleHandleA(nullptr));
                const uintptr_t preferred =
                    isMainExe && g_preferredExeBase ? g_preferredExeBase
                                                    : modulePreferredBase(module);
                if (preferred && preferred != (uintptr_t)module)
                    linkAddress = preferred + (frame.AddrPC.Offset -
                                               (uintptr_t)module);
            }
            n = snprintf(out + used, size - used, "  %02d %s+%s (link 0x%llx)\n",
                         i, moduleName, offsetStr,
                         (unsigned long long)linkAddress);
        }
        if (n < 0 || (DWORD)n >= size - used) break;
        used += (DWORD)n;
    }
#endif
}

bool captureThreadStackTraceInternal(uint32_t threadId, char* out, size_t outSize)
{
    if (!out || outSize < 2)
        return false;
    out[0] = '\0';

    HANDLE thread = OpenThread(THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION |
                               THREAD_SUSPEND_RESUME, FALSE, threadId);
    if (!thread) {
        std::snprintf(out, outSize, "OpenThread failed: error=%lu",
                      static_cast<unsigned long>(GetLastError()));
        return false;
    }

    bool captured = false;
    const DWORD suspendCount = SuspendThread(thread);
    if (suspendCount != static_cast<DWORD>(-1)) {
        CONTEXT context{};
        context.ContextFlags = CONTEXT_FULL;
        if (GetThreadContext(thread, &context)) {
            ResumeThread(thread);
            appendSymbolizedStack(out, static_cast<DWORD>(outSize), &context, thread);
            captured = true;
        } else {
            std::snprintf(out, outSize, "GetThreadContext failed: error=%lu",
                          static_cast<unsigned long>(GetLastError()));
            ResumeThread(thread);
        }
    } else {
        std::snprintf(out, outSize, "SuspendThread failed: error=%lu",
                      static_cast<unsigned long>(GetLastError()));
    }
    CloseHandle(thread);
    return captured;
}

// MinGW/GCC raises C++ exceptions through SEH with this code
// (_Unwind_RaiseException -> RaiseException). It is not a Windows SEH code.
constexpr DWORD kStatusGccThrow = 0x20474343u;
constexpr DWORD kStatusFatalAppExit = 0x40000015u;

const char* exceptionCodeString(DWORD code)
{
    switch (code) {
        case kStatusGccThrow:                    return "CXX_EXCEPTION_GCC";
        case kStatusFatalAppExit:                return "STATUS_FATAL_APP_EXIT";
        case EXCEPTION_ACCESS_VIOLATION:         return "ACCESS_VIOLATION";
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:    return "ARRAY_BOUNDS_EXCEEDED";
        case EXCEPTION_BREAKPOINT:               return "BREAKPOINT";
        case EXCEPTION_DATATYPE_MISALIGNMENT:    return "DATATYPE_MISALIGNMENT";
        case EXCEPTION_FLT_DENORMAL_OPERAND:     return "FLOAT_DENORMAL_OPERAND";
        case EXCEPTION_FLT_DIVIDE_BY_ZERO:       return "FLOAT_DIVIDE_BY_ZERO";
        case EXCEPTION_FLT_INVALID_OPERATION:    return "FLOAT_INVALID_OPERATION";
        case EXCEPTION_FLT_OVERFLOW:             return "FLOAT_OVERFLOW";
        case EXCEPTION_FLT_STACK_CHECK:          return "FLOAT_STACK_CHECK";
        case EXCEPTION_FLT_UNDERFLOW:            return "FLOAT_UNDERFLOW";
        case EXCEPTION_ILLEGAL_INSTRUCTION:      return "ILLEGAL_INSTRUCTION";
        case EXCEPTION_IN_PAGE_ERROR:            return "IN_PAGE_ERROR";
        case EXCEPTION_INT_DIVIDE_BY_ZERO:       return "INT_DIVIDE_BY_ZERO";
        case EXCEPTION_INT_OVERFLOW:             return "INT_OVERFLOW";
        case EXCEPTION_INVALID_DISPOSITION:      return "INVALID_DISPOSITION";
        case EXCEPTION_NONCONTINUABLE_EXCEPTION: return "NONCONTINUABLE_EXCEPTION";
        case EXCEPTION_PRIV_INSTRUCTION:         return "PRIV_INSTRUCTION";
        case EXCEPTION_STACK_OVERFLOW:           return "STACK_OVERFLOW";
        default:                                 return "UNKNOWN";
    }
}

void buildExeDir(char* buf, DWORD size)
{
    buf[0] = '\0';
    GetModuleFileNameA(nullptr, buf, size);
    buf[size - 1] = '\0';
    for (int i = (int)strlen(buf) - 1; i >= 0; --i)
        if (buf[i] == '\\' || buf[i] == '/') { buf[i] = '\0'; break; }
}

void appendPath(char* buf, DWORD size, const char* suffix)
{
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] != '\\' && suffix[0] != '\\')
    {
        if (len < size - 1) { buf[len++] = '\\'; buf[len] = '\0'; }
    }
    DWORD remaining = size - (DWORD)len - 1;
    for (int i = 0; suffix[i] && remaining > 1; ++i, --remaining)
        buf[len++] = suffix[i];
    buf[len] = '\0';
}

// Recursively create every path component of `path` (e.g. "...\MiMITA\crashes").
// Returns true if the final directory exists after the attempt.
bool createDirectoryRecursive(char* path)
{
    if (!path || !*path) return false;
    for (char* p = path + 1; *p; ++p)
    {
        if (*p != '\\' && *p != '/') continue;
        char saved = *p;
        *p = '\0';
        CreateDirectoryA(path, nullptr);
        *p = saved;
    }
    if (CreateDirectoryA(path, nullptr)) return true;
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

// Verify a directory can actually hold files by creating, writing, flushing,
// closing, sizing, and deleting a small probe file.
bool verifyDirWritable(const char* dir)
{
    char probe[MAX_PATH * 2];
    _snprintf(probe, sizeof(probe), "%s\\mimita-probe-%lu.tmp", dir, GetCurrentProcessId());
    HANDLE h = CreateFileA(probe, GENERIC_WRITE, 0, nullptr,
                           CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    const char payload[] = "ok";
    DWORD wr = 0;
    BOOL wok = WriteFile(h, payload, (DWORD)strlen(payload), &wr, nullptr);
    BOOL fok = FlushFileBuffers(h);
    CloseHandle(h);

    bool sized = false;
    HANDLE hr = CreateFileA(probe, GENERIC_READ, FILE_SHARE_READ, nullptr,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hr != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER sz{};
        sized = GetFileSizeEx(hr, &sz) && sz.QuadPart > 0;
        CloseHandle(hr);
    }
    DeleteFileA(probe);
    return wok && fok && wr == strlen(payload) && sized;
}

// Build %LOCALAPPDATA%\MiMITA\crashes (or exeDir\crashes as a fallback) into buf.
// Returns true if the directory exists and passes the probe check.
bool buildCrashDir(char* buf, DWORD size, const char* exeDir)
{
    buf[0] = '\0';
    const char* configured = std::getenv("MIMITA_CRASH_DIR");
    if (configured && configured[0])
    {
        _snprintf(buf, size, "%s", configured);
        buf[size - 1] = '\0';
        return createDirectoryRecursive(buf) && verifyDirWritable(buf);
    }

    if (SHGetFolderPathA(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, buf) == S_OK)
    {
        appendPath(buf, size, "\\MiMITA\\crashes");
    }
    else
    {
        memcpy(buf, exeDir, strlen(exeDir) + 1);
        appendPath(buf, size, "\\crashes");
    }
    if (!createDirectoryRecursive(buf)) return false;
    return verifyDirWritable(buf);
}

// Track the exact operation that failed so the dialog is specific.
struct CrashOpResult {
    bool ok = false;
    const char* failOp = nullptr;
    char failPath[MAX_PATH * 2] = {0};
    DWORD failError = 0;

    void record(const char* op, const char* path, DWORD err)
    {
        if (ok) return; // keep the first failure
        ok = false;
        failOp = op;
        failError = err;
        if (path) { _snprintf(failPath, sizeof(failPath), "%s", path); }
    }
};

void getExceptionAddressInfo(void* address, char* moduleName, DWORD moduleNameSize,
                             char* offsetStr, DWORD offsetStrSize)
{
    moduleName[0] = '\0';
    offsetStr[0] = '\0';

    HMODULE hMod;
    if (GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                          GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          (LPCSTR)address, &hMod))
    {
        GetModuleFileNameA(hMod, moduleName, moduleNameSize);
        const char* sep = strrchr(moduleName, '\\');
        if (sep) {
            size_t n = strlen(sep + 1) + 1;
            if (n <= moduleNameSize) memmove(moduleName, sep + 1, n);
        }
        uintptr_t base = (uintptr_t)hMod;
        uintptr_t addr = (uintptr_t)address;
        snprintf(offsetStr, offsetStrSize, "0x%llx", (unsigned long long)(addr - base));
    }
    else
    {
        snprintf(moduleName, moduleNameSize, "unknown");
        snprintf(offsetStr, offsetStrSize, "0x%llx", (unsigned long long)address);
    }
}

// Write a text report to crashDir\prefix.txt using crashDir\prefix.txt.tmp as a
// staging file. The final file is only produced after a successful write, flush,
// close, and a nonzero-size check. Zero-byte artifacts are never left behind.
void writeTextReport(const char* crashDir, const char* prefix,
                     const char* report, CrashOpResult& out)
{
    char tmpPath[MAX_PATH * 2];
    char finalPath[MAX_PATH * 2];
    _snprintf(tmpPath, sizeof(tmpPath), "%s\\%s.txt.tmp", crashDir, prefix);
    _snprintf(finalPath, sizeof(finalPath), "%s\\%s.txt", crashDir, prefix);

    HANDLE h = CreateFileA(tmpPath, GENERIC_WRITE, FILE_SHARE_READ,
                           nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) { out.record("CreateFileW (text tmp)", tmpPath, GetLastError()); return; }

    DWORD wr = 0;
    if (!WriteFile(h, report, (DWORD)strlen(report), &wr, nullptr) || wr != strlen(report)) {
        DWORD err = GetLastError();
        CloseHandle(h);
        DeleteFileA(tmpPath);
        out.record("WriteFile (text)", tmpPath, err);
        return;
    }
    if (!FlushFileBuffers(h)) {
        DWORD err = GetLastError();
        CloseHandle(h);
        DeleteFileA(tmpPath);
        out.record("FlushFileBuffers (text)", tmpPath, err);
        return;
    }
    CloseHandle(h);

    bool sized = false;
    HANDLE hr = CreateFileA(tmpPath, GENERIC_READ, FILE_SHARE_READ, nullptr,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hr != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER sz{};
        sized = GetFileSizeEx(hr, &sz) && sz.QuadPart > 0;
        CloseHandle(hr);
    }
    if (!sized) {
        out.record("size check (text)", tmpPath, 0);
        DeleteFileA(tmpPath);
        return;
    }
    if (!MoveFileExA(tmpPath, finalPath, MOVEFILE_REPLACE_EXISTING)) {
        DWORD err = GetLastError();
        DeleteFileA(tmpPath);
        out.record("MoveFileEx (text)", finalPath, err);
        return;
    }
    out.ok = true;
}

// Write a minidump to crashDir\prefix.dmp using crashDir\prefix.dmp.tmp as the
// staging file. Errors are attributed to the exact failing operation.
void writeMinidump(const char* crashDir, const char* prefix, EXCEPTION_POINTERS* ex,
                   CrashOpResult& out)
{
    char tmpPath[MAX_PATH * 2];
    char finalPath[MAX_PATH * 2];
    _snprintf(tmpPath, sizeof(tmpPath), "%s\\%s.dmp.tmp", crashDir, prefix);
    _snprintf(finalPath, sizeof(finalPath), "%s\\%s.dmp", crashDir, prefix);

    HANDLE h = CreateFileA(tmpPath, GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) { out.record("CreateFileW (minidump tmp)", tmpPath, GetLastError()); return; }

    MINIDUMP_EXCEPTION_INFORMATION mei{};
    PMINIDUMP_EXCEPTION_INFORMATION exceptionInfo = nullptr;
    if (ex)
    {
        mei.ThreadId = GetCurrentThreadId();
        mei.ExceptionPointers = ex;
        mei.ClientPointers = TRUE;
        exceptionInfo = &mei;
    }

    BOOL wrote = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(),
                                   h, MiniDumpNormal, exceptionInfo, nullptr, nullptr);
    if (!wrote) {
        DWORD err = GetLastError();
        FlushFileBuffers(h);
        CloseHandle(h);
        DeleteFileA(tmpPath);
        out.record("MiniDumpWriteDump", tmpPath, err);
        return;
    }
    if (!FlushFileBuffers(h)) {
        DWORD err = GetLastError();
        CloseHandle(h);
        DeleteFileA(tmpPath);
        out.record("FlushFileBuffers (minidump)", tmpPath, err);
        return;
    }
    CloseHandle(h);

    bool sized = false;
    HANDLE hr = CreateFileA(tmpPath, GENERIC_READ, FILE_SHARE_READ, nullptr,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hr != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER sz{};
        sized = GetFileSizeEx(hr, &sz) && sz.QuadPart > 0;
        CloseHandle(hr);
    }
    if (!sized) {
        out.record("size check (minidump)", tmpPath, 0);
        DeleteFileA(tmpPath);
        return;
    }
    if (!MoveFileExA(tmpPath, finalPath, MOVEFILE_REPLACE_EXISTING)) {
        DWORD err = GetLastError();
        DeleteFileA(tmpPath);
        out.record("MoveFileEx (minidump)", finalPath, err);
        return;
    }
    out.ok = true;
}

void appendJournalText(char* out, size_t capacity, size_t& used,
                       const char* text)
{
    if (!text) return;
    while (*text && used + 1 < capacity) out[used++] = *text++;
    out[used] = '\0';
}

void appendJournalString(char* out, size_t capacity, size_t& used,
                         const char* value, size_t maxLength = 1024)
{
    appendJournalText(out, capacity, used, "\"");
    if (value) {
        size_t length = 0;
        for (const unsigned char* p = reinterpret_cast<const unsigned char*>(value);
             *p && length < maxLength && used + 8 < capacity; ++p, ++length) {
            char escaped[8];
            if (*p == '"' || *p == '\\') {
                escaped[0] = '\\'; escaped[1] = (char)*p; escaped[2] = '\0';
            } else if (*p < 0x20 || *p >= 0x80) {
                snprintf(escaped, sizeof(escaped), "\\u%04x", (unsigned)*p);
            } else {
                escaped[0] = (char)*p; escaped[1] = '\0';
            }
            appendJournalText(out, capacity, used, escaped);
        }
    }
    appendJournalText(out, capacity, used, "\"");
}

void appendJournalStringField(char* out, size_t capacity, size_t& used,
                              const char* name, const char* value,
                              size_t maxLength = 1024)
{
    if (used && out[used - 1] != '{' && out[used - 1] != ',')
        appendJournalText(out, capacity, used, ",");
    appendJournalString(out, capacity, used, name);
    appendJournalText(out, capacity, used, ":");
    appendJournalString(out, capacity, used, value, maxLength);
}

// R-CRASH-EVIDENCE-01: sample best-effort without allocating on the crash path.
struct CrashMemorySample {
    long long workingSet = -1;
    long long privateBytes = -1;
    long long availableBytes = -1;
};

CrashMemorySample sampleCrashMemory()
{
    CrashMemorySample sample;
    PROCESS_MEMORY_COUNTERS_EX counters{};
    counters.cb = sizeof(counters);
    if (GetProcessMemoryInfo(GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters))) {
        sample.workingSet = static_cast<long long>(counters.WorkingSetSize);
        sample.privateBytes = static_cast<long long>(counters.PrivateUsage);
    }
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    if (GlobalMemoryStatusEx(&status))
        sample.availableBytes = static_cast<long long>(status.ullAvailPhys);
    return sample;
}

void appendCrashJournalEvent(const char* prefix, const char* summary,
                             const char* reportDir, bool reportWritten,
                             bool dumpWritten, EXCEPTION_POINTERS* ex,
                             const char* stack, const char* crumbs,
                             const CrashMemorySample& memory)
{
    const char* eventsPath = std::getenv("MIMITA_EVENTS_FILE");
    if (!eventsPath || !eventsPath[0]) return;

    char reportPath[MAX_PATH * 2] = "";
    char dumpPath[MAX_PATH * 2] = "";
    if (reportDir && reportDir[0]) {
        snprintf(reportPath, sizeof(reportPath), "%s\\%s.txt", reportDir, prefix);
        snprintf(dumpPath, sizeof(dumpPath), "%s\\%s.dmp", reportDir, prefix);
    }
    char eventId[96];
    snprintf(eventId, sizeof(eventId), "CRASH_%lu_%llu",
             (unsigned long)GetCurrentProcessId(),
             (unsigned long long)GetTickCount64());
    char utc[40];
    SYSTEMTIME now;
    GetSystemTime(&now);
    snprintf(utc, sizeof(utc), "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ",
             now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute,
             now.wSecond, now.wMilliseconds);

    // Static storage avoids consuming a damaged thread's remaining stack.
    // Capacity covers worst-case six-byte JSON escaping of bounded strings;
    // the static_assert below proves the bound at compile time.
    constexpr size_t kJournalCapacity = 131072;
    static_assert((4095 + 2047 + 10 * 1024) * 6 + 4096 <= kJournalCapacity,
                  "crash journal buffer too small for maximum escaped fields");
    static char line[kJournalCapacity] = {};
    static volatile LONG writing = 0;
    if (InterlockedCompareExchange(&writing, 1, 0) != 0) return;
    line[0] = '\0';
    size_t used = 0;
    appendJournalText(line, sizeof(line), used,
        "{\"category\":\"GENERAL\",\"event\":\"process.crash\",\"level\":\"IMPORTANT\"");
    appendJournalStringField(line, sizeof(line), used, "event_id", eventId);
    char number[128];
    snprintf(number, sizeof(number), "%lu", (unsigned long)GetCurrentProcessId());
    appendJournalText(line, sizeof(line), used, ",\"pid\":");
    appendJournalText(line, sizeof(line), used, number);
    appendJournalText(line, sizeof(line), used, ",\"tick\":0");
    appendJournalStringField(line, sizeof(line), used, "process", "mimita");
    appendJournalStringField(line, sizeof(line), used, "reason", summary);
    appendJournalText(line, sizeof(line), used, ",\"fields\":{");
    appendJournalStringField(line, sizeof(line), used, "crash_report_path", reportPath);
    appendJournalStringField(line, sizeof(line), used, "minidump_path", dumpPath);
    appendJournalText(line, sizeof(line), used,
        reportWritten ? ",\"report_written\":true" : ",\"report_written\":false");
    appendJournalText(line, sizeof(line), used,
        dumpWritten ? ",\"minidump_written\":true" : ",\"minidump_written\":false");
    const DWORD code = ex && ex->ExceptionRecord
        ? ex->ExceptionRecord->ExceptionCode : 0;
    const uintptr_t address = ex && ex->ExceptionRecord
        ? (uintptr_t)ex->ExceptionRecord->ExceptionAddress : 0;
    snprintf(number, sizeof(number), "%lu", (unsigned long)code);
    appendJournalText(line, sizeof(line), used, ",\"exception_code\":");
    appendJournalText(line, sizeof(line), used, number);
    snprintf(number, sizeof(number), "0x%llx", (unsigned long long)address);
    appendJournalStringField(line, sizeof(line), used, "exception_address", number);
    appendJournalStringField(line, sizeof(line), used, "stack", stack, 4095);
    appendJournalStringField(line, sizeof(line), used, "recent_operations", crumbs, 2047);
    // Faulting instruction and allocation site differ. No allocation site is
    // known from an arbitrary SEH context or a caught exception.
    appendJournalStringField(line, sizeof(line), used, "allocation_location", "unavailable");
    snprintf(number, sizeof(number), "%lld", memory.workingSet);
    appendJournalText(line, sizeof(line), used, ",\"memory_working_set_bytes\":");
    appendJournalText(line, sizeof(line), used, number);
    snprintf(number, sizeof(number), "%lld", memory.privateBytes);
    appendJournalText(line, sizeof(line), used, ",\"memory_private_bytes\":");
    appendJournalText(line, sizeof(line), used, number);
    snprintf(number, sizeof(number), "%lld", memory.availableBytes);
    appendJournalText(line, sizeof(line), used, ",\"memory_available_bytes\":");
    appendJournalText(line, sizeof(line), used, number);
    appendJournalText(line, sizeof(line), used, "}");
    appendJournalStringField(line, sizeof(line), used, "run_id",
                             std::getenv("MIMITA_RUN_ID"));
    appendJournalStringField(line, sizeof(line), used, "instance_id",
                             std::getenv("MIMITA_INSTANCE_ID"));
    appendJournalStringField(line, sizeof(line), used, "launch_id",
                             std::getenv("MIMITA_LAUNCH_ID"));
    appendJournalStringField(line, sizeof(line), used, "build_id",
                             std::getenv("MIMITA_BUILD_ID"));
    appendJournalStringField(line, sizeof(line), used, "wall_time", utc);
    appendJournalText(line, sizeof(line), used, "}\n");

    HANDLE file = CreateFileA(eventsPath, FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        if (used > 0 && used < sizeof(line)) {
            WriteFile(file, line, (DWORD)used, &written, nullptr);
            FlushFileBuffers(file);
        }
        CloseHandle(file);
    }
    InterlockedExchange(&writing, 0);
}

// Shared tail for both the SEH handler and the std::terminate handler: choose
// a usable crash directory, write the text report (and minidump when a
// faulting context exists), and show/dump the user message.
void emitCrashReport(const char* prefix, const char* report, const char* summary,
                     EXCEPTION_POINTERS* ex, const char* stack, const char* crumbs)
{
    const CrashMemorySample memory = sampleCrashMemory();
    char exeDir[MAX_PATH];
    buildExeDir(exeDir, sizeof(exeDir));

    char crashDir[MAX_PATH];
    char tempCrashDir[MAX_PATH];
    const char* usedDir = nullptr;
    CrashOpResult dirResult;

    if (buildCrashDir(crashDir, sizeof(crashDir), exeDir) && !g_forceTempFallback)
    {
        usedDir = crashDir;
    }
    else
    {
        dirResult.record("crash dir (primary)", crashDir, GetLastError());
        const bool runManaged = std::getenv("MIMITA_RUN_ID") != nullptr;
        char td[MAX_PATH];
        if (!runManaged && GetTempPathA(MAX_PATH, td) && td[0])
        {
            _snprintf(tempCrashDir, sizeof(tempCrashDir), "%sMiMITA\\crashes", td);
            if (createDirectoryRecursive(tempCrashDir) && verifyDirWritable(tempCrashDir))
                usedDir = tempCrashDir;
            else
                dirResult.record("crash dir (temp fallback)", tempCrashDir, GetLastError());
        }
    }

    bool txtOk = false;
    bool dumpOk = false;
    CrashOpResult txtResult, dumpResult;
    char savedDir[MAX_PATH * 2] = {0};

    if (usedDir)
    {
        _snprintf(savedDir, sizeof(savedDir), "%s", usedDir);
        char reportWithMemory[12288];
        snprintf(reportWithMemory, sizeof(reportWithMemory),
            "%s\nProcess memory (bytes, -1 unavailable):\n"
            "  working set: %lld\n  private: %lld\n  available physical: %lld\n"
            "Allocation location: unavailable unless captured at the allocation site.\n",
            report, memory.workingSet, memory.privateBytes, memory.availableBytes);
        writeTextReport(usedDir, prefix, reportWithMemory, txtResult);
        txtOk = txtResult.ok;
        writeMinidump(usedDir, prefix, ex, dumpResult);
        dumpOk = dumpResult.ok;
    }

    char msg[4096];
    int msgLen = snprintf(msg, sizeof(msg),
        "Mimita has crashed.\n\n"
        "%s\n\n"
        "Saved to:\n"
        "%s\n",
        summary, savedDir[0] ? savedDir : "(no usable crash directory)");

    if (txtOk)
        msgLen += snprintf(msg + msgLen, sizeof(msg) - msgLen,
            "Crash report: %s.txt\n", prefix);
    else
        msgLen += snprintf(msg + msgLen, sizeof(msg) - msgLen,
            "Crash report: FAILED to write (%s, error=%lu)\n",
            txtResult.failOp ? txtResult.failOp : "unknown",
            txtResult.failError);

    if (dumpOk)
        snprintf(msg + msgLen, sizeof(msg) - msgLen, "Minidump: %s.dmp", prefix);
    else
        snprintf(msg + msgLen, sizeof(msg) - msgLen,
            "Minidump: FAILED (%s, error=%lu)",
            dumpResult.failOp ? dumpResult.failOp : "unknown",
            dumpResult.failError);

    appendCrashJournalEvent(prefix, summary, savedDir, txtOk, dumpOk, ex, stack, crumbs, memory);

    OutputDebugStringA(msg);
    // Emergency final output channel that never depends on file paths.
    OutputDebugStringW(L"[CRASH] WriteTextReport/Buffers flushed; process terminating.\n");
    if (!g_testMode && g_showCrashDialog)
        MessageBoxA(nullptr, msg, "Mimita Crash", MB_OK | MB_ICONERROR | MB_TASKMODAL);
}

LONG WINAPI crashHandler(EXCEPTION_POINTERS* ex)
{
    // Prevent recursive crashes
    static LONG volatile g_crashInProgress = 0;
    if (InterlockedCompareExchange(&g_crashInProgress, 1, 0) != 0)
        return EXCEPTION_CONTINUE_SEARCH;

    SYSTEMTIME st;
    GetLocalTime(&st);

    char timeBuf[64];
    snprintf(timeBuf, sizeof(timeBuf), "%04d-%02d-%02d_%02d-%02d-%02d",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

    DWORD pid = GetCurrentProcessId();
    DWORD tid = GetCurrentThreadId();

    // Gather exception info
    DWORD code = ex->ExceptionRecord->ExceptionCode;
    // Best effort, local only. The next launch can report this code after consent.
    HANDLE codeFile = CreateFileA("config\\analytics-crash-code.bin", GENERIC_WRITE,
        0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (codeFile != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(codeFile, &code, sizeof(code), &written, nullptr);
        CloseHandle(codeFile);
    }
    void* address = ex->ExceptionRecord->ExceptionAddress;

    char moduleName[256];
    char offsetStr[64];
    getExceptionAddressInfo(address, moduleName, sizeof(moduleName),
                            offsetStr, sizeof(offsetStr));

    // Access violation detail
    char accessDetail[128] = "";
    if (code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_IN_PAGE_ERROR)
    {
        DWORD op = ex->ExceptionRecord->NumberParameters >= 2
                   ? ex->ExceptionRecord->ExceptionInformation[0] : 0;
        uintptr_t target = ex->ExceptionRecord->NumberParameters >= 2
                           ? (uintptr_t)ex->ExceptionRecord->ExceptionInformation[1] : 0;
        const char* opStr = (op == 0) ? "read" : (op == 1) ? "write" : "execute";
        snprintf(accessDetail, sizeof(accessDetail),
                 " (%s at 0x%llx)", opStr, (unsigned long long)target);
    }

    // Unique filename prefix
    char prefix[128];
    snprintf(prefix, sizeof(prefix), "crash-%s-%lu", timeBuf, pid);

    // ── Build report text (always available, even if file writes fail) ────
    char crumbs[2048];
    formatBreadcrumbs(crumbs, sizeof(crumbs));
    char stack[4096] = "";
    appendSymbolizedStack(stack, sizeof(stack), ex->ContextRecord, GetCurrentThread());

    const char* cxxNote = (code == kStatusGccThrow)
        ? "Note: uncaught C++ exception (MinGW STATUS_GCC_THROW). The C++ type and\n"
          "      message are not exposed through SEH; the recent-activity\n"
          "      breadcrumbs below name the failing subsystem. Resolve stack\n"
          "      frames offline: addr2line -e mimita.exe 0x<link address>.\n\n"
        : "";

    char report[8192];
    snprintf(report, sizeof(report),
        "Crash Report\n"
        "============\n"
        "Timestamp (local): %s\n"
        "Process ID: %lu\n"
        "Thread ID: %lu\n"
        "Exception: %s (0x%08lx)\n"
        "Location: %s+%s\n"
        "Operation: %s\n"
        "Module: %s\n"
        "Offset: %s\n"
        "\n%s"
        "Recent activity (oldest first):\n%s\n"
        "Stack (most recent call first):\n%s\n",
        timeBuf, pid, tid,
        exceptionCodeString(code), code,
        moduleName, offsetStr,
        accessDetail[0] ? accessDetail + 2 : "unknown",
        moduleName, offsetStr,
        cxxNote,
        crumbs[0] ? crumbs : "  (none)\n",
        stack[0] ? stack : "  (unavailable)\n");

    char summary[512];
    snprintf(summary, sizeof(summary), "Exception: %s (0x%08lx)\nLocation: %s+%s%s",
             exceptionCodeString(code), code, moduleName, offsetStr, accessDetail);

    emitCrashReport(prefix, report, summary, ex, stack, crumbs);
    return EXCEPTION_CONTINUE_SEARCH;
}

// std::terminate handler for uncaught C++ exceptions. MinGW raises these as
// STATUS_GCC_THROW (0x20474343) through KERNELBASE!RaiseException, which the
// SEH report can only see as "unknown"; here we can name the exception type
// and print the breadcrumbs + stack that identify the failing subsystem.
void terminateHandler()
{
    static LONG volatile g_terminateInProgress = 0;
    if (InterlockedCompareExchange(&g_terminateInProgress, 1, 0) != 0)
        abort();

    const char* typeName = "unknown";
    if (std::type_info* ti = abi::__cxa_current_exception_type())
        if (const char* name = ti->name())
            typeName = name;

    // Do NOT bare-rethrow here: with no active exception that recurses into
    // terminate and aborts before the report is written. rethrow_exception on
    // the captured failure is safe and local.
    char what[512] = "";
    if (std::exception_ptr failure = std::current_exception())
    {
        try { std::rethrow_exception(failure); }
        catch (const std::exception& e) { snprintf(what, sizeof(what), "%s", e.what()); }
        catch (...) {}
    }

    CONTEXT context;
    RtlCaptureContext(&context);
    char stack[4096] = "";
    appendSymbolizedStack(stack, sizeof(stack), &context, GetCurrentThread());

    SYSTEMTIME st;
    GetLocalTime(&st);
    char timeBuf[64];
    snprintf(timeBuf, sizeof(timeBuf), "%04d-%02d-%02d_%02d-%02d-%02d",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    const DWORD pid = GetCurrentProcessId();
    const DWORD tid = GetCurrentThreadId();

    char prefix[128];
    snprintf(prefix, sizeof(prefix), "crash-%s-%lu", timeBuf, pid);
    char crumbs[2048];
    formatBreadcrumbs(crumbs, sizeof(crumbs));

    char report[8192];
    snprintf(report, sizeof(report),
        "Crash Report (uncaught C++ exception)\n"
        "=====================================\n"
        "Timestamp (local): %s\n"
        "Process ID: %lu\n"
        "Thread ID: %lu\n"
        "Exception type: %s\n"
        "What: %s\n"
        "\nRecent activity (oldest first):\n%s\n"
        "Stack (most recent call first):\n%s\n",
        timeBuf, pid, tid, typeName, what[0] ? what : "(none)",
        crumbs[0] ? crumbs : "  (none)\n",
        stack[0] ? stack : "  (unavailable)\n");

    char summary[512];
    snprintf(summary, sizeof(summary), "Uncaught C++ exception: %s", typeName);
    emitCrashReport(prefix, report, summary, nullptr, stack, crumbs);

    abort();
}

} // namespace

bool captureCurrentThreadStackTrace(char* out, size_t outSize)
{
    if (!out || outSize < 2)
        return false;
    out[0] = '\0';
#ifdef _WIN64
    CONTEXT context{};
    RtlCaptureContext(&context);
    appendSymbolizedStack(out, static_cast<DWORD>(outSize), &context,
                          GetCurrentThread());
    return out[0] != '\0';
#else
    return false;
#endif
}

bool captureThreadStackTrace(uint32_t threadId, char* out, size_t outSize)
{
    return captureThreadStackTraceInternal(threadId, out, outSize);
}

void recordCrashBreadcrumb(const char* subsystem, const char* format, ...)
{
    char body[kBreadcrumbLen];
    va_list args;
    va_start(args, format);
    vsnprintf(body, sizeof(body), format, args);
    va_end(args);
    appendBreadcrumb(subsystem, body);
}

void installCrashHandler()
{
    const char* runId = std::getenv("MIMITA_RUN_ID");
    const char* instanceId = std::getenv("MIMITA_INSTANCE_ID");
    const char* launchId = std::getenv("MIMITA_LAUNCH_ID");
    const char* buildId = std::getenv("MIMITA_BUILD_ID");
    const char* eventsPath = std::getenv("MIMITA_EVENTS_FILE");
    recordCrashBreadcrumb("process-identity",
        "pid=%lu run=%s instance=%s launch=%s build=%s events=%s",
        (unsigned long)GetCurrentProcessId(), runId ? runId : "",
        instanceId ? instanceId : "", launchId ? launchId : "",
        buildId ? buildId : "", eventsPath ? eventsPath : "");

    // Create the crash directory during normal startup and verify it with a
    // probe file, so the crash handler never has to create nested paths at
    // crash time (CreateDirectoryA is not recursive -> ERROR_PATH_NOT_FOUND).
    char exeDir[MAX_PATH];
    exeDir[0] = '\0';
    GetModuleFileNameA(nullptr, exeDir, MAX_PATH);
    exeDir[MAX_PATH - 1] = '\0';
    for (int i = (int)strlen(exeDir) - 1; i >= 0; --i)
        if (exeDir[i] == '\\' || exeDir[i] == '/') { exeDir[i] = '\0'; break; }

    char crashDir[MAX_PATH];
    if (!buildCrashDir(crashDir, sizeof(crashDir), exeDir))
        OutputDebugStringA("[CRASH] crash directory is unavailable; report and dump writes may fail\n");

    capturePreferredExeBase();
    SetUnhandledExceptionFilter(crashHandler);
    // Uncaught C++ exceptions reach terminate without a usable SEH code
    // (MinGW raises STATUS_GCC_THROW 0x20474343). Route them through the same
    // report so the exception type, breadcrumbs, and stack are captured.
    std::set_terminate(terminateHandler);
    _set_purecall_handler([]() {
        recordCrashBreadcrumb("purecall", "pure virtual function call");
        terminateHandler();
    });
    OutputDebugStringA("[CRASH] Handler installed\n");
}

void setCrashHandlerTestMode(bool enabled)
{
    g_testMode = enabled;
}

void setCrashHandlerShowDialog(bool showDialog)
{
    g_showCrashDialog = showDialog;
}

void setCrashHandlerForceTempFallback(bool enabled)
{
    g_forceTempFallback = enabled;
}
