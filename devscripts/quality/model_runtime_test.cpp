// Verifies the native ONNX Runtime service against committed Whiskers fixtures.
#include "ai/model-runtime.h"
#include "ai/model-manifest.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "whiskers_inference_fixtures.inc"

static std::string repoRoot()
{
    const char* env = std::getenv("MIMITA_REPO_ROOT");
    return env ? env : ".";
}

static bool writeText(const std::filesystem::path& path, const std::string& text)
{
    std::ofstream out(path, std::ios::binary);
    if (!out)
        return false;
    out << text;
    return static_cast<bool>(out);
}

int main()
{
    const std::filesystem::path root(repoRoot());
    const std::string dll = (root / "build/deps/onnxruntime/1.24.3/onnxruntime.dll").string();
    const std::string manifestPath = (root / "config/models/whiskers_v5.json").string();
    const std::string modelPath =
        (root / "models/whiskers_v5/c301ec471a6b94c0f61d4256e334f5baef6ecd0d/model.onnx").string();
    int failures = 0;

    // Manifest parsing and license/identity metadata.
    {
        ModelManifest m;
        std::string err;
        if (!loadModelManifest(manifestPath, m, &err)) {
            std::printf("FAIL manifest load: %s\n", err.c_str());
            return 1;
        }
        if (m.id != "whiskers_v5" || m.version != "c301ec471a6b94c0f61d4256e334f5baef6ecd0d" ||
            m.licenseSpdx != "MIT" || m.attribution != "Whiskers V5, adventure-gpt/whiskers-v5-bot, MIT" ||
            m.inputShape.size() != 2 || m.inputShape[1] != 462 ||
            m.outputShape.size() != 2 || m.outputShape[1] != 90 ||
            m.declaredTeamSizes != std::vector<int>({1, 2, 3}) ||
            m.decisionIntervalTicks != 8 || m.inputName != "observation" ||
            m.outputName != "logits") {
            std::printf("FAIL manifest identity fields: id=%s version=%s spdx=%s attr=%s inShape=%zu/%lld outShape=%zu/%lld teams=%zu decision=%d in=%s out=%s\n",
                        m.id.c_str(), m.version.c_str(), m.licenseSpdx.c_str(),
                        m.attribution.c_str(), m.inputShape.size(),
                        m.inputShape.size() > 1 ? (long long)m.inputShape[1] : -1LL,
                        m.outputShape.size(),
                        m.outputShape.size() > 1 ? (long long)m.outputShape[1] : -1LL,
                        m.declaredTeamSizes.size(), m.decisionIntervalTicks,
                        m.inputName.c_str(), m.outputName.c_str());
            ++failures;
        }
        std::string hashErr;
        const std::string hash = sha256FileHex(modelPath, &hashErr);
        if (hash != "02eed719e26a122e4fff6e6149690b350869812ac3eed92d9a8087d9601ddf0d") {
            std::printf("FAIL model sha256 (%s) %s\n", hash.c_str(), hashErr.c_str());
            ++failures;
        }
    }

    ModelRuntime& rt = ModelRuntime::shared();
    if (rt.initialize(dll + ".missing", nullptr)) {
        std::printf("FAIL missing runtime dll accepted\n");
        ++failures;
    }
    std::string err;
    if (!rt.initialize(dll, &err)) {
        std::printf("FAIL runtime init: %s\n", err.c_str());
        return 1;
    }

    // Invalid model handling.
    const std::filesystem::path temp = std::filesystem::temp_directory_path();
    auto badManifest = [&](const std::string& name, const std::string& json) {
        const auto p = temp / ("mimita-model-test-" + name + ".json");
        writeText(p, json);
        return p.string();
    };
    const std::string modelAbs = std::filesystem::absolute(root / "models/whiskers_v5/c301ec471a6b94c0f61d4256e334f5baef6ecd0d/model.onnx").generic_string();
    {
        const std::string badHash = badManifest("badhash",
            "{\"id\":\"bad\",\"version\":\"1\",\"model\":{\"file\":\"" + modelAbs +
            "\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
            "\"runtime\":\"onnxruntime_cpu\",\"input_name\":\"observation\",\"output_name\":\"logits\","
            "\"input_shape\":[\"batch\",462],\"output_shape\":[\"batch\",90]},"
            "\"license\":{\"spdx\":\"MIT\"},\"declared_team_sizes\":[1],\"inference\":{\"decision_interval_rlbot_ticks\":8}}");
        std::string e;
        if (rt.loadModel(badHash, &e) != 0 || e.find("sha256 mismatch") == std::string::npos) {
            std::printf("FAIL hash-mismatch model not rejected: %s\n", e.c_str());
            ++failures;
        }
        const std::string missing = badManifest("missing",
            "{\"id\":\"bad\",\"version\":\"1\",\"model\":{\"file\":\"nope/model.onnx\","
            "\"sha256\":\"02eed719e26a122e4fff6e6149690b350869812ac3eed92d9a8087d9601ddf0d\","
            "\"runtime\":\"onnxruntime_cpu\",\"input_name\":\"observation\",\"output_name\":\"logits\","
            "\"input_shape\":[\"batch\",462],\"output_shape\":[\"batch\",90]},"
            "\"license\":{\"spdx\":\"MIT\"},\"declared_team_sizes\":[1],\"inference\":{\"decision_interval_rlbot_ticks\":8}}");
        if (rt.loadModel(missing, &e) != 0 || e.find("not found") == std::string::npos) {
            std::printf("FAIL missing-model manifest not rejected: %s\n", e.c_str());
            ++failures;
        }
        const std::string malformed = badManifest("malformed", "{not valid json");
        if (rt.loadModel(malformed, &e) != 0) {
            std::printf("FAIL malformed manifest not rejected\n");
            ++failures;
        }
        if (rt.loadModel(manifestPath + ".missing", &e) != 0) {
            std::printf("FAIL missing manifest not rejected\n");
            ++failures;
        }
    }

    // Load once, share weights across sessions/handles.
    const uint64_t h1 = rt.loadModel(manifestPath, &err);
    const uint64_t h2 = rt.loadModel(manifestPath, &err);
    if (h1 == 0 || h1 != h2 || rt.loadedModelCount() != 1) {
        std::printf("FAIL shared model load: h1=%llu h2=%llu count=%d err=%s\n",
                    (unsigned long long)h1, (unsigned long long)h2, rt.loadedModelCount(),
                    err.c_str());
        return 1;
    }
    const ModelManifest* m = rt.modelManifest(h1);
    if (!m || m->declaredTeamSizes != std::vector<int>({1, 2, 3})) {
        std::printf("FAIL model manifest lookup\n");
        ++failures;
    }

    // Parity against committed PyTorch reference fixtures for all three cases.
    double worstAbs = 0.0;
    double worstRel = 0.0;
    for (int c = 0; c < kWhiskersInferenceFixtureCount; ++c) {
        const WhiskersInferenceFixture& f = kWhiskersInferenceFixtures[c];
        std::vector<float> logits;
        std::string e;
        const bool ok = rt.infer(h1, f.observation, f.batch, &logits, &e);
        if (!ok) {
            std::printf("FAIL %s infer: %s\n", f.name, e.c_str());
            ++failures;
            continue;
        }
        if (logits.size() != static_cast<size_t>(f.batch) * 90) {
            std::printf("FAIL %s output size %zu\n", f.name, logits.size());
            ++failures;
            continue;
        }
        int mismatches = 0;
        double caseAbs = 0.0;
        for (int b = 0; b < f.batch; ++b) {
            const float* row = logits.data() + b * 90;
            int best = 0;
            for (int i = 0; i < 90; ++i) {
                if (row[i] > row[best])
                    best = i;
                const double ref = f.referenceLogits[b * 90 + i];
                const double absErr = std::fabs(ref - static_cast<double>(row[i]));
                const double relErr = absErr / std::max(std::fabs(ref), 1e-6);
                caseAbs = std::max(caseAbs, absErr);
                worstAbs = std::max(worstAbs, absErr);
                worstRel = std::max(worstRel, relErr);
                if (absErr > 1e-5 + 1e-4 * std::fabs(ref)) {
                    if (mismatches < 3)
                        std::printf("  %s[%d,%d] ref=%.9g got=%.9g abs=%.3g\n",
                                    f.name, b, i, ref, row[i], absErr);
                    ++mismatches;
                }
            }
            if (best != f.referenceActions[b]) {
                std::printf("FAIL %s batch %d action ref=%d got=%d\n",
                            f.name, b, f.referenceActions[b], best);
                ++failures;
            }
        }
        if (mismatches != 0) {
            std::printf("FAIL %s: %d logits outside tolerance\n", f.name, mismatches);
            ++failures;
        } else {
            std::printf("PASS %s: batch=%d max_abs=%.3g actions=%d/%d\n",
                        f.name, f.batch, caseAbs, f.batch, f.batch);
        }
    }

    // Invalid inference requests must fail safely without touching the session.
    {
        float badInput[462] = {};
        badInput[5] = std::nanf("");
        std::vector<float> out;
        std::string e;
        if (rt.infer(h1, badInput, 1, &out, &e)) {
            std::printf("FAIL NaN input accepted\n");
            ++failures;
        }
        if (rt.infer(h1, kWhiskersInferenceFixtures[0].observation, 0, &out, &e)) {
            std::printf("FAIL zero batch accepted\n");
            ++failures;
        }
        if (rt.infer(h1, nullptr, 1, &out, &e)) {
            std::printf("FAIL null observation accepted\n");
            ++failures;
        }
        if (rt.infer(99999, kWhiskersInferenceFixtures[0].observation, 1, &out, &e)) {
            std::printf("FAIL unknown handle accepted\n");
            ++failures;
        }
        if (rt.infer(h1, kWhiskersInferenceFixtures[0].observation, 1, nullptr, &e)) {
            std::printf("FAIL null logits pointer accepted\n");
            ++failures;
        }
        ModelInferenceResult r = rt.inferResult(h1, badInput, 1);
        if (r.ok || r.error.empty() || !r.logits.empty()) {
            std::printf("FAIL inferResult failure shape\n");
            ++failures;
        }
    }

    // Unload invalidates the handle; reload creates a fresh working session.
    if (!rt.unloadModel(h1) || rt.hasModel(h1) || rt.unloadModel(h1)) {
        std::printf("FAIL unload semantics\n");
        ++failures;
    }
    const uint64_t h3 = rt.loadModel(manifestPath, &err);
    if (h3 == 0 || h3 == h1 || rt.loadedModelCount() != 1) {
        std::printf("FAIL reload after unload: %llu err=%s\n", (unsigned long long)h3,
                    err.c_str());
        ++failures;
    } else {
        std::vector<float> out;
        std::string e;
        if (!rt.infer(h3, kWhiskersInferenceFixtures[0].observation, 1, &out, &e)) {
            std::printf("FAIL infer after reload: %s\n", e.c_str());
            ++failures;
        }
    }
    rt.shutdown();
    if (rt.isInitialized() || rt.loadedModelCount() != 0) {
        std::printf("FAIL shutdown cleanup\n");
        ++failures;
    }

    std::printf("summary: failures=%d worst_abs=%.3g worst_rel=%.3g\n", failures, worstAbs,
                worstRel);
    return failures == 0 ? 0 : 1;
}
