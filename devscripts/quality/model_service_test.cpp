// Verifies the Luau-facing model/session/job service: shared model load,
// independent sessions, non-blocking poll, run_for_test and error handling.
#include "ai/model-service.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

#include "whiskers_inference_fixtures.inc"

int main()
{
    int failures = 0;
    ModelService& service = ModelService::instance();
    std::string err;
    const nlohmann::json m1 = service.loadModel("whiskers_v5", &err);
    if (m1.is_null()) {
        std::printf("FAIL loadModel: %s\n", err.c_str());
        return 1;
    }
    const uint64_t model = m1.value("model", uint64_t(0));
    const nlohmann::json m2 = service.loadModel("whiskers_v5", &err);
    if (model == 0 || m2.is_null() || m2.value("model", uint64_t(0)) != model ||
        !m2.value("cached", false)) {
        std::printf("FAIL shared model cache\n");
        ++failures;
    }
    if (m1.value("attribution", std::string()) !=
            "Whiskers V5, adventure-gpt/whiskers-v5-bot, MIT" ||
        m1.value("license", std::string()) != "MIT") {
        std::printf("FAIL model attribution/license\n");
        ++failures;
    }
    if (!service.loadModel("../bad", &err).is_null() ||
        !service.loadModel("missing_model", &err).is_null()) {
        std::printf("FAIL invalid manifest id accepted\n");
        ++failures;
    }

    const nlohmann::json s1 = service.createSession(model, nlohmann::json::array({"batch", 462}), &err);
    const nlohmann::json s2 = service.createSession(model, nlohmann::json::array({462}), &err);
    if (s1.is_null() || s2.is_null()) {
        std::printf("FAIL createSession: %s\n", err.c_str());
        return 1;
    }
    const uint64_t session1 = s1.value("session", uint64_t(0));
    const uint64_t session2 = s2.value("session", uint64_t(0));
    if (session1 == 0 || session2 == 0 || session1 == session2 ||
        s1.value("batch", 0) != 1 || s1.value("input_dim", 0) != 462 ||
        s1.value("output_dim", 0) != 90) {
        std::printf("FAIL session metadata/independence\n");
        ++failures;
    }
    if (!service.createSession(999999, nullptr, &err).is_null() ||
        !service.createSession(model, nlohmann::json::array({1, 461}), &err).is_null()) {
        std::printf("FAIL invalid session request accepted\n");
        ++failures;
    }

    // Synchronous test path matches the committed fixture.
    const WhiskersInferenceFixture& f0 = kWhiskersInferenceFixtures[1];
    std::vector<float> tensor(f0.observation, f0.observation + f0.batch * 462);
    const nlohmann::json run = service.runForTest(session1, tensor, 10, &err);
    if (run.is_null() || !run.contains("tensor") || run["tensor"].size() != 270) {
        std::printf("FAIL runForTest: %s\n", err.c_str());
        ++failures;
    } else {
        int bad = 0;
        for (int b = 0; b < f0.batch; ++b) {
            int best = 0;
            double bestVal = -1e30;
            for (int i = 0; i < 90; ++i) {
                const double v = run["tensor"][b * 90 + i].get<double>();
                if (v > bestVal) { bestVal = v; best = i; }
                const double ref = f0.referenceLogits[b * 90 + i];
                if (std::fabs(v - ref) > 1e-5 + 1e-4 * std::fabs(ref))
                    ++bad;
            }
            if (best != f0.referenceActions[b]) {
                std::printf("FAIL runForTest batch %d action ref=%d got=%d\n",
                            b, f0.referenceActions[b], best);
                ++failures;
            }
        }
        if (bad != 0) {
            std::printf("FAIL runForTest %d logits outside tolerance\n", bad);
            ++failures;
        } else {
            std::printf("PASS runForTest parity batch=%d\n", f0.batch);
        }
    }

    // Asynchronous path: infer returns immediately with a job; poll reaches ready.
    const nlohmann::json jobInfo = service.infer(session2, tensor, 42, &err);
    if (jobInfo.is_null() || jobInfo.value("status", std::string()) != "pending") {
        std::printf("FAIL infer enqueue: %s\n", err.c_str());
        ++failures;
    } else {
        const uint64_t job = jobInfo.value("job", uint64_t(0));
        nlohmann::json status = service.poll(job);
        for (int i = 0; i < 200 && status.value("status", std::string()) == "pending"; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            status = service.poll(job);
        }
        if (status.value("status", std::string()) != "ready" ||
            status.value("observation_tick", 0) != 42 ||
            status.value("batch", 0) != f0.batch ||
            !status.contains("tensor") ||
            status["tensor"].size() != static_cast<size_t>(f0.batch) * 90) {
            std::printf("FAIL async inference result\n");
            ++failures;
        } else {
            int bad = 0;
            for (int i = 0; i < 90; ++i) {
                const double v = status["tensor"][i].get<double>();
                const double ref = f0.referenceLogits[i];
                if (std::fabs(v - ref) > 1e-5 + 1e-4 * std::fabs(ref))
                    ++bad;
            }
            if (bad != 0) {
                std::printf("FAIL async logits outside tolerance\n");
                ++failures;
            } else {
                std::printf("PASS async inference parity tick=42\n");
            }
        }
        // Result is consumed once; a second poll reports pending/unknown.
        const nlohmann::json again = service.poll(job);
        if (again.value("status", std::string()) != "pending") {
            std::printf("FAIL poll result not consumed\n");
            ++failures;
        }
    }

    // Invalid tensors and handles.
    if (!service.infer(session1, {}, 1, &err).is_null()) {
        std::printf("FAIL empty tensor accepted\n");
        ++failures;
    }
    std::vector<float> badTensor(462, 0.0f);
    badTensor[0] = std::nanf("");
    const nlohmann::json badJob = service.infer(session1, badTensor, 1, &err);
    if (!badJob.is_null()) {
        const uint64_t job = badJob.value("job", uint64_t(0));
        nlohmann::json status = service.poll(job);
        for (int i = 0; i < 200 && status.value("status", std::string()) == "pending"; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            status = service.poll(job);
        }
        if (status.value("status", std::string()) != "failed" ||
            status.value("error", std::string()).empty()) {
            std::printf("FAIL NaN tensor job did not fail cleanly\n");
            ++failures;
        }
    }
    if (!service.runForTest(999999, tensor, 1, &err).is_null() ||
        !service.infer(999999, tensor, 1, &err).is_null()) {
        std::printf("FAIL unknown session accepted\n");
        ++failures;
    }
    if (!service.destroySession(session1) || service.destroySession(session1) ||
        !service.destroySession(session2)) {
        std::printf("FAIL session destroy semantics\n");
        ++failures;
    }
    service.shutdown();
    std::printf("summary: failures=%d\n", failures);
    return failures == 0 ? 0 : 1;
}
