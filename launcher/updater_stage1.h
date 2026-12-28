// Stage 1 Windows Stable/Unstable updater core for the existing launcher.
// Included by launcher/main.cpp after the launcher filesystem/HTTP/zip helpers.
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <functional>
#include <future>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace updater_stage1 {

struct Json;
struct Json {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    bool boolean = false;
    std::string number;
    std::string string;
    std::vector<Json> array;
    std::map<std::string, Json> object;

    bool isObject() const { return type == Object; }
    bool isArray() const { return type == Array; }
    bool isString() const { return type == String; }
    const Json* get(const std::string& key) const {
        if (type != Object) return nullptr;
        auto it = object.find(key);
        return it == object.end() ? nullptr : &it->second;
    }
    std::string str(const std::string& key, const std::string& fallback = "") const {
        const Json* v = get(key);
        return v && v->type == String ? v->string : fallback;
    }
    int64_t integer(const std::string& key, int64_t fallback = 0) const {
        const Json* v = get(key);
        if (!v || v->type != Number) return fallback;
        try { return std::stoll(v->number); } catch (...) { return fallback; }
    }
};

class JsonParser {
public:
    explicit JsonParser(const std::string& text) : mText(text) {}
    bool parse(Json& out, std::string* error = nullptr) {
        skip();
        if (!parseValue(out)) {
            if (error) *error = mError.empty() ? "invalid json" : mError;
            return false;
        }
        skip();
        if (mPos != mText.size()) {
            if (error) *error = "trailing json data";
            return false;
        }
        return true;
    }
private:
    const std::string& mText;
    size_t mPos = 0;
    std::string mError;
    void skip() { while (mPos < mText.size() && (mText[mPos] == ' ' || mText[mPos] == '\n' || mText[mPos] == '\r' || mText[mPos] == '\t')) ++mPos; }
    bool fail(const char* message) { mError = message; return false; }
    bool parseValue(Json& out) {
        skip();
        if (mPos >= mText.size()) return fail("unexpected end");
        char c = mText[mPos];
        if (c == '{') return parseObject(out);
        if (c == '[') return parseArray(out);
        if (c == '"') { out.type = Json::String; return parseString(out.string); }
        if (c == 't' && mText.compare(mPos, 4, "true") == 0) { mPos += 4; out.type = Json::Bool; out.boolean = true; return true; }
        if (c == 'f' && mText.compare(mPos, 5, "false") == 0) { mPos += 5; out.type = Json::Bool; out.boolean = false; return true; }
        if (c == 'n' && mText.compare(mPos, 4, "null") == 0) { mPos += 4; out.type = Json::Null; return true; }
        if (c == '-' || (c >= '0' && c <= '9')) return parseNumber(out);
        return fail("unexpected token");
    }
    bool parseObject(Json& out) {
        out.type = Json::Object; ++mPos; skip();
        if (mPos < mText.size() && mText[mPos] == '}') { ++mPos; return true; }
        while (true) {
            skip();
            if (mPos >= mText.size() || mText[mPos] != '"') return fail("object key expected");
            std::string key;
            if (!parseString(key)) return false;
            skip();
            if (mPos >= mText.size() || mText[mPos] != ':') return fail("colon expected");
            ++mPos;
            Json value;
            if (!parseValue(value)) return false;
            out.object[key] = value;
            skip();
            if (mPos >= mText.size()) return fail("unterminated object");
            if (mText[mPos] == '}') { ++mPos; return true; }
            if (mText[mPos] != ',') return fail("comma expected");
            ++mPos;
        }
    }
    bool parseArray(Json& out) {
        out.type = Json::Array; ++mPos; skip();
        if (mPos < mText.size() && mText[mPos] == ']') { ++mPos; return true; }
        while (true) {
            Json value;
            if (!parseValue(value)) return false;
            out.array.push_back(std::move(value));
            skip();
            if (mPos >= mText.size()) return fail("unterminated array");
            if (mText[mPos] == ']') { ++mPos; return true; }
            if (mText[mPos] != ',') return fail("comma expected");
            ++mPos;
        }
    }
    bool parseString(std::string& out) {
        if (mPos >= mText.size() || mText[mPos] != '"') return fail("string expected");
        ++mPos; out.clear();
        while (mPos < mText.size()) {
            char c = mText[mPos++];
            if (c == '"') return true;
            if (c != '\\') { out.push_back(c); continue; }
            if (mPos >= mText.size()) return fail("bad escape");
            char e = mText[mPos++];
            switch (e) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    if (mPos + 4 > mText.size()) return fail("bad unicode escape");
                    unsigned code = 0;
                    for (int i = 0; i < 4; ++i) {
                        char h = mText[mPos++];
                        code <<= 4;
                        if (h >= '0' && h <= '9') code |= unsigned(h - '0');
                        else if (h >= 'a' && h <= 'f') code |= unsigned(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') code |= unsigned(h - 'A' + 10);
                        else return fail("bad hex");
                    }
                    if (code < 0x80) out.push_back(char(code));
                    else if (code < 0x800) { out.push_back(char(0xC0 | (code >> 6))); out.push_back(char(0x80 | (code & 0x3F))); }
                    else { out.push_back(char(0xE0 | (code >> 12))); out.push_back(char(0x80 | ((code >> 6) & 0x3F))); out.push_back(char(0x80 | (code & 0x3F))); }
                    break;
                }
                default: return fail("unknown escape");
            }
        }
        return fail("unterminated string");
    }
    bool parseNumber(Json& out) {
        size_t start = mPos;
        if (mText[mPos] == '-') ++mPos;
        while (mPos < mText.size() && ((mText[mPos] >= '0' && mText[mPos] <= '9') || mText[mPos] == '.' || mText[mPos] == 'e' || mText[mPos] == 'E' || mText[mPos] == '+' || mText[mPos] == '-')) ++mPos;
        if (mPos == start) return fail("bad number");
        out.type = Json::Number;
        out.number = mText.substr(start, mPos - start);
        return true;
    }
};

inline std::string jsonEscape(const std::string& s) {
    static const char* hex = "0123456789abcdef";
    std::string out = "\"";
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) { out += "\\u00"; out.push_back(hex[c >> 4]); out.push_back(hex[c & 15]); }
                else out.push_back(char(c));
        }
    }
    out += "\"";
    return out;
}

inline void canonicalWrite(const Json& v, std::string& out, bool top = true) {
    switch (v.type) {
        case Json::Null: out += "null"; break;
        case Json::Bool: out += v.boolean ? "true" : "false"; break;
        case Json::Number: out += v.number; break;
        case Json::String: out += jsonEscape(v.string); break;
        case Json::Array:
            out += "[";
            for (size_t i = 0; i < v.array.size(); ++i) { if (i) out += ","; canonicalWrite(v.array[i], out, false); }
            out += "]"; break;
        case Json::Object:
            out += "{";
            {
                bool first = true;
                for (const auto& kv : v.object) {
                    if (top && kv.first == "signature") continue;
                    if (top && kv.first == "signing" && kv.second.type == Json::Object) {
                        if (!first) out += ",";
                        first = false;
                        out += jsonEscape(kv.first) + ":{";
                        bool subFirst = true;
                        for (const auto& skv : kv.second.object) {
                            if (skv.first == "signature") continue;
                            if (!subFirst) out += ",";
                            subFirst = false;
                            out += jsonEscape(skv.first) + ":";
                            canonicalWrite(skv.second, out, false);
                        }
                        out += "}";
                        continue;
                    }
                    if (!first) out += ",";
                    first = false;
                    out += jsonEscape(kv.first) + ":";
                    canonicalWrite(kv.second, out, false);
                }
            }
            out += "}"; break;
    }
}

inline std::string canonicalUnsigned(const Json& manifest) {
    std::string out;
    canonicalWrite(manifest, out, true);
    return out;
}

inline void jsonWriteFull(const Json& v, std::string& out) {
    switch (v.type) {
        case Json::Null: out += "null"; break;
        case Json::Bool: out += v.boolean ? "true" : "false"; break;
        case Json::Number: out += v.number; break;
        case Json::String: out += jsonEscape(v.string); break;
        case Json::Array:
            out += "[";
            for (size_t i = 0; i < v.array.size(); ++i) { if (i) out += ","; jsonWriteFull(v.array[i], out); }
            out += "]"; break;
        case Json::Object:
            out += "{";
            {
                bool first = true;
                for (const auto& kv : v.object) {
                    if (!first) out += ",";
                    first = false;
                    out += jsonEscape(kv.first) + ":";
                    jsonWriteFull(kv.second, out);
                }
            }
            out += "}"; break;
    }
}

inline std::string jsonDumpAll(const Json& v) {
    std::string out;
    jsonWriteFull(v, out);
    return out;
}

inline bool base64Decode(const std::string& text, std::vector<unsigned char>& out) {
    static const int table[256] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1
    };
    out.clear();
    int val = 0, bits = -8;
    for (unsigned char c : text) {
        if (c == '=' || c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
        int d = table[c];
        if (d < 0) return false;
        val = (val << 6) + d;
        bits += 6;
        if (bits >= 0) { out.push_back((val >> bits) & 0xFF); bits -= 8; }
    }
    return true;
}

inline bool sha256Bytes(const std::string& bytes, std::vector<unsigned char>& digest, std::string* error = nullptr) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    DWORD objectLen = 0, digestLen = 0, got = 0;
    std::vector<unsigned char> object;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) { if (error) *error = "BCryptOpenAlgorithmProvider failed"; return false; }
    BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&objectLen, sizeof(objectLen), &got, 0);
    BCryptGetProperty(alg, BCRYPT_HASH_LENGTH, (PUCHAR)&digestLen, sizeof(digestLen), &got, 0);
    object.resize(objectLen);
    digest.resize(digestLen);
    bool ok = BCryptCreateHash(alg, &hash, object.data(), objectLen, nullptr, 0, 0) == 0
        && BCryptHashData(hash, (PUCHAR)bytes.data(), (ULONG)bytes.size(), 0) == 0
        && BCryptFinishHash(hash, digest.data(), (ULONG)digest.size(), 0) == 0;
    if (hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok && error) *error = "SHA-256 calculation failed";
    return ok;
}

inline std::string sha256Hex(const std::string& bytes) {
    std::vector<unsigned char> digest;
    if (!sha256Bytes(bytes, digest)) return "";
    static const char* hex = "0123456789abcdef";
    std::string out;
    out.reserve(digest.size() * 2);
    for (unsigned char b : digest) { out.push_back(hex[b >> 4]); out.push_back(hex[b & 15]); }
    return out;
}

inline bool readPemPublicKey(const std::string& pem, std::vector<unsigned char>& der) {
    auto begin = pem.find("-----BEGIN PUBLIC KEY-----");
    auto end = pem.find("-----END PUBLIC KEY-----");
    if (begin == std::string::npos || end == std::string::npos || end <= begin) return false;
    begin += std::string("-----BEGIN PUBLIC KEY-----").size();
    return base64Decode(pem.substr(begin, end - begin), der);
}

inline bool derSignatureToRaw(const std::vector<unsigned char>& der, std::vector<unsigned char>& raw) {
    if (der.size() < 8 || der[0] != 0x30) return false;
    size_t pos = 1;
    auto readLen = [&](size_t& outLen) -> bool {
        if (pos >= der.size()) return false;
        unsigned char b = der[pos++];
        if ((b & 0x80) == 0) { outLen = b; return true; }
        size_t count = b & 0x7F;
        if (count == 0 || count > 4 || pos + count > der.size()) return false;
        outLen = 0;
        for (size_t i = 0; i < count; ++i) outLen = (outLen << 8) | der[pos++];
        return true;
    };
    size_t seqLen = 0; if (!readLen(seqLen)) return false;
    (void)seqLen;
    auto readInt = [&](std::vector<unsigned char>& out) -> bool {
        if (pos >= der.size() || der[pos++] != 0x02) return false;
        size_t len = 0; if (!readLen(len) || pos + len > der.size()) return false;
        size_t start = pos;
        size_t end = start + len;
        pos = end;
        while (start + 1 < end && der[start] == 0) ++start;
        if (end - start > 32) return false;
        out.assign(32 - (end - start), 0);
        out.insert(out.end(), der.begin() + start, der.begin() + end);
        return true;
    };
    std::vector<unsigned char> r, s;
    if (!readInt(r) || !readInt(s)) return false;
    raw = r;
    raw.insert(raw.end(), s.begin(), s.end());
    return raw.size() == 64;
}

inline bool verifyManifestSignature(const Json& manifest, const std::string& publicKeyPem, std::string* error = nullptr) {
    const Json* signing = manifest.get("signing");
    if (!signing || !signing->isObject()) { if (error) *error = "manifest is unsigned"; return false; }
    if (signing->str("algorithm") != "ecdsa-p256-sha256") { if (error) *error = "unsupported signature algorithm"; return false; }
    std::vector<unsigned char> spki;
    if (!readPemPublicKey(publicKeyPem, spki) || spki.size() < 65 || spki[spki.size() - 65] != 0x04) {
        if (error) *error = "trusted P-256 public key is invalid"; return false;
    }
    std::vector<unsigned char> sigDer, sigRaw;
    if (!base64Decode(signing->str("signature"), sigDer) || !derSignatureToRaw(sigDer, sigRaw)) {
        if (error) *error = "manifest signature is malformed"; return false;
    }
    std::string unsignedBytes = canonicalUnsigned(manifest);
    std::vector<unsigned char> digest;
    if (!sha256Bytes(unsignedBytes, digest, error)) return false;
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_KEY_HANDLE key = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) != 0) { if (error) *error = "ECDSA provider failed"; return false; }
    BCRYPT_ECCKEY_BLOB blob{};
    blob.dwMagic = BCRYPT_ECDSA_PUBLIC_P256_MAGIC;
    blob.cbKey = 32;
    std::vector<unsigned char> keyBytes(sizeof(blob) + 64);
    memcpy(keyBytes.data(), &blob, sizeof(blob));
    memcpy(keyBytes.data() + sizeof(blob), spki.data() + spki.size() - 64, 64);
    NTSTATUS status = BCryptImportKeyPair(alg, nullptr, BCRYPT_ECCPUBLIC_BLOB, &key, keyBytes.data(), (ULONG)keyBytes.size(), 0);
    bool ok = status == 0 && BCryptVerifySignature(key, nullptr, digest.data(), (ULONG)digest.size(), sigRaw.data(), (ULONG)sigRaw.size(), 0) == 0;
    if (key) BCryptDestroyKey(key);
    BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok && error) *error = "manifest signature verification failed";
    return ok;
}

inline std::string utcNowIso() {
    SYSTEMTIME st{};
    GetSystemTime(&st);
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return std::string(buf);
}

inline std::string makeCorrelationId(const char* prefix) {
    static std::atomic<unsigned long long> counter{0};
    unsigned long long n = ++counter;
    return std::string(prefix) + "-" + std::to_string((unsigned long long)GetTickCount64()) + "-" +
           std::to_string((unsigned long long)GetCurrentProcessId()) + "-" + std::to_string(n);
}

inline std::string& testMutant() {
    static std::string mutant;
    return mutant;
}

struct EventContext {
    std::string launcherSessionId;
    std::string launchId;
    std::string updateId;
    std::string channel;
    std::string installedBuildId;
    std::string candidateBuildId;
    long long installedSequence = 0;
    long long candidateSequence = 0;
};

inline EventContext& eventContext() {
    static EventContext context;
    return context;
}

inline void appendEvent(const std::string& root, const std::string& event, const std::string& fieldsJson) {
    std::string dir = root + "\\logs";
    CreateDirectoryA(dir.c_str(), nullptr);
    const EventContext& ctx = eventContext();
    std::string fields = "{";
    bool first = true;
    auto add = [&](const char* key, const std::string& value, bool quoted) {
        if (!first) fields += ",";
        first = false;
        fields += jsonEscape(key) + ":";
        fields += quoted ? jsonEscape(value) : value;
    };
    add("owner", "launcher", true);
    add("process_role", "launcher", true);
    add("pid", std::to_string((unsigned long long)GetCurrentProcessId()), false);
    if (!ctx.launcherSessionId.empty()) add("launcher_session_id", ctx.launcherSessionId, true);
    if (!ctx.launchId.empty()) add("launch_id", ctx.launchId, true);
    if (!ctx.updateId.empty()) add("update_id", ctx.updateId, true);
    if (!ctx.channel.empty()) add("channel", ctx.channel, true);
    if (!ctx.installedBuildId.empty()) add("installed_build_id", ctx.installedBuildId, true);
    if (ctx.installedSequence > 0) add("installed_sequence", std::to_string(ctx.installedSequence), false);
    if (!ctx.candidateBuildId.empty()) add("candidate_build_id", ctx.candidateBuildId, true);
    if (ctx.candidateSequence > 0) add("candidate_sequence", std::to_string(ctx.candidateSequence), false);
    fields += "}";
    if (fieldsJson.size() > 2) {
        // Append the event-specific keys after correlation defaults; later
        // duplicate keys intentionally hold the caller's more specific value.
        fields.pop_back();
        fields += "," + fieldsJson.substr(1);
    }
    std::string line = "{\"event\":" + jsonEscape(event) + ",\"utc\":" + jsonEscape(utcNowIso()) +
                       ",\"fields\":" + fields + "}\n";
    HANDLE h = CreateFileA((dir + "\\distribution-events.jsonl").c_str(), FILE_APPEND_DATA,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) { DWORD wrote = 0; WriteFile(h, line.data(), (DWORD)line.size(), &wrote, nullptr); CloseHandle(h); }
}

inline bool readJsonFile(const std::string& path, Json& out, std::string* error = nullptr) {
    std::string text = readFile(path);
    if (text.empty()) { if (error) *error = "file missing or empty"; return false; }
    JsonParser parser(text);
    return parser.parse(out, error);
}

inline void writeTextAtomicLocal(const std::string& path, const std::string& text) {
    std::string tmp = path + ".tmp";
    writeFile(tmp, text);
    MoveFileExA(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

struct UpdateSettings {
    std::string channel = "stable";
    bool autoDownload = true;
    std::string restartBehavior = "ask";
    long long revision = 0;
    std::string updatedUtc;
};

inline bool validChannelName(const std::string& value) {
    return value == "stable" || value == "unstable";
}

inline bool validRestartBehavior(const std::string& value) {
    return value == "ask" || value == "next_launch" || value == "auto_safe_menu";
}

inline std::string settingsPath(const std::string& root) { return root + "\\updater-settings.json"; }

inline UpdateSettings readUpdateSettings(const std::string& root, bool* invalid = nullptr) {
    UpdateSettings settings;
    if (invalid) *invalid = false;
    Json doc;
    std::string error;
    if (!readJsonFile(settingsPath(root), doc, &error)) return settings;
    if (!doc.isObject()) { if (invalid) *invalid = true; return settings; }
    // Each field validates independently: one bad field never enables unsafe
    // behavior and never discards valid sibling preferences.
    std::string channel = doc.str("channel", "stable");
    if (validChannelName(channel)) settings.channel = channel;
    else if (invalid) *invalid = true;
    const Json* autoDownload = doc.get("auto_download");
    if (autoDownload && autoDownload->type == Json::Bool) settings.autoDownload = autoDownload->boolean;
    else if (autoDownload && invalid) *invalid = true;
    std::string restart = doc.str("restart_behavior", "ask");
    if (validRestartBehavior(restart)) settings.restartBehavior = restart;
    else if (invalid) *invalid = true;
    settings.revision = doc.integer("revision", 0);
    settings.updatedUtc = doc.str("updated_utc", "");
    return settings;
}

inline bool writeUpdateSettings(const std::string& root, const UpdateSettings& settings) {
    if (!validChannelName(settings.channel) || !validRestartBehavior(settings.restartBehavior)) return false;
    UpdateSettings next = settings;
    next.revision = settings.revision + 1;
    next.updatedUtc = utcNowIso();
    std::string text = std::string("{\"schema\":1")
        + ",\"channel\":" + jsonEscape(next.channel)
        + ",\"auto_download\":" + (next.autoDownload ? "true" : "false")
        + ",\"restart_behavior\":" + jsonEscape(next.restartBehavior)
        + ",\"updated_utc\":" + jsonEscape(next.updatedUtc)
        + ",\"revision\":" + std::to_string(next.revision) + "}\n";
    writeTextAtomicLocal(settingsPath(root), text);
    writeTextAtomicLocal(root + "\\channel.txt", next.channel + "\n");
    return true;
}

struct UpdateStateSnapshot {
    std::string state = "idle";
    std::string buildId;
    std::string channel;
    std::string message;
    std::string installedBuildId;
    std::string candidateBuildId;
    std::string restartBehavior = "ask";
    bool autoDownload = true;
    int percent = -1;
    long long bytesDone = 0;
    long long bytesTotal = 0;
    bool safe = false;
    std::string reasonCode;
    std::string transferId;
    int retryAfterSeconds = 0;
};

inline void writeUpdateStateSnapshot(const std::string& root, const UpdateStateSnapshot& snapshot) {
    std::string dir = root + "\\state";
    CreateDirectoryA(dir.c_str(), nullptr);
    std::string text = std::string("{\"state\":") + jsonEscape(snapshot.state)
        + ",\"build_id\":" + jsonEscape(snapshot.buildId)
        + ",\"installed_build_id\":" + jsonEscape(snapshot.installedBuildId)
        + ",\"candidate_build_id\":" + jsonEscape(snapshot.candidateBuildId)
        + ",\"channel\":" + jsonEscape(snapshot.channel)
        + ",\"message\":" + jsonEscape(snapshot.message)
        + ",\"auto_download\":" + (snapshot.autoDownload ? "true" : "false")
        + ",\"restart_behavior\":" + jsonEscape(snapshot.restartBehavior)
        + ",\"percent\":" + std::to_string(snapshot.percent)
        + ",\"bytes_done\":" + std::to_string(snapshot.bytesDone)
        + ",\"bytes_total\":" + std::to_string(snapshot.bytesTotal)
        + ",\"safe\":" + (snapshot.safe ? "true" : "false")
        + ",\"reason_code\":" + jsonEscape(snapshot.reasonCode)
        + ",\"transfer_id\":" + jsonEscape(snapshot.transferId)
        + ",\"retry_after_seconds\":" + std::to_string(snapshot.retryAfterSeconds)
        + ",\"updated_utc\":" + jsonEscape(utcNowIso()) + "}\n";
    writeTextAtomicLocal(dir + "\\update-state.json", text);
}

inline std::string managedVersionDir(const std::string& root, const std::string& buildId) {
    return root + "\\versions\\" + buildId;
}

inline bool safeRelativeArchivePath(const std::string& rel) {
    if (rel.empty() || rel[0] == '/' || rel[0] == '\\' || rel.find(':') != std::string::npos) return false;
    size_t start = 0;
    while (start <= rel.size()) {
        size_t end = rel.find_first_of("/\\", start);
        if (end == std::string::npos) end = rel.size();
        std::string part = rel.substr(start, end - start);
        if (part.empty() || part == "." || part == "..") return false;
        if (end == rel.size()) break;
        start = end + 1;
    }
    return true;
}

inline std::string notesJson(const Json* manifest) {
    std::string out = "[";
    const Json* notes = manifest ? manifest->get("notes") : nullptr;
    if (notes && notes->isArray()) {
        for (size_t i = 0; i < notes->array.size(); ++i) {
            if (i) out += ",";
            out += jsonEscape(notes->array[i].string);
        }
    }
    out += "]";
    return out;
}

inline std::string buildInfoJson(const Json& manifest) {
    const Json* publisher = manifest.get("publisher");
    std::string pub = publisher ? publisher->str("login") : "";
    long long seq = manifest.integer("channel_sequence", 0);
    return std::string("{\"channel\":") + jsonEscape(manifest.str("channel"))
        + ",\"build_id\":" + jsonEscape(manifest.str("build_id"))
        + ",\"build_time\":" + jsonEscape(manifest.str("build_utc"))
        + ",\"commit\":" + jsonEscape(manifest.str("commit"))
        + ",\"publisher\":" + jsonEscape(pub)
        + ",\"installed_sequence\":" + std::to_string(seq)
        + ",\"notes\":" + notesJson(&manifest) + "}";
}

struct FeedResult {
    bool found = false;
    bool verified = false;
    Json manifest;
    std::string manifestText;
    std::string feedPath;
    std::string archiveUrl;
    std::string error;
    std::string reasonCode;
    std::string signatureKeyId;
};

struct FeedCheckMeta {
    DWORD httpStatus = 0;
    bool notModified = false;
    bool networkError = false;
    int retryAfterSeconds = 0;
    std::string etag;
    std::string reasonCode;
};

struct FeedTrust {
    std::string singleKeyPem;
    std::vector<std::pair<std::string, std::string>> keys;

    bool empty() const { return singleKeyPem.empty() && keys.empty(); }
};

inline bool verifyManifestWithTrust(const Json& manifest, const FeedTrust& trust, std::string* error = nullptr) {
    if (testMutant() == "signature_bypass") return true;
    const Json* signing = manifest.get("signing");
    if (!signing || !signing->isObject()) {
        if (error) *error = "manifest is unsigned";
        return false;
    }
    std::string keyPem = trust.singleKeyPem;
    if (!trust.keys.empty()) {
        const std::string keyId = signing->str("key_id");
        keyPem.clear();
        for (const auto& entry : trust.keys) {
            if (entry.first == keyId) {
                keyPem = entry.second;
                break;
            }
        }
        if (keyPem.empty()) {
            if (error) *error = "manifest signing key_id is not trusted: " + keyId;
            return false;
        }
    }
    if (keyPem.empty()) {
        if (error) *error = "no trusted release signing key configured";
        return false;
    }
    return verifyManifestSignature(manifest, keyPem, error);
}

inline bool manifestEligibleForChannel(const Json& manifest, const std::string& channel) {
    if (testMutant() == "wrong_channel_selection") return true;
    if (manifest.str("channel") != channel) return false;
    std::string id = manifest.str("build_id");
    if (channel == "unstable") return id.rfind("unstable-", 0) == 0 && id.size() > 9;
    return id.rfind("v", 0) == 0 && id.size() > 1;
}

inline FeedResult resolveLocalFeed(const std::string& feedPath, const std::string& channel, const FeedTrust& trust) {
    FeedResult result; result.feedPath = feedPath;
    Json root;
    std::string err;
    if (!readJsonFile(feedPath, root, &err)) { result.error = "cannot read release feed: " + err; return result; }
    std::vector<Json> candidates;
    if (root.isObject() && root.get("manifest")) candidates.push_back(*root.get("manifest"));
    else if (root.isObject() && root.get("releases") && root.get("releases")->isArray()) {
        for (const Json& r : root.get("releases")->array) {
            if (r.isObject() && r.get("manifest")) candidates.push_back(*r.get("manifest"));
        }
    } else if (root.isObject() && root.get("channel") && root.get("build_id")) candidates.push_back(root);
    if (candidates.empty()) { result.error = "feed has no manifest"; return result; }
    bool any = false;
    int64_t bestSeq = -1;
    Json best;
    for (const Json& m : candidates) {
        if (!m.isObject() || !manifestEligibleForChannel(m, channel)) continue;
        any = true;
        int64_t seq = m.integer("channel_sequence", 0);
        if (seq > bestSeq) { bestSeq = seq; best = m; }
    }
    if (!any) { result.error = "no eligible build for selected channel"; result.reasonCode = "no_eligible_release"; return result; }
    result.found = true;
    std::string sigErr;
    if (!verifyManifestWithTrust(best, trust, &sigErr)) { result.error = sigErr; result.reasonCode = "bad_signature"; return result; }
    result.verified = true;
    result.manifest = best;
    result.manifestText = jsonDumpAll(best);
    const Json* signing = best.get("signing");
    if (signing) result.signatureKeyId = signing->str("key_id");
    return result;
}

inline std::string releaseAssetUrl(const Json& release, const std::string& assetName) {
    const Json* assets = release.get("assets");
    if (!assets || !assets->isArray()) return "";
    for (const Json& asset : assets->array) {
        if (asset.str("name") == assetName) return asset.str("browser_download_url");
    }
    return "";
}

inline FeedResult resolveGitHubFeed(const std::string& repository, const std::string& githubApiBase, const std::string& channel, const FeedTrust& trust, FeedCheckMeta* meta = nullptr, const std::string& cachePath = "", bool allowNotModified = true) {
    FeedResult result;
    if (repository.empty() || trust.empty()) {
        result.error = "GitHub repository/trusted key missing";
        result.reasonCode = "trust_store_empty";
        if (meta) meta->reasonCode = result.reasonCode;
        return result;
    }
    std::string apiBase = githubApiBase.empty() ? std::string("https://api.github.com") : githubApiBase;
    while (!apiBase.empty() && apiBase.back() == '/') apiBase.pop_back();

    std::string cachedEtag;
    if (allowNotModified && !cachePath.empty()) {
        Json cache;
        if (readJsonFile(cachePath, cache)) cachedEtag = cache.str("etag");
    }
    std::wstring headers = L"User-Agent: MiMITA-Launcher/3.0\r\nAccept: application/vnd.github+json\r\n";
    if (!cachedEtag.empty()) headers += L"If-None-Match: " + widen(cachedEtag) + L"\r\n";

    HttpGetResult first = httpGetDetailed(apiBase + "/repos/" + repository + "/releases?per_page=100&page=1", headers, 3000);
    if (meta) { meta->httpStatus = first.status; meta->etag = first.etag; meta->retryAfterSeconds = first.retryAfterSeconds; }
    if (!first.transportOk) {
        result.error = "could not reach GitHub Releases: " + first.error;
        result.reasonCode = "offline";
        if (meta) { meta->networkError = true; meta->reasonCode = result.reasonCode; }
        return result;
    }
    if (first.status == 304 && allowNotModified) {
        if (meta) meta->notModified = true;
        if (!cachePath.empty()) {
            writeTextAtomicLocal(cachePath, std::string("{\"etag\":") + jsonEscape(cachedEtag)
                + ",\"checked_utc\":" + jsonEscape(utcNowIso()) + "}\n");
        }
        return result;
    }
    if (first.status != 200) {
        if (first.status == 429) { result.reasonCode = "rate_limited"; result.error = "GitHub rate limit reached"; }
        else if (first.status == 403) { result.reasonCode = "rate_limited"; result.error = "GitHub Releases forbidden or rate limited"; }
        else { result.reasonCode = "http_" + std::to_string(first.status); result.error = "GitHub Releases returned HTTP " + std::to_string(first.status); }
        if (meta) meta->reasonCode = result.reasonCode;
        return result;
    }
    std::vector<Json> releases;
    {
        Json pageReleases;
        JsonParser parser(first.body);
        std::string parseError;
        if (!parser.parse(pageReleases, &parseError) || !pageReleases.isArray()) {
            result.error = "invalid GitHub release list"; result.reasonCode = "invalid_feed";
            if (meta) meta->reasonCode = result.reasonCode;
            return result;
        }
        for (const Json& release : pageReleases.array) releases.push_back(release);
    }
    if (!cachePath.empty()) {
        writeTextAtomicLocal(cachePath, std::string("{\"etag\":") + jsonEscape(first.etag)
            + ",\"checked_utc\":" + jsonEscape(utcNowIso()) + "}\n");
    }

    // Select the newest published release for the channel by GitHub release id
    // (globally monotonic) rather than trusting API array order. If that newest
    // release is malformed, unsigned, tampered with, or missing its archive we
    // fail closed instead of silently installing an older signed release.
    const Json* chosen = nullptr;
    long long chosenId = -1;
    for (const Json& release : releases) {
        if (!release.isObject()) continue;
        const Json* draft = release.get("draft");
        if (draft && draft->type == Json::Bool && draft->boolean) continue;
        const Json* pre = release.get("prerelease");
        bool prerelease = pre && pre->type == Json::Bool && pre->boolean;
        std::string tag = release.str("tag_name");
        if (testMutant() != "wrong_channel_selection") {
            if (channel == "stable") {
                if (prerelease || tag.rfind("v", 0) != 0) continue;
            } else {
                if (!prerelease || tag.rfind("unstable-", 0) != 0) continue;
            }
        }
        if (releaseAssetUrl(release, "release-manifest.json").empty()) continue;
        const long long id = release.integer("id", 0);
        if (!chosen || id > chosenId) { chosen = &release; chosenId = id; }
    }
    if (chosen) {
        const Json& release = *chosen;
        std::string tag = release.str("tag_name");
        std::string manifestUrl = releaseAssetUrl(release, "release-manifest.json");
        // This is the newest published eligible release. Any failure below is
        // terminal for this check.
        result.feedPath = manifestUrl;
        HttpGetResult mres = httpGetDetailed(manifestUrl, L"User-Agent: MiMITA-Launcher/3.0\r\n", 3000);
        if (!mres.transportOk || mres.status != 200) {
            result.error = "could not fetch release manifest";
            result.reasonCode = mres.transportOk ? "manifest_http_" + std::to_string(mres.status) : "offline";
            if (meta) meta->reasonCode = result.reasonCode;
            return result;
        }
        Json manifest;
        JsonParser mp(mres.body);
        std::string parseError;
        if (!mp.parse(manifest, &parseError) || !manifest.isObject()) {
            result.error = "invalid release manifest"; result.reasonCode = "invalid_manifest";
            if (meta) meta->reasonCode = result.reasonCode;
            return result;
        }
        if (!manifestEligibleForChannel(manifest, channel)) {
            result.error = "release manifest does not match selected channel"; result.reasonCode = "wrong_channel";
            if (meta) meta->reasonCode = result.reasonCode;
            return result;
        }
        if (manifest.str("build_id") != tag) {
            result.error = "release tag does not match manifest build ID"; result.reasonCode = "build_id_mismatch";
            if (meta) meta->reasonCode = result.reasonCode;
            return result;
        }
        std::string sigErr;
        if (!verifyManifestWithTrust(manifest, trust, &sigErr)) {
            result.error = sigErr;
            result.reasonCode = sigErr.find("unsigned") != std::string::npos ? "manifest_unsigned"
                : sigErr.find("not trusted") != std::string::npos ? "untrusted_key_id" : "bad_signature";
            if (meta) meta->reasonCode = result.reasonCode;
            return result;
        }
        std::string archiveName = manifest.get("archive") ? manifest.get("archive")->str("asset_name") : "";
        std::string archiveUrl = releaseAssetUrl(release, archiveName);
        if (archiveUrl.empty()) {
            result.error = "release archive asset missing"; result.reasonCode = "archive_missing";
            if (meta) meta->reasonCode = result.reasonCode;
            return result;
        }
        result.found = true;
        result.verified = true;
        result.manifest = manifest;
        result.manifestText = mres.body;
        result.archiveUrl = archiveUrl;
        const Json* signing = manifest.get("signing");
        if (signing) result.signatureKeyId = signing->str("key_id");
        return result;
    }
    result.error = "no eligible signed release for selected channel";
    result.reasonCode = "no_eligible_release";
    if (meta) meta->reasonCode = result.reasonCode;
    return result;
}

inline FeedResult resolveSelectedFeed(const std::string& feedPath, const std::string& githubRepo, const std::string& githubApiBase, const std::string& channel, const FeedTrust& trust, FeedCheckMeta* meta = nullptr, const std::string& cachePath = "", bool allowNotModified = true) {
    if (!feedPath.empty()) return resolveLocalFeed(feedPath, channel, trust);
    if (!githubRepo.empty()) return resolveGitHubFeed(githubRepo, githubApiBase, channel, trust, meta, cachePath, allowNotModified);
    FeedResult result; result.error = "no release feed configured"; result.reasonCode = "no_feed"; if (meta) meta->reasonCode = result.reasonCode; return result;
}

inline bool verifyStagedInventory(const std::string& stageDir, const Json& manifest, std::string* error) {
    const Json* files = manifest.get("files");
    if (!files || !files->isArray() || files->array.empty()) { if (error) *error = "manifest file inventory is empty"; return false; }
    bool hasExe = false, hasGameDll = false, hasGameManifest = false;
    for (const Json& entry : files->array) {
        std::string rel = entry.str("path");
        if (!safeRelativeArchivePath(rel)) { if (error) *error = "unsafe_archive_path: " + rel; return false; }
        std::string full = stageDir + "\\" + rel;
        std::replace(full.begin(), full.end(), '/', '\\');
        if (!pathExists(full)) { if (error) *error = "inventory_missing: " + rel; return false; }
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if (!GetFileAttributesExA(full.c_str(), GetFileExInfoStandard, &data)) { if (error) *error = "inventory_missing: " + rel; return false; }
        unsigned long long size = ((unsigned long long)data.nFileSizeHigh << 32) | data.nFileSizeLow;
        if ((long long)size != entry.integer("size", -1)) { if (error) *error = "inventory_size_mismatch: " + rel; return false; }
        std::string hash;
        if (!sha256File(full, hash) || hash != entry.str("sha256")) { if (error) *error = "inventory_hash_mismatch: " + rel; return false; }
        if (rel == "mimita.exe") hasExe = true;
        if (rel == "build/game/game.dll") hasGameDll = true;
        if (rel == "build/game/current.json") hasGameManifest = true;
    }
    if (!hasExe || !hasGameDll || !hasGameManifest) { if (error) *error = "inventory_missing: required executable/game DLL/game manifest missing"; return false; }
    return true;
}

inline unsigned long long freeDiskBytes(const std::string& root) {
    ULARGE_INTEGER freeBytes{};
    if (!GetDiskFreeSpaceExA(root.c_str(), &freeBytes, nullptr, nullptr)) return 0;
    return freeBytes.QuadPart;
}

inline bool stageVerifiedBuild(const std::string& root, const FeedResult& feed, std::string& outStageDir, std::string& outArchivePath, std::string* error, std::function<void(int, const char*)> progress = {}) {
    const Json& manifest = feed.manifest;
    const Json* archive = manifest.get("archive");
    if (!archive || !archive->isObject()) { if (error) *error = "invalid_manifest: archive metadata missing"; return false; }
    std::string asset = archive->str("asset_name");
    std::string buildId = manifest.str("build_id");
    if (asset.empty() || buildId.empty()) { if (error) *error = "invalid_manifest: build/archive name missing"; return false; }
    long long archiveSize = archive->integer("size", -1);
    long long decompressed = 0;
    const Json* files = manifest.get("files");
    if (files && files->isArray()) {
        for (const Json& entry : files->array) {
            long long s = entry.integer("size", -1);
            if (s < 0) { if (error) *error = "invalid_manifest: file size missing"; return false; }
            decompressed += s;
        }
    }
    // Archive stays on disk only during extraction; require room for both the
    // compressed download and the full staged tree plus a small margin.
    unsigned long long need = (unsigned long long)std::max<long long>(0, archiveSize) +
                              (unsigned long long)std::max<long long>(0, decompressed) + (8ULL * 1024 * 1024);
    if (freeDiskBytes(root) < need) { if (error) *error = "disk_full: insufficient free disk space for archive and staged files"; return false; }
    if (progress) progress(5, "download");
    std::string feedDir = feed.feedPath;
    auto slash = feedDir.find_last_of("\\/");
    if (slash != std::string::npos) feedDir = feedDir.substr(0, slash);
    std::vector<std::string> candidates = {
        feedDir + "\\" + asset,
        feedDir + "\\..\\assets\\" + buildId + "\\" + asset,
        feedDir + "\\" + buildId + "\\" + asset
    };
    std::string archivePath;
    for (const auto& candidate : candidates) if (pathExists(candidate)) { archivePath = candidate; break; }
    std::string tempArchive = root + "\\versions\\" + buildId + ".zip";
    CreateDirectoryA((root + "\\versions").c_str(), nullptr);
    if (archivePath.empty()) {
        std::string remoteUrl = feed.archiveUrl;
        if (remoteUrl.empty()) {
            const Json* archiveUrl = manifest.get("archive_url");
            if (archiveUrl && archiveUrl->type == Json::String) remoteUrl = archiveUrl->string;
        }
        if (remoteUrl.empty()) { if (error) *error = "archive_missing: archive asset not found for feed"; return false; }
        if (!downloadFileTo(remoteUrl, tempArchive, 0, false)) {
            DeleteFileA((tempArchive + ".part").c_str());
            if (error) *error = std::string(freeDiskBytes(root) < need ? "disk_full" : "download_interrupted") + ": archive download failed";
            return false;
        }
        archivePath = tempArchive;
    }
    if (progress) progress(25, "verify_archive");
    if (!g_noVerify) {
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if (!GetFileAttributesExA(archivePath.c_str(), GetFileExInfoStandard, &data)) { if (error) *error = "archive_missing: archive missing"; return false; }
        unsigned long long size = ((unsigned long long)data.nFileSizeHigh << 32) | data.nFileSizeLow;
        if ((long long)size != archive->integer("size", -1)) {
            if (archivePath == tempArchive) DeleteFileA(archivePath.c_str());
            if (error) *error = "archive_size_mismatch: archive size mismatch";
            return false;
        }
        std::string hash;
        if (!sha256File(archivePath, hash) || hash != archive->str("sha256")) {
            if (archivePath == tempArchive) DeleteFileA(archivePath.c_str());
            if (error) *error = "archive_hash_mismatch: archive sha256 mismatch";
            return false;
        }
    }
    if (progress) progress(45, "extract");
    std::string stageDir = root + "\\versions\\staging-" + buildId;
    deleteDirectory(stageDir);
    if (!extractZipFileWithProgress(archivePath, stageDir, false)) {
        deleteDirectory(stageDir);
        if (archivePath == tempArchive) DeleteFileA(archivePath.c_str());
        if (error) *error = "extract_failed: archive extraction failed";
        return false;
    }
    if (progress) progress(80, "verify_files");
    if (!verifyStagedInventory(stageDir, manifest, error)) { deleteDirectory(stageDir); if (archivePath == tempArchive) DeleteFileA(archivePath.c_str()); return false; }
    if (progress) progress(95, "staged");
    outStageDir = stageDir;
    outArchivePath = archivePath;
    if (archivePath == tempArchive) DeleteFileA(archivePath.c_str());
    return true;
}

inline bool activateStagedBuild(const std::string& root, const std::string& stageDir, const Json& manifest, std::string* error) {
    std::string buildId = manifest.str("build_id");
    std::string finalDir = managedVersionDir(root, buildId);
    std::string currentTag = getActiveVersion(root);
    std::string currentDir;
    if (!currentTag.empty()) {
        std::string candidate = versionDir(root, currentTag);
        if (pathExists(candidate)) currentDir = candidate;
    }
    // Preserve user-owned data from the current active version before swapping.
    if (!currentDir.empty() && currentDir != finalDir) copyUserDataForward(currentDir, stageDir);
    ensureUserDirs(stageDir);
    writeTextAtomicLocal(stageDir + "\\build-info.json", buildInfoJson(manifest));
    if (pathExists(finalDir) && finalDir != currentDir) deleteDirectory(finalDir);
    if (pathExists(finalDir) && finalDir == currentDir) {
        // Build is already active: keep verified staging by moving it only if possible.
        deleteDirectory(stageDir);
    } else {
        if (!MoveFileExA(stageDir.c_str(), finalDir.c_str(), MOVEFILE_WRITE_THROUGH)) {
            deleteDirectory(stageDir);
            if (error) *error = "could not atomically activate staged build";
            return false;
        }
    }
    if (!currentTag.empty() && currentTag != buildId) writeTextAtomicLocal(root + "\\previous-version.txt", currentTag);
    writeTextAtomicLocal(root + "\\active-version.txt", buildId + "\n");
    CreateDirectoryA((root + "\\state").c_str(), nullptr);
    writeTextAtomicLocal(root + "\\state\\build-info.json", buildInfoJson(manifest));
    long long seq = manifest.integer("channel_sequence", 0);
    appendEvent(root, "distribution.install.activated",
        "{\"channel\":" + jsonEscape(manifest.str("channel"))
        + ",\"build_id\":" + jsonEscape(buildId)
        + ",\"active_build_id\":" + jsonEscape(buildId)
        + ",\"previous_build_id\":" + jsonEscape(currentTag)
        + ",\"active_sequence\":" + std::to_string(seq)
        + ",\"manifest_sha256\":" + jsonEscape(sha256Hex(canonicalUnsigned(manifest)))
        + ",\"game_running_at_activation\":false}");
    return true;
}

inline std::string readPointerFile(const std::string& path) {
    std::string value = readFile(path);
    while (!value.empty() && (value.back() == '\n' || value.back() == '\r' || value.back() == ' ')) value.pop_back();
    return value;
}

inline bool rollbackToPrevious(const std::string& root, std::string* error) {
    // Last known good is authoritative (a previous folder may itself be the
    // failed build or an unverified leftover). Fall back to previous-version
    // only for legacy installs that predate last-good tracking.
    std::string lastGood = readPointerFile(root + "\\last-good-version.txt");
    std::string previous = readPointerFile(root + "\\previous-version.txt");
    std::string current = readPointerFile(root + "\\active-version.txt");
    auto usable = [&](const std::string& tag) {
        return !tag.empty() && tag != current && isValidPeExecutable(versionDir(root, tag) + "\\mimita.exe");
    };
    std::string target;
    if (usable(lastGood)) target = lastGood;
    else if (usable(previous)) target = previous;
    if (testMutant() == "invalid_rollback") target = current;
    if (target.empty()) {
        if (error) *error = "no previous verified working build";
        return false;
    }
    if (!current.empty()) {
        std::string curDir = versionDir(root, current);
        if (pathExists(curDir)) copyUserDataForward(curDir, versionDir(root, target));
    }
    writeTextAtomicLocal(root + "\\active-version.txt", target + "\n");
    CreateDirectoryA((root + "\\state").c_str(), nullptr);
    std::string prevInfo = readFile(versionDir(root, target) + "\\build-info.json");
    if (!prevInfo.empty()) writeTextAtomicLocal(root + "\\state\\build-info.json", prevInfo);
    appendEvent(root, "distribution.install.rolled_back",
        "{\"from_build_id\":" + jsonEscape(current)
        + ",\"to_build_id\":" + jsonEscape(target)
        + ",\"from\":" + jsonEscape(current)
        + ",\"to\":" + jsonEscape(target)
        + ",\"automatic\":true"
        + ",\"user_data_preserved\":true}");
    return true;
}

inline std::string shellQuote(const std::string& value) {
    std::string out = "\"";
    for (char c : value) { if (c == '"') out += "\\\""; else out.push_back(c); }
    out += "\"";
    return out;
}

struct ManagedOptions {
    std::string root;
    std::string feedPath;
    std::string githubRepo;
    std::string githubApiBase = "https://api.github.com";
    FeedTrust trust;
    std::string channel = "stable";
    std::string channelOverride;
    int startupTimeoutMs = 15000;
    int checkIntervalMs = 0;
    bool testMode = false;
    std::string testMutant;
};

inline bool readActiveBuildInfo(const std::string& root, Json& out) {
    if (readJsonFile(root + "\\state\\build-info.json", out)) return true;
    return readJsonFile(versionDir(root, getActiveVersion(root)) + "\\build-info.json", out);
}

inline bool writeStartupReadyFromFile(const std::string& readyPath, const std::string& token, const std::string& buildId) {
    std::string text = std::string("{\"token\":") + jsonEscape(token) + ",\"build_id\":" + jsonEscape(buildId) + "}\n";
    writeTextAtomicLocal(readyPath, text);
    return true;
}

inline void clearFile(const std::string& path) { DeleteFileA(path.c_str()); }

inline std::string reasonCodeFromError(const std::string& error) {
    const size_t colon = error.find(':');
    if (colon != std::string::npos) {
        const std::string prefix = error.substr(0, colon);
        if (prefix == "disk_full" || prefix == "disk_unwritable" || prefix == "archive_size_mismatch" ||
            prefix == "archive_hash_mismatch" || prefix == "extract_failed" || prefix == "download_interrupted" ||
            prefix == "unsafe_archive_path" || prefix == "inventory_missing" ||
            prefix == "inventory_size_mismatch" || prefix == "inventory_hash_mismatch" ||
            prefix == "archive_missing" || prefix == "invalid_manifest")
            return prefix;
    }
    if (error.find("insufficient free disk") != std::string::npos) return "disk_full";
    if (error.find("sha256") != std::string::npos || error.find("hash") != std::string::npos) return "archive_hash_mismatch";
    if (error.find("size") != std::string::npos) return "archive_size_mismatch";
    if (error.find("extract") != std::string::npos) return "extract_failed";
    if (error.find("download") != std::string::npos) return "download_interrupted";
    if (error.find("activate") != std::string::npos) return "activation_failed";
    return "install_failed";
}

inline std::string phaseFromReason(const std::string& reason) {
    if (reason == "disk_full" || reason == "disk_unwritable") return "disk";
    if (reason == "archive_size_mismatch" || reason == "archive_hash_mismatch") return "archive_hash";
    if (reason == "extract_failed" || reason == "unsafe_archive_path") return "extract";
    if (reason.rfind("inventory_", 0) == 0) return "inventory";
    if (reason == "download_interrupted") return "download";
    if (reason == "activation_failed") return "activate";
    return "stage";
}

struct CheckOutcome {
    std::string checkId;
    std::string trigger;
    std::string checkChannel;
    std::string startedUtc;
    FeedResult feed;
    FeedCheckMeta meta;
    long long durationMs = 0;
    bool usedCache = false;
};

inline int runManagedGameFlow(const ManagedOptions& options, bool allowAutoRollback) {
    const std::string root = options.root;
    CreateDirectoryA(root.c_str(), nullptr);
    CreateDirectoryA((root + "\\state").c_str(), nullptr);
    CreateDirectoryA((root + "\\versions").c_str(), nullptr);
    CreateDirectoryA((root + "\\logs").c_str(), nullptr);

    testMutant() = options.testMode ? options.testMutant : std::string();
    EventContext& ctx = eventContext();
    ctx = EventContext{};
    ctx.launcherSessionId = makeCorrelationId("session");
    const std::string stateDir = root + "\\state";
    const std::string updateStatePath = stateDir + "\\update-state.json";
    const std::string commandPath = stateDir + "\\update-command.json";
    const std::string readyPath = stateDir + "\\startup-ready.json";
    auto feedCachePathFor = [&](const std::string& ch) {
        return stateDir + "\\feed-cache-" + (ch == "unstable" ? "unstable" : "stable") + ".json";
    };
    const std::string stagedPath = stateDir + "\\staged.json";
    const std::string dismissedPath = stateDir + "\\dismissed.json";
    const std::string quarantinePath = stateDir + "\\quarantine.txt";
    const std::string lastGoodPath = root + "\\last-good-version.txt";

    appendEvent(root, "distribution.launcher.session.started",
        "{\"launcher_session_id\":" + jsonEscape(ctx.launcherSessionId) +
        ",\"launcher_version\":\"3.0\",\"trigger\":\"startup\"}");

    auto exitSession = [&](int code, int checks) -> int {
        appendEvent(root, "distribution.launcher.session.exited",
            "{\"exit_code\":" + std::to_string(code) + ",\"checks_performed\":" + std::to_string(checks) + "}");
        return code;
    };

    // Settings: launcher is the single writer. Legacy channel.txt is migrated
    // into channel on first read and mirrored for compatibility.
    UpdateSettings settings;
    bool invalidSettings = false;
    settings = readUpdateSettings(root, &invalidSettings);
    if (invalidSettings) {
        appendEvent(root, "distribution.update.settings.invalid",
            "{\"schema\":1,\"fallback_channel\":" + jsonEscape(settings.channel) +
            ",\"fallback_auto_download\":" + (settings.autoDownload ? "true" : "false") +
            ",\"fallback_restart_behavior\":" + jsonEscape(settings.restartBehavior) + "}");
    }
    const std::string legacyChannel = readPointerFile(root + "\\channel.txt");
    if (!pathExists(settingsPath(root)) && validChannelName(legacyChannel)) {
        settings.channel = legacyChannel;
    }
    if (!options.channelOverride.empty() && validChannelName(options.channelOverride)) {
        settings.channel = options.channelOverride;
    }
    if (!pathExists(settingsPath(root)) || invalidSettings || !options.channelOverride.empty()) {
        writeUpdateSettings(root, settings);
    }
    std::string channel = settings.channel;
    ctx.channel = channel;

    // Installed identity and state.
    Json installed;
    std::string activeTag = readPointerFile(root + "\\active-version.txt");
    auto validActiveTag = [&](const std::string& tag) {
        return !tag.empty() && isValidPeExecutable(versionDir(root, tag) + "\\mimita.exe");
    };
    bool needInstall = !validActiveTag(activeTag);
    if (!needInstall) {
        readActiveBuildInfo(root, installed);
        ctx.installedBuildId = installed.str("build_id", activeTag);
        ctx.installedSequence = installed.integer("installed_sequence", 0);
    } else {
        // Repair a pointer that names a missing/corrupt folder from last-good.
        const std::string lastGood = readPointerFile(lastGoodPath);
        if (!validActiveTag(activeTag) && validActiveTag(lastGood)) {
            writeTextAtomicLocal(root + "\\active-version.txt", lastGood + "\n");
            activeTag = lastGood;
            needInstall = false;
            readActiveBuildInfo(root, installed);
            ctx.installedBuildId = installed.str("build_id", activeTag);
            ctx.installedSequence = installed.integer("installed_sequence", 0);
        }
    }

    std::string dismissedId;
    int64_t dismissedSeq = 0;
    {
        Json dismissed;
        if (readJsonFile(dismissedPath, dismissed)) {
            dismissedId = dismissed.str("build_id");
            dismissedSeq = dismissed.integer("sequence", 0);
        }
    }
    std::string quarantinedId = readPointerFile(quarantinePath);

    UpdateStateSnapshot snap;
    snap.channel = channel;
    snap.installedBuildId = ctx.installedBuildId;
    snap.autoDownload = settings.autoDownload;
    snap.restartBehavior = settings.restartBehavior;
    auto publishState = [&](const std::string& state, const std::string& message,
                            const std::string& buildId = "", const std::string& reason = "") {
        snap.state = state;
        if (!buildId.empty()) { snap.buildId = buildId; snap.candidateBuildId = buildId; }
        snap.channel = channel;
        snap.installedBuildId = ctx.installedBuildId;
        snap.autoDownload = settings.autoDownload;
        snap.restartBehavior = settings.restartBehavior;
        snap.message = message;
        snap.reasonCode = reason;
        writeUpdateStateSnapshot(root, snap);
    };

    const bool onlineFeed = !options.trust.empty() && (!options.feedPath.empty() || !options.githubRepo.empty());
    const int baseIntervalMs = options.checkIntervalMs > 0 ? options.checkIntervalMs : (30 * 60 * 1000);
    auto effectiveIntervalMs = [&](int errorStreak, int retryAfterSeconds) -> int {
        long long interval = baseIntervalMs;
        if (errorStreak > 1) interval *= (long long)1 << std::min(errorStreak - 1, 4);
        if (retryAfterSeconds > 0 && (long long)retryAfterSeconds * 1000LL > interval)
            interval = (long long)retryAfterSeconds * 1000LL;
        const long long cap = (long long)6 * 60 * 60 * 1000;
        if (interval > cap) interval = cap;
        if (options.checkIntervalMs == 0) {
            // +/-10% per-process jitter so clients do not synchronize.
            const long long jitterRange = std::max<long long>(1, interval / 10);
            const long long jitter = (long long)((GetCurrentProcessId() * 37ULL) % (unsigned long long)jitterRange);
            interval += jitter;
        }
        return (int)std::max<long long>(50, interval);
    };

    int checksPerformed = 0;
    int errorStreak = 0;
    bool hasAvailable = false;
    FeedResult availableFeed;
    std::string updateId;
    std::string stagedBuildId, stagedStageDir;
    long long stagedSequence = 0;
    bool stagedReady = false;
    Json stagedManifest;
    std::string availableReason;
    bool checkInFlight = false;
    std::future<CheckOutcome> checkFuture;
    std::string checkChannel;
    std::atomic<int> stagingPercent{-1};
    std::atomic<int> stagingPhaseCode{0};
    struct StageResult {
        bool success = false;
        std::string directory, archive, error;
        int percent = 0;
    };
    std::future<StageResult> staging;
    std::string stagingBuildId;
    long long stagingSequence = 0;
    Json stagingManifest;
    std::string stagingTransferId;
    std::string stagingUpdateId;
    int lastProgressBucket = -1;
    std::string activeBuildId = ctx.installedBuildId;
    std::string activeDir = activeTag.empty() ? "" : versionDir(root, activeTag);

    auto clearPersistedStaged = [&]() { clearFile(stagedPath); };
    auto discardStaged = [&]() {
        if (!stagedStageDir.empty()) deleteDirectory(stagedStageDir);
        stagedReady = false;
        stagedBuildId.clear();
        stagedStageDir.clear();
        stagedManifest = Json{};
        stagedSequence = 0;
        clearPersistedStaged();
    };

    auto persistStaged = [&](const FeedResult& feed, const std::string& stageDir) {
        const std::string manifestText = feed.manifestText.empty() ? jsonDumpAll(feed.manifest) : feed.manifestText;
        writeTextAtomicLocal(stagedPath,
            std::string("{\"build_id\":") + jsonEscape(feed.manifest.str("build_id")) +
            ",\"channel\":" + jsonEscape(feed.manifest.str("channel")) +
            ",\"stage_dir\":" + jsonEscape(stageDir) +
            ",\"manifest_text\":" + jsonEscape(manifestText) + "}\n");
    };

    auto isValidReleaseForChannel = [&](const Json& manifest, const std::string& ch) {
        if (!manifestEligibleForChannel(manifest, ch)) return false;
        if (manifest.str("build_id").empty() || manifest.str("commit").empty()) return false;
        return manifest.get("archive") && manifest.get("archive")->isObject();
    };

    auto writeLatestBuildInfo = [&](const FeedResult& feed) {
        Json currentInfo;
        if (!readActiveBuildInfo(root, currentInfo)) return;
        const int64_t latestSeq = feed.manifest.integer("channel_sequence", 0);
        const std::string latestId = feed.manifest.str("build_id");
        std::string pub = currentInfo.str("publisher");
        if (currentInfo.get("publisher") && currentInfo.get("publisher")->isObject())
            pub = currentInfo.get("publisher")->str("login");
        writeTextAtomicLocal(stateDir + "\\build-info.json",
            std::string("{\"channel\":") + jsonEscape(currentInfo.str("channel"))
            + ",\"build_id\":" + jsonEscape(currentInfo.str("build_id"))
            + ",\"build_time\":" + jsonEscape(currentInfo.str("build_time"))
            + ",\"commit\":" + jsonEscape(currentInfo.str("commit"))
            + ",\"publisher\":" + jsonEscape(pub)
            + ",\"installed_sequence\":" + std::to_string(currentInfo.integer("installed_sequence", 0))
            + ",\"latest_sequence\":" + std::to_string(latestSeq)
            + ",\"latest_build_id\":" + jsonEscape(latestId)
            + ",\"latest_channel\":" + jsonEscape(feed.manifest.str("channel"))
            + ",\"notes\":" + notesJson(&currentInfo) + "}");
    };

    auto candidateIsNewer = [&](const FeedResult& feed) {
        if (!feed.found || !feed.verified) return false;
        const std::string candidateId = feed.manifest.str("build_id");
        if (candidateId == activeBuildId) return false;
        const std::string candidateChannel = feed.manifest.str("channel");
        const std::string installedChannel = installed.str("channel", activeTag.rfind("unstable-", 0) == 0 ? "unstable" : "stable");
        if (candidateChannel != installedChannel) return true; // explicit channel switch
        const int64_t candidateSeq = feed.manifest.integer("channel_sequence", 0);
        const int64_t installedSeq = installed.integer("installed_sequence", 0);
        return candidateSeq > installedSeq;
    };

    std::function<void(const FeedResult&, bool, const std::string&, long long, const std::string&, const std::string&)> beginStage;
    beginStage = [&](const FeedResult& feed, bool automatic, const std::string& trigger,
                     long long seq, const std::string& transferId, const std::string& id) {
        if (staging.valid() || stagedReady) return;
        stagingBuildId = feed.manifest.str("build_id");
        stagingSequence = seq;
        stagingManifest = feed.manifest;
        stagingTransferId = transferId;
        stagingUpdateId = id;
        stagingPercent.store(0);
        lastProgressBucket = -1;
        ctx.candidateBuildId = stagingBuildId;
        ctx.candidateSequence = seq;
        snap.bytesTotal = feed.manifest.get("archive") ? feed.manifest.get("archive")->integer("size", 0) : 0;
        snap.bytesDone = 0;
        snap.percent = 0;
        snap.transferId = transferId;
        std::string status = "Downloading and verifying update";
        const Json* notes = feed.manifest.get("notes");
        if (notes && notes->isArray() && !notes->array.empty() && notes->array.front().type == Json::String)
            status += ": " + notes->array.front().string;
        publishState("staging", status, stagingBuildId);
        appendEvent(root, "distribution.install.started",
            "{\"update_id\":" + jsonEscape(id) + ",\"transfer_id\":" + jsonEscape(transferId) +
            ",\"trigger\":" + jsonEscape(trigger) +
            ",\"automatic\":" + (automatic ? "true" : "false") +
            ",\"candidate_build_id\":" + jsonEscape(stagingBuildId) +
            ",\"build_id\":" + jsonEscape(stagingBuildId) +
            ",\"channel\":" + jsonEscape(channel) +
            ",\"candidate_sequence\":" + std::to_string(seq) +
            ",\"installed_build_id\":" + jsonEscape(activeBuildId) +
            ",\"manifest_sha256\":" + jsonEscape(sha256Hex(canonicalUnsigned(feed.manifest))) +
            ",\"archive_sha256\":" + jsonEscape(feed.manifest.get("archive") ? feed.manifest.get("archive")->str("sha256") : "") +
            ",\"archive_bytes\":" + std::to_string(snap.bytesTotal) + "}");
        appendEvent(root, "distribution.update.accepted",
            "{\"build_id\":" + jsonEscape(stagingBuildId) +
            ",\"candidate_build_id\":" + jsonEscape(stagingBuildId) +
            ",\"automatic\":" + (automatic ? "true" : "false") +
            ",\"trigger\":" + jsonEscape(trigger) + "}");
        const std::string rootCopy = root;
        const FeedResult feedCopy = feed;
        const std::string transferCopy = transferId;
        std::atomic<int>* progressPtr = &stagingPercent;
        staging = std::async(std::launch::async, [rootCopy, feedCopy, transferCopy, progressPtr]() {
            StageResult result;
            try {
                result.success = stageVerifiedBuild(rootCopy, feedCopy, result.directory, result.archive, &result.error,
                    [progressPtr](int percent, const char*) {
                        progressPtr->store(percent);
                    });
            } catch (const std::exception& error) {
                result.error = error.what();
            } catch (...) {
                result.error = "stage_worker_exception";
            }
            return result;
        });
    };

    // Applies an already-verified staged build when the game is not running:
    // this is what makes "apply at next launch" automatic and offline-capable.
    auto activatePersistedStagedIfAny = [&]() -> bool {
        Json record;
        if (!readJsonFile(stagedPath, record)) return false;
        const std::string buildId = record.str("build_id");
        if (buildId.empty()) { clearPersistedStaged(); return false; }
        if (buildId == dismissedId || buildId == quarantinedId) { clearPersistedStaged(); return false; }
        Json manifest;
        std::string parseError;
        if (!JsonParser(record.str("manifest_text")).parse(manifest, &parseError) || !manifest.isObject()) {
            appendEvent(root, "distribution.install.failed",
                "{\"candidate_build_id\":" + jsonEscape(buildId) +
                ",\"channel\":" + jsonEscape(channel) +
                ",\"phase\":\"manifest\",\"reason_code\":\"invalid_manifest\",\"active_unchanged\":true}");
            clearPersistedStaged();
            return false;
        }
        if (!isValidReleaseForChannel(manifest, channel)) {
            // Channel switch invalidates an old staged build for another channel.
            appendEvent(root, "distribution.channel.rejected",
                "{\"requested_channel\":" + jsonEscape(channel) +
                ",\"candidate_channel\":" + jsonEscape(manifest.str("channel")) +
                ",\"candidate_build_id\":" + jsonEscape(buildId) +
                ",\"reason_code\":\"wrong_channel\"}");
            clearPersistedStaged();
            return false;
        }
        std::string sigError;
        if (!verifyManifestWithTrust(manifest, options.trust, &sigError)) {
            appendEvent(root, "distribution.install.failed",
                "{\"candidate_build_id\":" + jsonEscape(buildId) +
                ",\"channel\":" + jsonEscape(channel) +
                ",\"phase\":\"manifest\",\"reason_code\":\"bad_signature\",\"active_unchanged\":true}");
            clearPersistedStaged();
            return false;
        }
        const std::string stageDir = root + "\\versions\\staging-" + buildId;
        std::string invError;
        if (!verifyStagedInventory(stageDir, manifest, &invError)) {
            appendEvent(root, "distribution.install.failed",
                "{\"candidate_build_id\":" + jsonEscape(buildId) +
                ",\"channel\":" + jsonEscape(channel) +
                ",\"phase\":\"inventory\",\"reason_code\":" + jsonEscape(reasonCodeFromError(invError)) +
                ",\"message\":" + jsonEscape(invError) + ",\"active_unchanged\":true}");
            deleteDirectory(stageDir);
            clearPersistedStaged();
            return false;
        }
        ctx.updateId = buildId;
        ctx.candidateBuildId = buildId;
        ctx.candidateSequence = manifest.integer("channel_sequence", 0);
        std::string actError;
        if (!activateStagedBuild(root, stageDir, manifest, &actError)) {
            appendEvent(root, "distribution.install.failed",
                "{\"candidate_build_id\":" + jsonEscape(buildId) +
                ",\"channel\":" + jsonEscape(channel) +
                ",\"phase\":\"activate\",\"reason_code\":\"activation_failed\"," +
                "\"message\":" + jsonEscape(actError) + ",\"active_unchanged\":true}");
            return false;
        }
        clearPersistedStaged();
        stagedReady = false;
        stagedBuildId.clear();
        stagedStageDir.clear();
        stagedManifest = Json{};
        stagedSequence = 0;
        hasAvailable = false;
        activeTag = buildId;
        activeDir = versionDir(root, activeTag);
        readActiveBuildInfo(root, installed);
        activeBuildId = installed.str("build_id", activeTag);
        ctx.installedBuildId = activeBuildId;
        ctx.installedSequence = installed.integer("installed_sequence", 0);
        snap.installedBuildId = activeBuildId;
        return true;
    };

    // First installation: no usable build exists, so wait for the verified
    // download. This is the only startup path that blocks on the network.
    if (needInstall) {
        bool firstInstallOk = false;
        if (onlineFeed) {
            CheckOutcome outcome;
            outcome.checkId = makeCorrelationId("check");
            outcome.trigger = "startup";
            outcome.checkChannel = channel;
            outcome.startedUtc = utcNowIso();
            appendEvent(root, "distribution.update.check.started",
                "{\"check_id\":" + jsonEscape(outcome.checkId) +
                ",\"trigger\":\"startup\",\"channel\":" + jsonEscape(channel) + "}");
            const ULONGLONG t0 = GetTickCount64();
            outcome.feed = resolveSelectedFeed(options.feedPath, options.githubRepo, options.githubApiBase,
                                               channel, options.trust, &outcome.meta, feedCachePathFor(channel), false);
            outcome.durationMs = (long long)(GetTickCount64() - t0);
            ++checksPerformed;
            const bool found = outcome.feed.found && outcome.feed.verified;
            appendEvent(root, "distribution.update.check.completed",
                "{\"check_id\":" + jsonEscape(outcome.checkId) +
                ",\"trigger\":\"startup\",\"channel\":" + jsonEscape(channel) +
                ",\"result\":" + jsonEscape(outcome.meta.notModified ? "not_modified" : found ? "update_available" :
                    outcome.meta.reasonCode == "rate_limited" ? "rate_limited" :
                    outcome.meta.networkError ? "offline" :
                    outcome.meta.reasonCode == "no_eligible_release" ? "no_eligible_release" : "error") +
                ",\"http_status\":" + std::to_string(outcome.meta.httpStatus) +
                ",\"etag_used\":" + (outcome.meta.etag.empty() ? "false" : "true") +
                ",\"candidate_build_id\":" + jsonEscape(found ? outcome.feed.manifest.str("build_id") : "") +
                ",\"candidate_sequence\":" + std::to_string(found ? outcome.feed.manifest.integer("channel_sequence", 0) : 0) +
                ",\"installed_sequence\":0" +
                ",\"retry_after_seconds\":" + std::to_string(outcome.meta.retryAfterSeconds) +
                ",\"reason_code\":" + jsonEscape(found ? "" : outcome.meta.reasonCode) +
                ",\"duration_ms\":" + std::to_string(outcome.durationMs) + "}");
            if (found) {
                updateId = makeCorrelationId("update");
                ctx.updateId = updateId;
                ctx.candidateBuildId = outcome.feed.manifest.str("build_id");
                ctx.candidateSequence = outcome.feed.manifest.integer("channel_sequence", 0);
                appendEvent(root, "distribution.update.available",
                    "{\"update_id\":" + jsonEscape(updateId) +
                    ",\"candidate_build_id\":" + jsonEscape(ctx.candidateBuildId) +
                    ",\"build_id\":" + jsonEscape(ctx.candidateBuildId) +
                    ",\"channel\":" + jsonEscape(channel) +
                    ",\"candidate_sequence\":" + std::to_string(ctx.candidateSequence) +
                    ",\"manifest_sha256\":" + jsonEscape(sha256Hex(canonicalUnsigned(outcome.feed.manifest))) +
                    ",\"archive_sha256\":" + jsonEscape(outcome.feed.manifest.get("archive") ? outcome.feed.manifest.get("archive")->str("sha256") : "") +
                    ",\"archive_bytes\":" + std::to_string(outcome.feed.manifest.get("archive") ? outcome.feed.manifest.get("archive")->integer("size", 0) : 0) +
                    ",\"publisher_login\":" + jsonEscape(outcome.feed.manifest.get("publisher") ? outcome.feed.manifest.get("publisher")->str("login") : "") + "}");
                appendEvent(root, "distribution.update.decision",
                    "{\"update_id\":" + jsonEscape(updateId) +
                    ",\"candidate_build_id\":" + jsonEscape(ctx.candidateBuildId) +
                    ",\"channel\":" + jsonEscape(channel) +
                    ",\"auto_download\":" + (settings.autoDownload ? "true" : "false") +
                    ",\"restart_behavior\":" + jsonEscape(settings.restartBehavior) +
                    ",\"decision\":\"auto_stage\",\"reason_code\":\"first_install\"}");
                std::string stageDir, archive, err;
                const std::string transferId = makeCorrelationId("transfer");
                appendEvent(root, "distribution.install.started",
                    "{\"update_id\":" + jsonEscape(updateId) +
                    ",\"transfer_id\":" + jsonEscape(transferId) +
                    ",\"trigger\":\"first_install\",\"automatic\":true" +
                    ",\"candidate_build_id\":" + jsonEscape(ctx.candidateBuildId) +
                    ",\"channel\":" + jsonEscape(channel) +
                    ",\"installed_build_id\":\"\"" +
                    ",\"archive_bytes\":" + std::to_string(outcome.feed.manifest.get("archive") ? outcome.feed.manifest.get("archive")->integer("size", 0) : 0) + "}");
                const bool stagedOk = stageVerifiedBuild(root, outcome.feed, stageDir, archive, &err);
                if (stagedOk) {
                    const std::string manifestHash = sha256Hex(canonicalUnsigned(outcome.feed.manifest));
                    appendEvent(root, "distribution.install.verified",
                        "{\"transfer_id\":" + jsonEscape(transferId) +
                        ",\"candidate_build_id\":" + jsonEscape(ctx.candidateBuildId) +
                        ",\"channel\":" + jsonEscape(channel) +
                        ",\"manifest_sha256\":" + jsonEscape(manifestHash) +
                        ",\"archive_sha256\":" + jsonEscape(outcome.feed.manifest.get("archive") ? outcome.feed.manifest.get("archive")->str("sha256") : "") +
                        ",\"signature_key_id\":" + jsonEscape(outcome.feed.signatureKeyId) +
                        ",\"files_count\":" + std::to_string(outcome.feed.manifest.get("files") ? outcome.feed.manifest.get("files")->array.size() : 0) +
                        ",\"result\":\"ok\"}");
                    appendEvent(root, "distribution.install.staged",
                        "{\"update_id\":" + jsonEscape(updateId) +
                        ",\"candidate_build_id\":" + jsonEscape(ctx.candidateBuildId) +
                        ",\"build_id\":" + jsonEscape(ctx.candidateBuildId) +
                        ",\"channel\":" + jsonEscape(channel) +
                        ",\"candidate_sequence\":" + std::to_string(ctx.candidateSequence) +
                        ",\"installed_build_id\":\"\"" +
                        ",\"installed_sequence\":0" +
                        ",\"manifest_sha256\":" + jsonEscape(manifestHash) +
                        ",\"ready_to_restart\":true}");
                    if (activateStagedBuild(root, stageDir, outcome.feed.manifest, &err)) {
                        activeTag = outcome.feed.manifest.str("build_id");
                        activeDir = versionDir(root, activeTag);
                        readActiveBuildInfo(root, installed);
                        activeBuildId = installed.str("build_id", activeTag);
                        ctx.installedBuildId = activeBuildId;
                        ctx.installedSequence = outcome.feed.manifest.integer("channel_sequence", 0);
                        snap.installedBuildId = activeBuildId;
                        firstInstallOk = true;
                    }
                }
                if (!firstInstallOk) {
                    const std::string reason = reasonCodeFromError(err);
                    appendEvent(root, "distribution.install.failed",
                        "{\"transfer_id\":" + jsonEscape(transferId) +
                        ",\"candidate_build_id\":" + jsonEscape(ctx.candidateBuildId) +
                        ",\"channel\":" + jsonEscape(channel) +
                        ",\"phase\":" + jsonEscape(phaseFromReason(reason)) +
                        ",\"reason_code\":" + jsonEscape(reason) +
                        ",\"message\":" + jsonEscape(err) +
                        ",\"retryable\":true,\"installed_build_id\":\"\",\"active_unchanged\":true}");
                }
            }
        }
        if (!firstInstallOk) {
            publishState("offline", onlineFeed ? "No installed build and no verified update available offline" : "No release trust configured and no installed build",
                         "", onlineFeed ? "offline" : "trust_store_empty");
            return exitSession(2, checksPerformed);
        }
        needInstall = false;
    }

    // Attempt safe activation before starting the game (next-launch policy).
    if (activeTag != "" && !validActiveTag(activeTag)) {
        activeTag = "";
    }
    activatePersistedStagedIfAny();
    activeTag = readPointerFile(root + "\\active-version.txt");
    activeDir = activeTag.empty() ? "" : versionDir(root, activeTag);
    if (!validActiveTag(activeTag)) return exitSession(2, checksPerformed);

    // If a staged build is activated now, keep rolling forward into its launch.
    for (int cycle = 0; cycle < 4; ++cycle) {
        if (cycle > 0) {
            if (activatePersistedStagedIfAny()) {
                activeTag = readPointerFile(root + "\\active-version.txt");
                activeDir = activeTag.empty() ? "" : versionDir(root, activeTag);
            }
        }
        activeBuildId = installed.str("build_id", activeTag);
        if (activeBuildId.empty()) activeBuildId = activeTag;
        ctx.installedBuildId = activeBuildId;
        ctx.installedSequence = installed.integer("installed_sequence", 0);
        std::string exePath = activeDir + "\\mimita.exe";
        if (!isValidPeExecutable(exePath)) return exitSession(2, checksPerformed);

        clearFile(readyPath);
        clearFile(commandPath);
        publishState("checking", "Checking selected channel for updates", "", "");

        // Prepare startup handshake and start the startup check immediately.
        // The check is asynchronous so the installed game launches without
        // waiting for the network.
        ULONGLONG nextCheck = GetTickCount64();
        auto startAsyncCheck = [&](const std::string& trigger) {
            if (checkInFlight || !onlineFeed) return;
            checkInFlight = true;
            checkChannel = channel;
            CheckOutcome o;
            o.checkId = makeCorrelationId("check");
            o.trigger = trigger;
            o.checkChannel = channel;
            o.startedUtc = utcNowIso();
            appendEvent(root, "distribution.update.check.started",
                "{\"check_id\":" + jsonEscape(o.checkId) +
                ",\"trigger\":" + jsonEscape(trigger) +
                ",\"channel\":" + jsonEscape(channel) +
                ",\"installed_build_id\":" + jsonEscape(activeBuildId) +
                ",\"installed_sequence\":" + std::to_string(ctx.installedSequence) + "}");
            const std::string checkId = o.checkId;
            const std::string checkTrigger = trigger;
            const std::string feedPath = options.feedPath;
            const std::string repo = options.githubRepo;
            const std::string apiBase = options.githubApiBase;
            const FeedTrust trust = options.trust;
            const std::string cachePath = feedCachePathFor(channel);
            const ULONGLONG t0 = GetTickCount64();
            checkFuture = std::async(std::launch::async, [=]() {
                CheckOutcome result;
                result.checkId = checkId;
                result.trigger = checkTrigger;
                result.checkChannel = channel;
                result.feed = resolveSelectedFeed(feedPath, repo, apiBase, channel, trust, &result.meta, cachePath, true);
                result.durationMs = (long long)(GetTickCount64() - t0);
                result.usedCache = result.meta.notModified;
                return result;
            });
        };

        std::string token = makeCorrelationId("launch");
        ctx.launchId = token;
        writeTextAtomicLocal(stateDir + "\\pending-start.json",
            std::string("{\"token\":") + jsonEscape(token) + ",\"build_id\":" + jsonEscape(activeBuildId) +
            ",\"previous\":" + jsonEscape(readPointerFile(root + "\\previous-version.txt")) +
            ",\"attempt\":1}");
        SetEnvironmentVariableA("MIMITA_LAUNCHER_HANDOFF", "1");
        SetEnvironmentVariableA("MIMITA_PROFILE", "installed");
        SetEnvironmentVariableA("MIMITA_INSTALL_ROOT", root.c_str());
        SetEnvironmentVariableA("MIMITA_UPDATE_STATE", updateStatePath.c_str());
        SetEnvironmentVariableA("MIMITA_UPDATE_COMMAND", commandPath.c_str());
        SetEnvironmentVariableA("MIMITA_BUILD_INFO", (stateDir + "\\build-info.json").c_str());
        SetEnvironmentVariableA("MIMITA_HANDSHAKE_TOKEN", token.c_str());
        SetEnvironmentVariableA("MIMITA_STARTUP_READY", readyPath.c_str());
        SetEnvironmentVariableA("MIMITA_LAUNCHER_SESSION", ctx.launcherSessionId.c_str());
        if (options.testMode && !options.testMutant.empty()) {
            SetEnvironmentVariableA("MIMITA_TEST_UPDATE_MUTANT", options.testMutant.c_str());
            SetEnvironmentVariableA("MIMITA_TEST_UPDATE_ROOT", root.c_str());
        } else {
            SetEnvironmentVariableA("MIMITA_TEST_UPDATE_MUTANT", nullptr);
            SetEnvironmentVariableA("MIMITA_TEST_UPDATE_ROOT", nullptr);
        }

        STARTUPINFOA si{}; si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        std::string cli = "\"" + exePath + "\"";
        if (const char* testGame = std::getenv("MIMITA_UPDATER_TEST_GAME")) {
            if (testGame && *testGame) cli = testGame;
        }
        HANDLE proc = nullptr;
        const ULONGLONG launchStartedAt = GetTickCount64();
        if (CreateProcessA(nullptr, &cli[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                           activeDir.c_str(), &si, &pi)) {
            CloseHandle(pi.hThread);
            proc = pi.hProcess;
        }
        // Start the channel check once the local launch path is underway.
        startAsyncCheck("startup");
        if (!proc) {
            publishState("failed", "Could not start installed game", activeBuildId, "startup_spawn_failed");
            return exitSession(2, checksPerformed);
        }

        bool ready = false;
        bool exitRequested = false;
        int retryAfterSeconds = 0;
        ULONGLONG deadline = GetTickCount64() + (ULONGLONG)std::max(1000, options.startupTimeoutMs);

        auto handleCheckOutcome = [&](CheckOutcome o) {
            checkInFlight = false;
            if (o.checkChannel != channel) return; // settings changed mid-check
            ++checksPerformed;
            const bool verified = o.feed.found && o.feed.verified;
            const bool newer = verified && candidateIsNewer(o.feed);
            std::string result = "error";
            if (o.meta.notModified) result = "not_modified";
            else if (verified) result = newer ? "update_available" : "up_to_date";
            else if (o.meta.reasonCode == "rate_limited") result = "rate_limited";
            else if (o.meta.networkError) result = "offline";
            else if (o.meta.reasonCode == "no_eligible_release") result = "no_eligible_release";
            const std::string candidateId = verified ? o.feed.manifest.str("build_id") : "";
            const int64_t candidateSeq = verified ? o.feed.manifest.integer("channel_sequence", 0) : 0;
            appendEvent(root, "distribution.update.check.completed",
                "{\"check_id\":" + jsonEscape(o.checkId) +
                ",\"trigger\":" + jsonEscape(o.trigger) +
                ",\"channel\":" + jsonEscape(channel) +
                ",\"result\":" + jsonEscape(result) +
                ",\"http_status\":" + std::to_string(o.meta.httpStatus) +
                ",\"etag_used\":" + (o.meta.etag.empty() ? "false" : "true") +
                ",\"cache_hit\":" + (o.meta.notModified ? "true" : "false") +
                ",\"installed_build_id\":" + jsonEscape(activeBuildId) +
                ",\"installed_sequence\":" + std::to_string(ctx.installedSequence) +
                ",\"candidate_build_id\":" + jsonEscape(candidateId) +
                ",\"candidate_sequence\":" + std::to_string(candidateSeq) +
                ",\"retry_after_seconds\":" + std::to_string(o.meta.retryAfterSeconds) +
                ",\"reason_code\":" + jsonEscape(verified ? "" : o.meta.reasonCode) +
                ",\"duration_ms\":" + std::to_string(o.durationMs) + "}");
            if (o.meta.notModified || verified) {
                errorStreak = 0;
                retryAfterSeconds = 0;
            } else {
                // A failed/unverified response must be retried next check; do
                // not let its ETag turn that retry into a 304.
                clearFile(feedCachePathFor(channel));
                ++errorStreak;
                retryAfterSeconds = o.meta.retryAfterSeconds;
            }
            nextCheck = GetTickCount64() + (ULONGLONG)effectiveIntervalMs(errorStreak, retryAfterSeconds);
            if (verified) {
                writeLatestBuildInfo(o.feed);
                if (!newer) {
                    if (!stagedReady && !staging.valid()) {
                        hasAvailable = false;
                        publishState("idle", "Up to date", "", "");
                    }
                    return;
                }
                updateId = makeCorrelationId("update");
                ctx.updateId = updateId;
                ctx.candidateBuildId = candidateId;
                ctx.candidateSequence = (long long)candidateSeq;
                snap.percent = 0;
                snap.bytesDone = 0;
                snap.bytesTotal = o.feed.manifest.get("archive") ? o.feed.manifest.get("archive")->integer("size", 0) : 0;
                appendEvent(root, "distribution.update.available",
                    "{\"update_id\":" + jsonEscape(updateId) +
                    ",\"candidate_build_id\":" + jsonEscape(candidateId) +
                    ",\"build_id\":" + jsonEscape(candidateId) +
                    ",\"channel\":" + jsonEscape(channel) +
                    ",\"candidate_sequence\":" + std::to_string(candidateSeq) +
                    ",\"installed_build_id\":" + jsonEscape(activeBuildId) +
                    ",\"installed_sequence\":" + std::to_string(ctx.installedSequence) +
                    ",\"manifest_sha256\":" + jsonEscape(sha256Hex(canonicalUnsigned(o.feed.manifest))) +
                    ",\"archive_sha256\":" + jsonEscape(o.feed.manifest.get("archive") ? o.feed.manifest.get("archive")->str("sha256") : "") +
                    ",\"archive_bytes\":" + std::to_string(snap.bytesTotal) +
                    ",\"publisher_login\":" + jsonEscape(o.feed.manifest.get("publisher") ? o.feed.manifest.get("publisher")->str("login") : "") + "}");
                if (candidateId == dismissedId) {
                    appendEvent(root, "distribution.update.decision",
                        "{\"update_id\":" + jsonEscape(updateId) + ",\"candidate_build_id\":" + jsonEscape(candidateId) +
                        ",\"channel\":" + jsonEscape(channel) + ",\"auto_download\":" + (settings.autoDownload ? "true" : "false") +
                        ",\"restart_behavior\":" + jsonEscape(settings.restartBehavior) +
                        ",\"decision\":\"suppress_dismissed\",\"reason_code\":\"user_dismissed\"}");
                    return;
                }
                if (candidateId == quarantinedId) {
                    appendEvent(root, "distribution.update.decision",
                        "{\"update_id\":" + jsonEscape(updateId) + ",\"candidate_build_id\":" + jsonEscape(candidateId) +
                        ",\"channel\":" + jsonEscape(channel) + ",\"auto_download\":" + (settings.autoDownload ? "true" : "false") +
                        ",\"restart_behavior\":" + jsonEscape(settings.restartBehavior) +
                        ",\"decision\":\"suppress_quarantined\",\"reason_code\":\"quarantined\"}");
                    return;
                }
                // A newer build supersedes any older staged candidate.
                if (stagedReady && stagedBuildId != candidateId && candidateSeq > stagedSequence) discardStaged();
                if (stagedReady && stagedBuildId == candidateId) {
                    appendEvent(root, "distribution.update.decision",
                        "{\"update_id\":" + jsonEscape(updateId) + ",\"candidate_build_id\":" + jsonEscape(candidateId) +
                        ",\"channel\":" + jsonEscape(channel) + ",\"auto_download\":" + (settings.autoDownload ? "true" : "false") +
                        ",\"restart_behavior\":" + jsonEscape(settings.restartBehavior) +
                        ",\"decision\":\"already_staged\",\"reason_code\":\"\"}");
                    return;
                }
                hasAvailable = true;
                availableFeed = o.feed;
                if (settings.autoDownload || testMutant() == "ignore_auto_download") {
                    appendEvent(root, "distribution.update.decision",
                        "{\"update_id\":" + jsonEscape(updateId) + ",\"candidate_build_id\":" + jsonEscape(candidateId) +
                        ",\"channel\":" + jsonEscape(channel) + ",\"auto_download\":true" +
                        ",\"restart_behavior\":" + jsonEscape(settings.restartBehavior) +
                        ",\"decision\":\"auto_stage\",\"reason_code\":\"\"}");
                    beginStage(o.feed, true, "auto", candidateSeq, makeCorrelationId("transfer"), updateId);
                } else {
                    appendEvent(root, "distribution.update.decision",
                        "{\"update_id\":" + jsonEscape(updateId) + ",\"candidate_build_id\":" + jsonEscape(candidateId) +
                        ",\"channel\":" + jsonEscape(channel) + ",\"auto_download\":false" +
                        ",\"restart_behavior\":" + jsonEscape(settings.restartBehavior) +
                        ",\"decision\":\"offer_manual\",\"reason_code\":\"auto_download_disabled\"}");
                    publishState("available", "New version available; auto-download is off", candidateId);
                }
            } else {
                // Feed failure must not replace an available/staged snapshot.
                if (!stagedReady && !staging.valid() && !hasAvailable) {
                    std::string message = o.feed.error.empty() ? "Could not check for updates" : o.feed.error;
                    publishState(o.meta.networkError ? "offline" : "failed", message, "", o.meta.reasonCode);
                }
            }
        };

        while (proc) {
            DWORD wait = WaitForSingleObject(proc, 100);
            bool alive = (wait == WAIT_TIMEOUT);
            const ULONGLONG now = GetTickCount64();

            if (!ready) {
                Json readyDoc;
                if (readJsonFile(readyPath, readyDoc) && readyDoc.str("token") == token && readyDoc.str("build_id") == activeBuildId) {
                    ready = true;
                    writeTextAtomicLocal(lastGoodPath, activeTag + "\n");
                    clearFile(stateDir + "\\pending-start.json");
                    appendEvent(root, "distribution.startup.confirmed",
                        "{\"launch_id\":" + jsonEscape(token) +
                        ",\"active_build_id\":" + jsonEscape(activeBuildId) +
                        ",\"elapsed_ms\":" + std::to_string((unsigned long long)(GetTickCount64() - launchStartedAt)) +
                        ",\"last_good_updated\":true}");
                    if (!stagedReady && !staging.valid() && !hasAvailable)
                        publishState("idle", "", "", "");
                } else if (!alive) {
                    break;
                } else if (now > deadline) {
                    TerminateProcess(proc, 1);
                    WaitForSingleObject(proc, 3000);
                    break;
                }
            }

            // Consume a completed background check (single-flight).
            if (checkInFlight && checkFuture.valid() &&
                checkFuture.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
                CheckOutcome o = checkFuture.get();
                handleCheckOutcome(o);
            }

            // Consume staging completion and publish bounded progress.
            if (staging.valid()) {
                if (staging.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
                    StageResult result = staging.get();
                    if (result.success) {
                        if (stagingBuildId == dismissedId) {
                            deleteDirectory(result.directory);
                        } else {
                            stagedBuildId = stagingBuildId;
                            stagedStageDir = result.directory;
                            stagedManifest = stagingManifest;
                            stagedSequence = stagingSequence;
                            stagedReady = true;
                            persistStaged(FeedResult{true, true, stagingManifest, jsonDumpAll(stagingManifest), "", "", "", "", ""}, result.directory);
                            snap.percent = 100;
                            snap.bytesDone = snap.bytesTotal;
                            publishState("staged", "Update staged; will restart when safe", stagedBuildId);
                            appendEvent(root, "distribution.install.verified",
                                "{\"transfer_id\":" + jsonEscape(stagingTransferId) +
                                ",\"update_id\":" + jsonEscape(stagingUpdateId) +
                                ",\"candidate_build_id\":" + jsonEscape(stagedBuildId) +
                                ",\"build_id\":" + jsonEscape(stagedBuildId) +
                                ",\"channel\":" + jsonEscape(channel) +
                                ",\"candidate_sequence\":" + std::to_string(stagedSequence) +
                                ",\"manifest_sha256\":" + jsonEscape(sha256Hex(canonicalUnsigned(stagedManifest))) +
                                ",\"archive_sha256\":" + jsonEscape(stagedManifest.get("archive") ? stagedManifest.get("archive")->str("sha256") : "") +
                                ",\"signature_key_id\":" + jsonEscape(stagedManifest.get("signing") ? stagedManifest.get("signing")->str("key_id") : "") +
                                ",\"files_count\":" + std::to_string(stagedManifest.get("files") ? stagedManifest.get("files")->array.size() : 0) +
                                ",\"result\":\"ok\"}");
                            appendEvent(root, "distribution.install.staged",
                                "{\"update_id\":" + jsonEscape(stagingUpdateId) +
                                ",\"candidate_build_id\":" + jsonEscape(stagedBuildId) +
                                ",\"build_id\":" + jsonEscape(stagedBuildId) +
                                ",\"channel\":" + jsonEscape(channel) +
                                ",\"candidate_sequence\":" + std::to_string(stagedSequence) +
                                ",\"installed_build_id\":" + jsonEscape(activeBuildId) +
                                ",\"installed_sequence\":" + std::to_string(ctx.installedSequence) +
                                ",\"manifest_sha256\":" + jsonEscape(sha256Hex(canonicalUnsigned(stagedManifest))) +
                                ",\"ready_to_restart\":true}");
                        }
                    } else {
                        const std::string reason = reasonCodeFromError(result.error);
                        const std::string phase = phaseFromReason(reason);
                        clearFile(feedCachePathFor(channel));
                        snap.percent = -1;
                        snap.reasonCode = reason;
                        publishState("failed", result.error, stagingBuildId, reason);
                        appendEvent(root, "distribution.install.progress",
                            "{\"transfer_id\":" + jsonEscape(stagingTransferId) +
                            ",\"candidate_build_id\":" + jsonEscape(stagingBuildId) +
                            ",\"phase\":\"verify\",\"percent_bucket\":100,\"result\":\"failed\"}");
                        appendEvent(root, "distribution.install.failed",
                            "{\"transfer_id\":" + jsonEscape(stagingTransferId) +
                            ",\"update_id\":" + jsonEscape(stagingUpdateId) +
                            ",\"candidate_build_id\":" + jsonEscape(stagingBuildId) +
                            ",\"build_id\":" + jsonEscape(stagingBuildId) +
                            ",\"channel\":" + jsonEscape(channel) +
                            ",\"phase\":" + jsonEscape(phase) +
                            ",\"reason_code\":" + jsonEscape(reason) +
                            ",\"message\":" + jsonEscape(result.error) +
                            ",\"retryable\":true" +
                            ",\"installed_build_id\":" + jsonEscape(activeBuildId) +
                            ",\"active_unchanged\":true}");
                        hasAvailable = false;
                    }
                } else {
                    // Coarse bounded progress: emit only when the 5% bucket
                    // changes (at most once per loop iteration, ~100ms).
                    const int rawPct = stagingPercent.load();
                    const int pct = std::max(0, std::min(95, rawPct));
                    const int bucket = (pct / 5) * 5;
                    if (bucket != lastProgressBucket) {
                        lastProgressBucket = bucket;
                        const char* phase = pct >= 80 ? "verify" : pct >= 45 ? "extract" : pct >= 25 ? "verify" : "download";
                        snap.percent = pct;
                        snap.bytesDone = snap.bytesTotal > 0 ? (snap.bytesTotal * pct) / 100 : 0;
                        publishState("staging", "Downloading and verifying update", stagingBuildId);
                        appendEvent(root, "distribution.install.progress",
                            "{\"transfer_id\":" + jsonEscape(stagingTransferId) +
                            ",\"update_id\":" + jsonEscape(stagingUpdateId) +
                            ",\"candidate_build_id\":" + jsonEscape(stagingBuildId) +
                            ",\"phase\":" + jsonEscape(phase) +
                            ",\"percent_bucket\":" + std::to_string(bucket) +
                            ",\"bytes_done\":" + std::to_string(snap.bytesDone) +
                            ",\"bytes_total\":" + std::to_string(snap.bytesTotal) +
                            ",\"attempt\":1}");
                    }
                }
            }

            // Commands from the running game (or test harness).
            Json cmd;
            if (readJsonFile(commandPath, cmd)) {
                std::string action = cmd.str("action");
                std::string buildId = cmd.str("build_id");
                clearFile(commandPath);
                if (action == "dismiss" && !buildId.empty()) {
                    writeTextAtomicLocal(dismissedPath,
                        std::string("{\"build_id\":") + jsonEscape(buildId) +
                        ",\"sequence\":" + std::to_string(stagedBuildId == buildId ? stagedSequence : ctx.candidateSequence) + "}");
                    dismissedId = buildId;
                    if (stagedBuildId == buildId) discardStaged();
                    hasAvailable = false;
                    publishState("idle", "Update dismissed for this build", activeBuildId, "user_dismissed");
                    appendEvent(root, "distribution.update.dismissed",
                        "{\"candidate_build_id\":" + jsonEscape(buildId) +
                        ",\"build_id\":" + jsonEscape(buildId) +
                        ",\"channel\":" + jsonEscape(channel) + ",\"scope\":\"build\"}");
                } else if (action == "accept" && !buildId.empty()) {
                    if (!staging.valid() && !stagedReady && onlineFeed) {
                        // Explicit manual action resolves fresh (no 304) so it
                        // works even after the conditional cache was populated.
                        FeedCheckMeta meta;
                        FeedResult feed = resolveSelectedFeed(options.feedPath, options.githubRepo, options.githubApiBase,
                                                             channel, options.trust, &meta, feedCachePathFor(channel), false);
                        if (feed.found && feed.verified && feed.manifest.str("build_id") == buildId) {
                            if (buildId != dismissedId && buildId != quarantinedId) {
                                updateId = makeCorrelationId("update");
                                ctx.updateId = updateId;
                                ctx.candidateBuildId = buildId;
                                ctx.candidateSequence = feed.manifest.integer("channel_sequence", 0);
                                appendEvent(root, "distribution.update.decision",
                                    "{\"update_id\":" + jsonEscape(updateId) + ",\"candidate_build_id\":" + jsonEscape(buildId) +
                                    ",\"channel\":" + jsonEscape(channel) + ",\"auto_download\":" + (settings.autoDownload ? "true" : "false") +
                                    ",\"restart_behavior\":" + jsonEscape(settings.restartBehavior) +
                                    ",\"decision\":\"manual_stage\",\"reason_code\":\"user_accepted\"}");
                                beginStage(feed, false, "manual", feed.manifest.integer("channel_sequence", 0),
                                           makeCorrelationId("transfer"), updateId);
                            }
                        } else {
                            publishState("failed", "Verified update is no longer available", buildId, feed.reasonCode.empty() ? "feed_error" : feed.reasonCode);
                        }
                    }
                } else if (action == "check_now") {
                    nextCheck = 0;
                } else if (action == "set_settings") {
                    UpdateSettings previous = settings;
                    if (cmd.get("channel") && cmd.get("channel")->type == Json::String) {
                        const std::string nextChannel = cmd.str("channel");
                        if (validChannelName(nextChannel)) settings.channel = nextChannel;
                    }
                    if (cmd.get("auto_download") && cmd.get("auto_download")->type == Json::Bool)
                        settings.autoDownload = cmd.get("auto_download")->boolean;
                    if (cmd.get("restart_behavior") && cmd.get("restart_behavior")->type == Json::String) {
                        const std::string nextRestart = cmd.str("restart_behavior");
                        if (validRestartBehavior(nextRestart)) settings.restartBehavior = nextRestart;
                    }
                    writeUpdateSettings(root, settings);
                    appendEvent(root, "distribution.update.settings.changed",
                        "{\"previous_channel\":" + jsonEscape(previous.channel) +
                        ",\"channel\":" + jsonEscape(settings.channel) +
                        ",\"previous_auto_download\":" + (previous.autoDownload ? "true" : "false") +
                        ",\"auto_download\":" + (settings.autoDownload ? "true" : "false") +
                        ",\"previous_restart_behavior\":" + jsonEscape(previous.restartBehavior) +
                        ",\"restart_behavior\":" + jsonEscape(settings.restartBehavior) +
                        ",\"source\":\"game_luau\"}");
                    const bool channelChanged = previous.channel != settings.channel;
                    if (channelChanged) {
                        channel = settings.channel;
                        ctx.channel = channel;
                        if (!stagedReady) clearPersistedStaged();
                        if (stagedReady) discardStaged();
                        hasAvailable = false;
                        nextCheck = 0;
                        publishState("idle", "Channel changed to " + channel, activeBuildId, "");
                    } else {
                        snap.autoDownload = settings.autoDownload;
                        snap.restartBehavior = settings.restartBehavior;
                        if (settings.autoDownload && hasAvailable && !staging.valid() && !stagedReady && availableFeed.found && availableFeed.verified) {
                            appendEvent(root, "distribution.update.decision",
                                "{\"update_id\":" + jsonEscape(updateId) + ",\"candidate_build_id\":" + jsonEscape(availableFeed.manifest.str("build_id")) +
                                ",\"channel\":" + jsonEscape(channel) + ",\"auto_download\":true" +
                                ",\"restart_behavior\":" + jsonEscape(settings.restartBehavior) +
                                ",\"decision\":\"auto_stage\",\"reason_code\":\"setting_enabled\"}");
                            beginStage(availableFeed, true, "auto", availableFeed.manifest.integer("channel_sequence", 0),
                                       makeCorrelationId("transfer"), updateId);
                        } else if (!stagedReady && !staging.valid()) {
                            publishState("idle", "", activeBuildId, "");
                        }
                    }
                } else if (action == "exit" || action == "restart") {
                    exitRequested = true;
                    if (proc) {
                        DWORD gamePid = GetProcessId(proc);
                        if (gamePid) requestGameClose(gamePid);
                    }
                }
            }

            // Schedule the next conditional check while the game is alive.
            if (alive && now >= nextCheck && !checkInFlight && onlineFeed && !staging.valid()) {
                startAsyncCheck("periodic");
            }
            if (wait == WAIT_OBJECT_0) break;
        }

        if (proc) { CloseHandle(proc); proc = nullptr; }
        // Consume startup check if it finished just as the game exited.
        if (checkInFlight && checkFuture.valid() &&
            checkFuture.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
            CheckOutcome o = checkFuture.get();
            handleCheckOutcome(o);
        }

        if (!ready) {
            appendEvent(root, "distribution.startup.failed",
                "{\"launch_id\":" + jsonEscape(token) +
                ",\"active_build_id\":" + jsonEscape(activeBuildId) +
                ",\"phase\":\"startup\"," +
                "\"reason_code\":" + jsonEscape(GetTickCount64() > deadline ? "startup_timeout" : "startup_exit_before_ready") + "}");
            writeTextAtomicLocal(quarantinePath, activeBuildId + "\n");
            clearFile(stateDir + "\\pending-start.json");
            if (allowAutoRollback) {
                std::string rollbackError;
                if (rollbackToPrevious(root, &rollbackError)) {
                    appendEvent(root, "distribution.install.quarantined",
                        "{\"candidate_build_id\":" + jsonEscape(activeBuildId) +
                        ",\"channel\":" + jsonEscape(channel) +
                        ",\"reason_code\":\"startup_failed\",\"one_automatic_attempt\":true}");
                    publishState("rolled_back", "New build failed startup; restored last known good build", activeBuildId, "startup_failed");
                    clearFile(stagedPath);
                    activeTag = readPointerFile(root + "\\active-version.txt");
                    activeDir = versionDir(root, activeTag);
                    readActiveBuildInfo(root, installed);
                    activeBuildId = installed.str("build_id", activeTag);
                    ctx.installedBuildId = activeBuildId;
                    ctx.installedSequence = installed.integer("installed_sequence", 0);
                    allowAutoRollback = false;
                    continue; // bounded by cycle limit
                }
                appendEvent(root, "distribution.install.rollback_failed",
                    "{\"from_build_id\":" + jsonEscape(activeBuildId) +
                    ",\"reason_code\":\"rollback_unavailable\",\"message\":" + jsonEscape(rollbackError) + "}");
            }
            publishState("failed", "Startup failed and no last known good build could be restored", activeBuildId, "startup_failed");
            return exitSession(3, checksPerformed);
        }

        // Game exited normally. A staged build requested via the safe restart
        // action is activated before the next launch/cycle; otherwise it stays
        // persisted for the next launch. Never touch a running game.
        if (exitRequested && stagedReady && stagedBuildId != dismissedId && stagedBuildId != quarantinedId) {
            publishState("activating", "Activating verified update", stagedBuildId, "");
            continue; // activatePersistedStagedIfAny at top of next cycle
        }
        if (staging.valid()) {
            StageResult result = staging.get();
            if (result.success) deleteDirectory(result.directory);
        }
        publishState("idle", stagedReady ? "Update staged for next launch" : "", activeBuildId, "");
        return exitSession(0, checksPerformed);
    }
    return exitSession(4, checksPerformed);
}

} // namespace updater_stage1
