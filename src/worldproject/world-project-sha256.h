// 2026-11-05
/* purpose
* Provide one portable SHA-256 implementation for world-project content
* identity and integrity checks.
* This file DOES NOT own project storage, networking, or signing.
*/
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace MimitaWorldProject {

std::string sha256Hex(const void* data, size_t bytes);
std::string sha256Hex(const std::string& bytes);
std::string sha256File(const std::string& path, std::string* error = nullptr);

// Incremental byte-stream hashing for append-only capture/readback so a long
// recording is hashed without holding the whole file in memory.
class Sha256Stream {
public:
    Sha256Stream();
    void update(const void* data, size_t bytes);
    void update(const std::string& bytes) { update(bytes.data(), bytes.size()); }
    std::string finalHex();
private:
    void transformBlock(const uint8_t* block);
    uint32_t mState[8];
    uint8_t mBuffer[64];
    size_t mBufferSize = 0;
    uint64_t mTotalBytes = 0;
    bool mFinalized = false;
};

// Focused NIST test-vector check for the shared hash owner.
bool sha256SelfTest(std::string& report);

} // namespace MimitaWorldProject
