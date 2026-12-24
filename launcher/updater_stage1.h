// Stage 1 Windows Stable/Unstable updater core for the existing launcher.
// Included by launcher/main.cpp after the launcher filesystem/HTTP/zip helpers.
#pragma once

#include <algorithm>
#include <cstdint>
#include <chrono>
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

inline void appendEvent(const std::string& root, const std::string& event, const std::string& fieldsJson) {
    std::string dir = root + "\\logs";
    CreateDirectoryA(dir.c_str(), nullptr);
    std::string line = "{\"event\":\"" + event + "\",\"utc\":\"" + std::to_string((unsigned long long)GetTickCount64()) + "\",\"fields\":" + fieldsJson + "}\n";
    HANDLE h = CreateFileA((dir + "\\distribution-events.jsonl").c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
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
    std::string feedPath;
    std::string archiveUrl;
    std::string error;
};

struct FeedTrust {
    std::string singleKeyPem;
    std::vector<std::pair<std::string, std::string>> keys;

    bool empty() const { return singleKeyPem.empty() && keys.empty(); }
};

inline bool verifyManifestWithTrust(const Json& manifest, const FeedTrust& trust, std::string* error = nullptr) {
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
    if (!any) { result.error = "no eligible build for selected channel"; return result; }
    result.found = true;
    std::string sigErr;
    if (!verifyManifestWithTrust(best, trust, &sigErr)) { result.error = sigErr; return result; }
    result.verified = true;
    result.manifest = best;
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

inline FeedResult resolveGitHubFeed(const std::string& repository, const std::string& githubApiBase, const std::string& channel, const FeedTrust& trust) {
    FeedResult result;
    if (repository.empty() || trust.empty()) { result.error = "GitHub repository/trusted key missing"; return result; }
    std::string apiBase = githubApiBase.empty() ? std::string("https://api.github.com") : githubApiBase;
    while (!apiBase.empty() && apiBase.back() == '/') apiBase.pop_back();
    std::vector<Json> releases;
    for (int page = 1; page <= 5; ++page) {
        std::string url = apiBase + "/repos/" + repository + "/releases?per_page=100&page=" + std::to_string(page);
        std::string json;
        if (!httpGETWithHeaders(url, json,
                L"User-Agent: MiMITA-Launcher/3.0\r\nAccept: application/vnd.github+json\r\n")) {
            result.error = "could not reach GitHub Releases"; return result;
        }
        Json pageReleases;
        JsonParser parser(json);
        std::string parseError;
        if (!parser.parse(pageReleases, &parseError) || !pageReleases.isArray()) { result.error = "invalid GitHub release list"; return result; }
        for (const Json& release : pageReleases.array) releases.push_back(release);
        if (pageReleases.array.size() < 100) break;
    }
    int64_t bestSeq = -1;
    Json bestManifest;
    std::string bestManifestUrl, bestArchiveUrl;
    for (const Json& release : releases) {
        if (!release.isObject()) continue;
        const Json* draft = release.get("draft");
        if (draft && draft->type == Json::Bool && draft->boolean) continue;
        const Json* pre = release.get("prerelease");
        bool prerelease = pre && pre->type == Json::Bool && pre->boolean;
        std::string tag = release.str("tag_name");
        if (channel == "stable") {
            if (prerelease || tag.rfind("v", 0) != 0) continue;
        } else {
            if (!prerelease || tag.rfind("unstable-", 0) != 0) continue;
        }
        std::string manifestUrl = releaseAssetUrl(release, "release-manifest.json");
        if (manifestUrl.empty()) continue;
        std::string manifestText;
        if (!httpGET(manifestUrl, manifestText)) continue;
        Json manifest;
        JsonParser mp(manifestText);
        std::string parseError;
        if (!mp.parse(manifest, &parseError) || !manifest.isObject()) continue;
        if (!manifestEligibleForChannel(manifest, channel)) continue;
        if (manifest.str("build_id") != tag) continue;
        if (!verifyManifestWithTrust(manifest, trust, &parseError)) continue;
        int64_t seq = manifest.integer("channel_sequence", 0);
        if (seq > bestSeq) {
            std::string archiveName = manifest.get("archive") ? manifest.get("archive")->str("asset_name") : "";
            std::string archiveUrl = releaseAssetUrl(release, archiveName);
            if (archiveUrl.empty()) continue;
            bestSeq = seq;
            bestManifest = manifest;
            bestManifestUrl = manifestUrl;
            bestArchiveUrl = archiveUrl;
        }
    }
    if (bestSeq < 0) { result.error = "no eligible signed release for selected channel"; return result; }
    result.found = true;
    result.verified = true;
    result.manifest = bestManifest;
    result.archiveUrl = bestArchiveUrl;
    result.feedPath = bestManifestUrl;
    return result;
}

inline FeedResult resolveSelectedFeed(const std::string& feedPath, const std::string& githubRepo, const std::string& githubApiBase, const std::string& channel, const FeedTrust& trust) {
    if (!feedPath.empty()) return resolveLocalFeed(feedPath, channel, trust);
    if (!githubRepo.empty()) return resolveGitHubFeed(githubRepo, githubApiBase, channel, trust);
    FeedResult result; result.error = "no release feed configured"; return result;
}

inline bool verifyStagedInventory(const std::string& stageDir, const Json& manifest, std::string* error) {
    const Json* files = manifest.get("files");
    if (!files || !files->isArray() || files->array.empty()) { if (error) *error = "manifest file inventory is empty"; return false; }
    bool hasExe = false, hasGameDll = false, hasGameManifest = false;
    for (const Json& entry : files->array) {
        std::string rel = entry.str("path");
        if (!safeRelativeArchivePath(rel)) { if (error) *error = "unsafe manifest path: " + rel; return false; }
        std::string full = stageDir + "\\" + rel;
        std::replace(full.begin(), full.end(), '/', '\\');
        if (!pathExists(full)) { if (error) *error = "staged file missing: " + rel; return false; }
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if (!GetFileAttributesExA(full.c_str(), GetFileExInfoStandard, &data)) { if (error) *error = "cannot stat staged file: " + rel; return false; }
        unsigned long long size = ((unsigned long long)data.nFileSizeHigh << 32) | data.nFileSizeLow;
        if ((long long)size != entry.integer("size", -1)) { if (error) *error = "staged file size mismatch: " + rel; return false; }
        std::string hash;
        if (!sha256File(full, hash) || hash != entry.str("sha256")) { if (error) *error = "staged file hash mismatch: " + rel; return false; }
        if (rel == "mimita.exe") hasExe = true;
        if (rel == "build/game/game.dll") hasGameDll = true;
        if (rel == "build/game/current.json") hasGameManifest = true;
    }
    if (!hasExe || !hasGameDll || !hasGameManifest) { if (error) *error = "required executable/game DLL/game manifest missing"; return false; }
    return true;
}

inline bool stageVerifiedBuild(const std::string& root, const FeedResult& feed, std::string& outStageDir, std::string& outArchivePath, std::string* error) {
    const Json& manifest = feed.manifest;
    const Json* archive = manifest.get("archive");
    if (!archive || !archive->isObject()) { if (error) *error = "manifest archive metadata missing"; return false; }
    std::string asset = archive->str("asset_name");
    std::string buildId = manifest.str("build_id");
    if (asset.empty() || buildId.empty()) { if (error) *error = "manifest build/archive name missing"; return false; }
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
        if (remoteUrl.empty()) { if (error) *error = "archive asset not found for feed"; return false; }
        if (!downloadFileTo(remoteUrl, tempArchive, 0, false)) { if (error) *error = "archive download failed"; return false; }
        archivePath = tempArchive;
    }
    if (!g_noVerify) {
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if (!GetFileAttributesExA(archivePath.c_str(), GetFileExInfoStandard, &data)) { if (error) *error = "archive missing"; return false; }
        unsigned long long size = ((unsigned long long)data.nFileSizeHigh << 32) | data.nFileSizeLow;
        if ((long long)size != archive->integer("size", -1)) { if (error) *error = "archive size mismatch"; return false; }
        std::string hash;
        if (!sha256File(archivePath, hash) || hash != archive->str("sha256")) { if (error) *error = "archive sha256 mismatch"; return false; }
    }
    std::string stageDir = root + "\\versions\\staging-" + buildId;
    deleteDirectory(stageDir);
    if (!extractZipFileWithProgress(archivePath, stageDir, false)) { deleteDirectory(stageDir); if (error) *error = "archive extraction failed"; return false; }
    if (!verifyStagedInventory(stageDir, manifest, error)) { deleteDirectory(stageDir); if (archivePath == tempArchive) DeleteFileA(tempArchive.c_str()); return false; }
    outStageDir = stageDir;
    outArchivePath = archivePath;
    if (archivePath == tempArchive) DeleteFileA(tempArchive.c_str());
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
    appendEvent(root, "distribution.install.activated", "{\"channel\":" + jsonEscape(manifest.str("channel")) + ",\"build_id\":" + jsonEscape(buildId) + ",\"previous\":" + jsonEscape(currentTag) + "}");
    return true;
}

inline bool rollbackToPrevious(const std::string& root, std::string* error) {
    std::string previous = readFile(root + "\\previous-version.txt");
    while (!previous.empty() && (previous.back() == '\n' || previous.back() == '\r')) previous.pop_back();
    if (previous.empty() || !isValidPeExecutable(versionDir(root, previous) + "\\mimita.exe")) {
        if (error) *error = "no previous verified working build"; return false;
    }
    std::string current = getActiveVersion(root);
    if (!current.empty()) {
        std::string curDir = versionDir(root, current);
        if (pathExists(curDir)) copyUserDataForward(curDir, versionDir(root, previous));
    }
    writeTextAtomicLocal(root + "\\active-version.txt", previous + "\n");
    CreateDirectoryA((root + "\\state").c_str(), nullptr);
    std::string prevInfo = readFile(versionDir(root, previous) + "\\build-info.json");
    if (!prevInfo.empty()) writeTextAtomicLocal(root + "\\state\\build-info.json", prevInfo);
    appendEvent(root, "distribution.install.rolled_back", "{\"from\":" + jsonEscape(current) + ",\"to\":" + jsonEscape(previous) + "}");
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
    int startupTimeoutMs = 15000;
};

inline bool readActiveBuildInfo(const std::string& root, Json& out) {
    if (readJsonFile(root + "\\state\\build-info.json", out)) return true;
    return readJsonFile(versionDir(root, getActiveVersion(root)) + "\\build-info.json", out);
}

inline void writeUpdateState(const std::string& root, const std::string& state, const std::string& buildId, const std::string& channel, const std::string& message) {
    std::string dir = root + "\\state";
    CreateDirectoryA(dir.c_str(), nullptr);
    writeTextAtomicLocal(dir + "\\update-state.json",
        std::string("{\"state\":") + jsonEscape(state) + ",\"build_id\":" + jsonEscape(buildId)
        + ",\"channel\":" + jsonEscape(channel) + ",\"message\":" + jsonEscape(message) + "}\n");
}

inline bool writeStartupReadyFromFile(const std::string& readyPath, const std::string& token, const std::string& buildId) {
    std::string text = std::string("{\"token\":") + jsonEscape(token) + ",\"build_id\":" + jsonEscape(buildId) + "}\n";
    writeTextAtomicLocal(readyPath, text);
    return true;
}

inline void clearFile(const std::string& path) { DeleteFileA(path.c_str()); }

inline bool isProcessAlive(HANDLE h) { return h && WaitForSingleObject(h, 0) == WAIT_TIMEOUT; }

inline int runManagedGameFlow(const ManagedOptions& options, bool allowAutoRollback) {
    const std::string& root = options.root;
    CreateDirectoryA(root.c_str(), nullptr);
    CreateDirectoryA((root + "\\state").c_str(), nullptr);
    CreateDirectoryA((root + "\\versions").c_str(), nullptr);

    // Resolve channel config/override.
    if (!g_channelOverride.empty()) writeTextAtomicLocal(root + "\\channel.txt", g_channelOverride);
    std::string channel = readFile(root + "\\channel.txt");
    while (!channel.empty() && (channel.back() == '\n' || channel.back() == '\r' || channel.back() == ' ')) channel.pop_back();
    if (channel.empty()) channel = "stable";
    if (channel != "stable" && channel != "unstable") channel = "stable";
    writeTextAtomicLocal(root + "\\channel.txt", channel + "\n");

    // If no active build, try to install the latest verified build from the feed.
    std::string activeTag = getActiveVersion(root);
    bool needInstall = activeTag.empty() || !isValidPeExecutable(versionDir(root, activeTag) + "\\mimita.exe");
    if (needInstall && (!options.feedPath.empty() || !options.githubRepo.empty()) && !options.trust.empty()) {
        FeedResult feed = resolveSelectedFeed(options.feedPath, options.githubRepo, options.githubApiBase, channel, options.trust);
        if (feed.found && feed.verified) {
            std::string stage, archive, err;
            if (stageVerifiedBuild(root, feed, stage, archive, &err) && activateStagedBuild(root, stage, feed.manifest, &err)) {
                activeTag = getActiveVersion(root);
                needInstall = false;
            } else {
                appendEvent(root, "distribution.install.failed", "{\"error\":" + jsonEscape(err) + "}");
            }
        }
    }
    if (needInstall) {
        writeUpdateState(root, "offline", "", channel, "No installed build and no verified update available offline");
        return 2;
    }

    std::string activeDir = versionDir(root, activeTag);
    std::string exePath = activeDir + "\\mimita.exe";
    if (!isValidPeExecutable(exePath)) return 2;

    // Offline / no-feed launch always uses the last verified active build.
    bool onlineFeed = !options.trust.empty() && (!options.feedPath.empty() || !options.githubRepo.empty());
    Json installed;
    readActiveBuildInfo(root, installed);
    std::string activeBuildId = installed.str("build_id", activeTag);
    Json dismissed;
    int64_t dismissedSeq = 0;
    std::string dismissedId;
    if (readJsonFile(root + "\\state\\dismissed.json", dismissed)) {
        dismissedId = dismissed.str("build_id");
        dismissedSeq = dismissed.integer("sequence", 0);
    }
    std::string quarantinedId = readFile(root + "\\state\\quarantine.txt");
    while (!quarantinedId.empty() && (quarantinedId.back() == '\n' || quarantinedId.back() == '\r')) quarantinedId.pop_back();

    // Prepare startup handshake.
    std::string stateDir = root + "\\state";
    std::string updateStatePath = stateDir + "\\update-state.json";
    std::string commandPath = stateDir + "\\update-command.json";
    std::string readyPath = stateDir + "\\startup-ready.json";
    clearFile(readyPath);
    clearFile(commandPath);
    writeUpdateState(root, "idle", activeBuildId, channel, "");

    std::string token = std::to_string(GetTickCount64()) + "-" + std::to_string(GetCurrentProcessId());
    writeTextAtomicLocal(stateDir + "\\pending-start.json",
        std::string("{\"token\":") + jsonEscape(token) + ",\"build_id\":" + jsonEscape(activeBuildId)
        + ",\"previous\":" + jsonEscape(readFile(root + "\\previous-version.txt")) + "}");

    // Child environment.
    SetEnvironmentVariableA("MIMITA_LAUNCHER_HANDOFF", "1");
    SetEnvironmentVariableA("MIMITA_PROFILE", "installed");
    SetEnvironmentVariableA("MIMITA_INSTALL_ROOT", root.c_str());
    SetEnvironmentVariableA("MIMITA_UPDATE_STATE", updateStatePath.c_str());
    SetEnvironmentVariableA("MIMITA_UPDATE_COMMAND", commandPath.c_str());
    SetEnvironmentVariableA("MIMITA_BUILD_INFO", (stateDir + "\\build-info.json").c_str());
    SetEnvironmentVariableA("MIMITA_HANDSHAKE_TOKEN", token.c_str());
    SetEnvironmentVariableA("MIMITA_STARTUP_READY", readyPath.c_str());

    std::string stagedBuildId, stagedStageDir;
    bool stagedReady = false;
    bool exitRequested = false;
    Json stagedManifest;
    struct StageResult {
        bool success = false;
        std::string directory, archive, error;
    };
    std::future<StageResult> staging;
    std::string stagingBuildId;
    Json stagingManifest;
    auto beginStage = [&](const FeedResult& feed) {
        if (staging.valid() || stagedReady) return;
        stagingBuildId = feed.manifest.str("build_id");
        stagingManifest = feed.manifest;
        std::string status = "Downloading and verifying update";
        const Json* notes = feed.manifest.get("notes");
        if (notes && notes->isArray() && !notes->array.empty() &&
            notes->array.front().type == Json::String) {
            status += ": " + notes->array.front().string;
        }
        writeUpdateState(root, "staging", stagingBuildId, channel, status);
        appendEvent(root, "distribution.update.accepted", "{\"build_id\":" + jsonEscape(stagingBuildId) + ",\"automatic\":true}");
        staging = std::async(std::launch::async, [root, feed]() {
            StageResult result;
            try {
                result.success = stageVerifiedBuild(root, feed, result.directory, result.archive, &result.error);
            } catch (const std::exception& error) {
                result.error = error.what();
            }
            return result;
        });
    };

    auto launchChild = [&](std::string& outToken) -> HANDLE {
        clearFile(readyPath);
        clearFile(commandPath);
        outToken = std::to_string(GetTickCount64()) + "-" + std::to_string(GetCurrentProcessId());
        SetEnvironmentVariableA("MIMITA_HANDSHAKE_TOKEN", outToken.c_str());
        writeTextAtomicLocal(stateDir + "\\pending-start.json",
            std::string("{\"token\":") + jsonEscape(outToken) + ",\"build_id\":" + jsonEscape(activeBuildId) + "}");
        STARTUPINFOA si{}; si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        std::string cli = "\"" + exePath + "\"";
        if (const char* testGame = std::getenv("MIMITA_UPDATER_TEST_GAME")) {
            if (testGame && *testGame) cli = testGame;
        }
        if (!CreateProcessA(nullptr, &cli[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, activeDir.c_str(), &si, &pi)) return nullptr;
        CloseHandle(pi.hThread);
        return pi.hProcess;
    };

    bool ready = false;
    std::string childToken;
    HANDLE proc = launchChild(childToken);
    if (!proc) {
        writeUpdateState(root, "failed", activeBuildId, channel, "Could not start installed game");
        return 2;
    }
    ULONGLONG deadline = GetTickCount64() + (ULONGLONG)std::max(1000, options.startupTimeoutMs);
    ULONGLONG nextCheck = 0;
    // Check once after startup, then at most once per 15 minutes with per-process jitter.
    const ULONGLONG checkInterval = 15ULL * 60 * 1000 + GetCurrentProcessId() % 60000;
    while (proc) {
        DWORD wait = WaitForSingleObject(proc, 100);
        bool alive = (wait == WAIT_TIMEOUT);
        if (!ready) {
            Json readyDoc;
            if (readJsonFile(readyPath, readyDoc) && readyDoc.str("token") == childToken && readyDoc.str("build_id") == activeBuildId) {
                ready = true;
                writeTextAtomicLocal(root + "\\last-good-version.txt", activeTag + "\n");
                clearFile(stateDir + "\\pending-start.json");
                appendEvent(root, "distribution.startup.ready", "{\"build_id\":" + jsonEscape(activeBuildId) + "}");
            } else if (!alive) {
                // Exited or crashed before the handshake.
                break;
            } else if (GetTickCount64() > deadline) {
                TerminateProcess(proc, 1);
                WaitForSingleObject(proc, 3000);
                break;
            }
        }
        if (ready) {
            ULONGLONG now = GetTickCount64();
            if (staging.valid() && staging.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
                StageResult result = staging.get();
                if (stagingBuildId == dismissedId) {
                    if (result.success) deleteDirectory(result.directory);
                } else if (result.success) {
                    stagedBuildId = stagingBuildId;
                    stagedStageDir = result.directory;
                    stagedManifest = stagingManifest;
                    stagedReady = true;
                    writeUpdateState(root, "staged", stagedBuildId, channel, "Update staged; will restart when safe");
                    appendEvent(root, "distribution.install.staged", "{\"build_id\":" + jsonEscape(stagedBuildId) + "}");
                } else {
                    writeUpdateState(root, "failed", stagingBuildId, channel, result.error);
                    appendEvent(root, "distribution.install.failed", "{\"build_id\":" + jsonEscape(stagingBuildId) + ",\"error\":" + jsonEscape(result.error) + "}");
                }
            }
            // Poll update command file on every tick so a game that exits right
            // after writing accept/exit/dismiss is not missed.
            Json cmd;
                if (readJsonFile(commandPath, cmd)) {
                    std::string action = cmd.str("action");
                    std::string buildId = cmd.str("build_id");
                    clearFile(commandPath);
                    if (action == "dismiss" && !buildId.empty()) {
                        int64_t seq = 0;
                        Json latest;
                        if (onlineFeed) {
                            FeedResult feed = resolveSelectedFeed(options.feedPath, options.githubRepo, options.githubApiBase, channel, options.trust);
                            if (feed.found && feed.verified) {
                                seq = feed.manifest.integer("channel_sequence", 0);
                                latest = feed.manifest;
                            }
                        }
                        writeTextAtomicLocal(stateDir + "\\dismissed.json",
                            std::string("{\"build_id\":") + jsonEscape(buildId) + ",\"sequence\":" + std::to_string(seq) + "}");
                        dismissedId = buildId; dismissedSeq = seq;
                        writeUpdateState(root, "idle", activeBuildId, channel, "Update dismissed for this build");
                        appendEvent(root, "distribution.update.dismissed", "{\"build_id\":" + jsonEscape(buildId) + "}");
                    } else if (action == "accept" && !buildId.empty()) {
                        if (onlineFeed && !staging.valid() && !stagedReady) {
                            FeedResult feed = resolveSelectedFeed(options.feedPath, options.githubRepo, options.githubApiBase, channel, options.trust);
                            if (feed.found && feed.verified && feed.manifest.str("build_id") == buildId) {
                                beginStage(feed);
                            } else {
                                writeUpdateState(root, "failed", buildId, channel, "Verified update is no longer available");
                            }
                        }
                    } else if (action == "exit") {
                        exitRequested = true;
                        if (proc) {
                            DWORD gamePid = GetProcessId(proc);
                            if (gamePid) requestGameClose(gamePid);
                        }
                    }
                }
            if (alive && now >= nextCheck && !staging.valid() && !stagedReady) {
                nextCheck = now + checkInterval;
                if (onlineFeed) {
                    FeedResult feed = resolveSelectedFeed(options.feedPath, options.githubRepo, options.githubApiBase, channel, options.trust);
                    if (feed.found && feed.verified) {
                        int64_t latestSeq = feed.manifest.integer("channel_sequence", 0);
                        int64_t installedSeq = installed.integer("installed_sequence", 0);
                        std::string latestId = feed.manifest.str("build_id");
                        bool newer = latestSeq > installedSeq && latestId != activeBuildId;
                        if (newer && !(latestId == dismissedId) && !(latestId == quarantinedId)) {
                            beginStage(feed);
                        }
                        // Keep build-info latest_sequence available for main menu behind-count.
                        Json currentInfo;
                        if (readActiveBuildInfo(root, currentInfo)) {
                            writeTextAtomicLocal(stateDir + "\\build-info.json",
                                std::string("{\"channel\":") + jsonEscape(currentInfo.str("channel"))
                                + ",\"build_id\":" + jsonEscape(currentInfo.str("build_id"))
                                + ",\"build_time\":" + jsonEscape(currentInfo.str("build_time"))
                                + ",\"commit\":" + jsonEscape(currentInfo.str("commit"))
                                + ",\"publisher\":" + jsonEscape(currentInfo.str("publisher"))
                                + ",\"installed_sequence\":" + std::to_string(currentInfo.integer("installed_sequence", 0))
                                + ",\"latest_sequence\":" + std::to_string(latestSeq)
                                + ",\"latest_build_id\":" + jsonEscape(latestId)
                                + ",\"notes\":" + notesJson(&currentInfo) + "}");
                        }
                    }
                }
            }
        }
        if (wait == WAIT_OBJECT_0) break;
    }

    if (proc) { CloseHandle(proc); proc = nullptr; }

    // Startup failed before handshake: bounded automatic rollback.
    if (!ready) {
        std::string previous;
        if (allowAutoRollback) {
            std::string f = root + "\\previous-version.txt";
            previous = readFile(f);
            while (!previous.empty() && (previous.back() == '\n' || previous.back() == '\r')) previous.pop_back();
        }
        appendEvent(root, "distribution.startup.failed", "{\"build_id\":" + jsonEscape(activeBuildId) + "}");
        writeTextAtomicLocal(stateDir + "\\quarantine.txt", activeBuildId + "\n");
        clearFile(stateDir + "\\pending-start.json");
        if (!previous.empty() && isValidPeExecutable(versionDir(root, previous) + "\\mimita.exe")) {
            std::string err;
            if (rollbackToPrevious(root, &err)) {
                writeUpdateState(root, "rolled_back", activeBuildId, channel, "New build failed startup; restored previous build");
                ManagedOptions next = options;
                return runManagedGameFlow(next, false); // bounded: one automatic rollback per launch
            }
        }
        writeUpdateState(root, "failed", activeBuildId, channel, "Startup failed and no previous build could be restored");
        return 3;
    }

    // A running game is never replaced. Discard unfinished staging on ordinary exit.
    if (staging.valid()) {
        StageResult result = staging.get();
        if (result.success) deleteDirectory(result.directory);
    }
    // Use the already verified manifest so an offline restart can still activate.
    if (stagedReady && exitRequested && stagedBuildId != dismissedId) {
        if (stagedManifest.str("build_id") == stagedBuildId) {
            std::string err;
            if (activateStagedBuild(root, stagedStageDir, stagedManifest, &err)) {
                writeUpdateState(root, "activated", stagedBuildId, channel, "Activated verified update");
                return runManagedGameFlow(options, true);
            }
            deleteDirectory(stagedStageDir);
            writeUpdateState(root, "failed", stagedBuildId, channel, err);
        }
    }

    // Ordinary exit after a successful session.
    writeUpdateState(root, "idle", activeBuildId, channel, "");
    return 0;
}

} // namespace updater_stage1
