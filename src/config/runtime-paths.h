#pragma once

#include <string>

namespace MimitaPaths {

// Stable user profile identity for this executable. MIMITA_PROFILE selects a
// named profile explicitly; otherwise the identity is derived from the stable
// executable path (not PID or build generation), so restarts keep settings
// while different executable copies get independent profiles.
std::string runtimeProfileId();
std::string profileDir();
std::string profilePath(const std::string& relativePath);

// Shared project roots are independent of current working directory and are
// shared by every runtime profile.
std::string creativeProjectsRoot();
std::string worldProjectsRoot();

// Atomic UTF-8 file replacement with bounded retry on transient sharing
// violations. Creates parent directories.
bool writeTextAtomic(const std::string& path, const std::string& bytes,
                     std::string* error = nullptr);

// Reads a file; returns false on missing/unreadable file.
bool readText(const std::string& path, std::string& out);

// Reads profile file if present, otherwise legacy CWD-relative file.
bool readProfileOrDefault(const std::string& profileRelativePath,
                          const std::string& legacyPath, std::string& out,
                          bool* usedLegacy = nullptr);

}  // namespace MimitaPaths
