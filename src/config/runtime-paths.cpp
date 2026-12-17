#include "config/runtime-paths.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>
#include <chrono>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace MimitaPaths {
namespace {

std::string getenvString(const char* name)
{
    const char* value = std::getenv(name);
    return value && *value ? std::string(value) : std::string();
}

std::string executablePath()
{
#ifdef _WIN32
    wchar_t buffer[4096];
    DWORD n = GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(std::size(buffer)));
    if (n > 0 && n < std::size(buffer)) {
        int size = WideCharToMultiByte(CP_UTF8, 0, buffer, static_cast<int>(n),
                                       nullptr, 0, nullptr, nullptr);
        if (size > 0) {
            std::string out(static_cast<std::size_t>(size), '\0');
            WideCharToMultiByte(CP_UTF8, 0, buffer, static_cast<int>(n),
                                out.data(), size, nullptr, nullptr);
            return out;
        }
    }
#endif
    std::error_code ec;
    return std::filesystem::absolute(".", ec).string();
}

std::string userDataRoot()
{
    std::string local = getenvString("LOCALAPPDATA");
    if (local.empty()) local = getenvString("APPDATA");
    if (local.empty()) local = getenvString("HOME");
    if (local.empty()) local = ".";
    return (std::filesystem::path(local) / "Mimita").string();
}

std::string sanitizeProfile(std::string value)
{
    std::string out;
    for (unsigned char c : value) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.') {
            out.push_back(static_cast<char>(std::tolower(c)));
        } else if (c == ' ' || c == '/') {
            out.push_back('-');
        }
        if (out.size() >= 48) break;
    }
    while (!out.empty() && (out.front() == '.' || out.front() == '-')) out.erase(out.begin());
    if (out.empty()) out = "default";
    return out;
}

std::uint64_t fnv1a(const std::string& text)
{
    std::uint64_t hash = 1469598103934665603ULL;
    for (unsigned char c : text) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::uint64_t profileHash()
{
    // Process-lifetime cache; executable path does not change after startup.
    static const std::uint64_t cached = [] {
        std::string path = executablePath();
        std::transform(path.begin(), path.end(), path.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return fnv1a(path);
    }();
    return cached;
}

}  // namespace

std::string runtimeProfileId()
{
    std::string explicitProfile = getenvString("MIMITA_PROFILE");
    if (!explicitProfile.empty()) return sanitizeProfile(explicitProfile);
    char suffix[24]{};
    std::snprintf(suffix, sizeof(suffix), "exe-%012llx",
                  static_cast<unsigned long long>(profileHash() & 0xffffffffffffULL));
    return std::string(suffix);
}

std::string profileDir()
{
    return (std::filesystem::path(userDataRoot()) / "profiles" / runtimeProfileId()).string();
}

std::string profilePath(const std::string& relativePath)
{
    return (std::filesystem::path(profileDir()) / relativePath).string();
}

std::string creativeProjectsRoot()
{
    std::string overrideRoot = getenvString("MIMITA_CREATIVE_ROOT");
    if (!overrideRoot.empty()) return overrideRoot;
    std::error_code ec;
    const std::filesystem::path exe(executablePath());
    const std::filesystem::path exeDir = exe.parent_path();
    // Dev layout: <repo>/.dev/current/mimita.exe or <repo>/.dev/builds/<id>/mimita.exe.
    std::filesystem::path repo = exeDir;
    for (int i = 0; i < 4; ++i) {
        if (std::filesystem::is_directory(repo / "creative-projects", ec))
            return (repo / "creative-projects").string();
        if (repo.has_parent_path()) repo = repo.parent_path();
    }
    if (std::filesystem::is_directory(exeDir / "creative-projects", ec))
        return (exeDir / "creative-projects").string();
    return (std::filesystem::path(userDataRoot()) / "creative-projects").string();
}

std::string worldProjectsRoot()
{
    std::string overrideRoot = getenvString("MIMITA_WORLD_PROJECTS");
    if (!overrideRoot.empty()) return overrideRoot;
    return (std::filesystem::path(userDataRoot()) / "WorldProjects").string();
}

bool readText(const std::string& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return false;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (!in.good() && !in.eof()) return false;
    out = buffer.str();
    return true;
}

bool readProfileOrDefault(const std::string& profileRelativePath,
                          const std::string& legacyPath, std::string& out,
                          bool* usedLegacy)
{
    if (usedLegacy) *usedLegacy = false;
    const std::string profileFile = profilePath(profileRelativePath);
    if (readText(profileFile, out)) return true;
    // Empty/missing profile files are normal on first launch after migration.
    if (std::filesystem::is_regular_file(profileFile)) return false;
    if (!legacyPath.empty() && readText(legacyPath, out)) {
        if (usedLegacy) *usedLegacy = true;
        return true;
    }
    return false;
}

bool writeTextAtomic(const std::string& path, const std::string& bytes,
                     std::string* error)
{
    std::error_code ec;
    const std::filesystem::path target(path);
    if (target.has_parent_path()) {
        std::filesystem::create_directories(target.parent_path(), ec);
        if (ec) {
            if (error) *error = "create directory failed: " + ec.message();
            return false;
        }
    }
    const std::filesystem::path temp = std::filesystem::path(
        path + ".tmp." + std::to_string(
            static_cast<unsigned long long>(
#ifdef _WIN32
                GetCurrentProcessId()
#else
                0
#endif
            )));
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            if (error) *error = "cannot open temporary file: " + temp.string();
            return false;
        }
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.flush();
        if (!out.good()) {
            if (error) *error = "temporary write failed: " + temp.string();
            out.close();
            std::filesystem::remove(temp, ec);
            return false;
        }
    }
#ifdef _WIN32
    const std::wstring wideTemp = temp.wstring();
    const std::wstring wideTarget = target.wstring();
    bool replaced = false;
    for (int attempt = 0; attempt < 6; ++attempt) {
        if (MoveFileExW(wideTemp.c_str(), wideTarget.c_str(),
                        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            replaced = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10 * (attempt + 1)));
    }
    if (!replaced) {
        const DWORD err = GetLastError();
        std::filesystem::remove(temp, ec);
        if (error) *error = "atomic replace failed (win32=" + std::to_string(static_cast<unsigned long>(err)) + ")";
        return false;
    }
#else
    std::filesystem::rename(temp, target, ec);
    if (ec) {
        std::filesystem::remove(temp, ec);
        if (error) *error = "atomic replace failed: " + ec.message();
        return false;
    }
#endif
    return true;
}

}  // namespace MimitaPaths
