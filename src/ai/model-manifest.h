// Model manifest loading, identity hashing and path resolution.
// Shared by the native inference runtime and later Luau bindings.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct ModelManifest {
    std::string id;
    std::string displayName;
    std::string version;
    std::string attribution;
    std::string licenseSpdx;
    std::string licenseFile;
    std::string sourceRepository;
    std::string sourceCommit;
    std::string weightsSha256;
    std::string modelFile;
    std::string modelSha256;
    std::string runtime;
    std::string runtimeVersion;
    std::string inputName;
    std::string outputName;
    std::string inputDtype;
    std::string outputDtype;
    std::vector<int64_t> inputShape;  // -1 for dynamic batch
    std::vector<int64_t> outputShape; // -1 for dynamic batch
    std::vector<int> declaredTeamSizes;
    int decisionIntervalTicks = 0;
    int intraOpThreads = 1;
};

bool loadModelManifest(const std::string& path, ModelManifest& out, std::string* error);
std::string resolveModelFile(const std::string& manifestPath, const std::string& modelFile);
bool readFileBytes(const std::string& path, std::vector<uint8_t>& out, std::string* error);
std::string sha256Hex(const void* data, std::size_t size);
std::string sha256BytesHex(const std::vector<uint8_t>& bytes);
std::string sha256FileHex(const std::string& path, std::string* error);
