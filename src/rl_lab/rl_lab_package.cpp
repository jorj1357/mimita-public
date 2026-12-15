// R-RL-LAB-01/05/06/07/20: parse Newton's authentic recording package and
// compare production solver views against its expected truth ticks.

#include "rl_lab/rl_lab_package.h"

#include "worldproject/world-project-sha256.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <utility>

namespace rl_lab {
namespace {

bool readFile(const std::filesystem::path& path, std::string* out,
              std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open " + path.string();
        return false;
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    *out = buffer.str();
    return true;
}

bool verifyFileHash(const std::filesystem::path& path,
                    const std::string& expected, std::string* error) {
    std::string hashError;
    const std::string actual =
        MimitaWorldProject::sha256File(path.string(), &hashError);
    if (actual.empty()) {
        if (error) *error = "sha256 failed for " + path.string() + ": " + hashError;
        return false;
    }
    if (actual != expected) {
        if (error) {
            *error = "sha256 mismatch for " + path.filename().string() +
                     ": manifest=" + expected + " actual=" + actual;
        }
        return false;
    }
    return true;
}

Vec3 readVec3(const nlohmann::json& value) {
    Vec3 out;
    if (value.is_array() && value.size() >= 3) {
        out.x = value[0].get<double>();
        out.y = value[1].get<double>();
        out.z = value[2].get<double>();
    }
    return out;
}

std::array<double, 4> readQuat(const nlohmann::json& value) {
    std::array<double, 4> out{{0.0, 0.0, 0.0, 1.0}};
    if (value.is_array() && value.size() >= 4) {
        out[0] = value[0].get<double>();
        out[1] = value[1].get<double>();
        out[2] = value[2].get<double>();
        out[3] = value[3].get<double>();
    }
    return out;
}

bool parseControls(const std::string& jsonl, RecordingPackage* out,
                   std::string* error) {
    std::istringstream lines(jsonl);
    std::string line;
    uint64_t expectedTick = 0;
    while (std::getline(lines, line)) {
        if (line.empty() || line == "\r") continue;
        nlohmann::json row = nlohmann::json::parse(line);
        if (!row.contains("cars")) continue; // header
        const uint64_t tick = row.value("tick", uint64_t{0});
        if (tick != expectedTick) {
            if (error) *error = "controls tick gap at " + std::to_string(tick);
            return false;
        }
        TickInputs inputs;
        const nlohmann::json& cars = row["cars"];
        for (size_t i = 0; i < kPlayerCount && i < cars.size(); ++i) {
            const nlohmann::json& c = cars[i];
            if (!c.value("drv", true)) {
                if (error) {
                    *error = "segment uses drv=false at tick " +
                             std::to_string(tick) +
                             "; production controls cannot disable a driver yet";
                }
                return false;
            }
            PlayerControls& p = inputs.players[i];
            p.throttle = c.value("throttle", 0.0f);
            p.steer = c.value("steer", 0.0f);
            p.pitch = c.value("pitch", 0.0f);
            p.yaw = c.value("yaw", 0.0f);
            p.roll = c.value("roll", 0.0f);
            p.jump = c.value("jump", false);
            p.boost = c.value("boost", false);
            p.handbrake = c.value("handbrake", false);
        }
        out->controls.push_back(inputs);
        ++expectedTick;
    }
    if (out->controls.size() != out->ticks) {
        if (error) {
            *error = "controls row count " + std::to_string(out->controls.size()) +
                     " != ticks " + std::to_string(out->ticks);
        }
        return false;
    }
    return true;
}

bool parseTruth(const std::string& jsonl, RecordingPackage* out,
                std::string* error) {
    std::istringstream lines(jsonl);
    std::string line;
    uint64_t expectedTick = 0;
    while (std::getline(lines, line)) {
        if (line.empty() || line == "\r") continue;
        nlohmann::json row = nlohmann::json::parse(line);
        if (!row.contains("cars")) continue; // header
        const uint64_t tick = row.value("tick", uint64_t{0});
        if (tick != expectedTick) {
            if (error) *error = "truth tick gap at " + std::to_string(tick);
            return false;
        }
        ExpectedState state;
        state.tick = tick;
        state.frame = row.value("frame", uint64_t{0});
        for (const nlohmann::json& c : row["cars"]) {
            ExpectedCarState car;
            car.position = readVec3(c["position"]);
            car.orientation_xyzw = readQuat(c["orientation"]);
            car.velocity = readVec3(c["velocity"]);
            car.angular_velocity = readVec3(c["angular_velocity"]);
            car.on_ground = c.value("on_ground", false);
            car.world_contact = c.value("world_contact", false);
            car.boost = c.value("boost", 0.0);
            car.dodge_available = c.value("dodge_available", false);
            if (c.contains("wheel_contact") && c["wheel_contact"].is_array()) {
                for (size_t w = 0; w < 4 && w < c["wheel_contact"].size(); ++w)
                    car.wheel_contact[w] = c["wheel_contact"][w].get<bool>();
            }
            state.cars.push_back(car);
        }
        const nlohmann::json& b = row["ball"];
        state.ball_position = readVec3(b["position"]);
        state.ball_orientation_xyzw = readQuat(b["orientation"]);
        state.ball_velocity = readVec3(b["velocity"]);
        state.ball_angular_velocity = readVec3(b["angular_velocity"]);
        out->truth.push_back(std::move(state));
        ++expectedTick;
    }
    if (out->truth.size() != out->ticks + 1) {
        if (error) {
            *error = "truth row count " + std::to_string(out->truth.size()) +
                     " != ticks+1 " + std::to_string(out->ticks + 1);
        }
        return false;
    }
    return true;
}

uint64_t orderedFloatBits(uint32_t bits) {
    return (bits & 0x80000000u) ? (0x80000000ull - bits)
                                : (0x80000000ull | bits);
}

uint64_t ulpDistance(uint32_t a, uint32_t b) {
    const uint64_t oa = orderedFloatBits(a);
    const uint64_t ob = orderedFloatBits(b);
    return oa > ob ? oa - ob : ob - oa;
}

void compareField(const std::string& entity, const std::string& field,
                  double expected, double actual,
                  std::vector<FieldDivergence>* out) {
    const float ef = static_cast<float>(expected);
    const float af = static_cast<float>(actual);
    uint32_t eb = 0, ab = 0;
    std::memcpy(&eb, &ef, sizeof(eb));
    std::memcpy(&ab, &af, sizeof(ab));
    if (eb == ab) return;
    FieldDivergence d;
    d.entity = entity;
    d.field = field;
    d.expected_bits = eb;
    d.actual_bits = ab;
    d.expected = static_cast<double>(ef);
    d.actual = static_cast<double>(af);
    d.absolute_error = std::fabs(d.actual - d.expected);
    d.ulp_error = ulpDistance(eb, ab);
    d.tier = d.ulp_error <= 1 ? ComparisonTier::Within1Ulp
                              : ComparisonTier::Worse;
    out->push_back(std::move(d));
}

void compareBody(const std::string& entity, const Vec3& ep, const Vec3& ap,
                 const std::array<double, 4>& eo,
                 const std::array<double, 4>& ao, const Vec3& ev,
                 const Vec3& av, const Vec3& eav, const Vec3& aav,
                 std::vector<FieldDivergence>* out) {
    compareField(entity, "position.x", ep.x, ap.x, out);
    compareField(entity, "position.y", ep.y, ap.y, out);
    compareField(entity, "position.z", ep.z, ap.z, out);
    compareField(entity, "orientation.x", eo[0], ao[0], out);
    compareField(entity, "orientation.y", eo[1], ao[1], out);
    compareField(entity, "orientation.z", eo[2], ao[2], out);
    compareField(entity, "orientation.w", eo[3], ao[3], out);
    compareField(entity, "velocity.x", ev.x, av.x, out);
    compareField(entity, "velocity.y", ev.y, av.y, out);
    compareField(entity, "velocity.z", ev.z, av.z, out);
    compareField(entity, "angular_velocity.x", eav.x, aav.x, out);
    compareField(entity, "angular_velocity.y", eav.y, aav.y, out);
    compareField(entity, "angular_velocity.z", eav.z, aav.z, out);
}

} // namespace

std::string defaultRecordingPackagePath() {
    if (const char* env = std::getenv("MIMITA_RL_LAB_PACKAGE")) {
        if (env[0] != '\0') return env;
    }
    return ".dev/rl-physics-gate1/chronos-d01-s49";
}

bool loadRecordingPackage(const std::string& directory, RecordingPackage* out,
                          std::string* error) {
    try {
        const std::filesystem::path root(directory);
        std::string manifestText;
        if (!readFile(root / "segment49-manifest.json", &manifestText, error))
            return false;
        nlohmann::json manifest = nlohmann::json::parse(manifestText);
        RecordingPackage package;
        package.directory = root.string();
        package.recording = manifest.value("recording", std::string());
        package.recording_sha256 = manifest.value("recording_sha256", std::string());
        package.solver_revision = manifest.value("solver_revision", std::string());
        package.arena_sha256 = manifest.value("arena_sha256", std::string());
        package.segment = manifest.value("segment", uint64_t{0});
        package.start_frame = manifest.value("start_frame", uint64_t{0});
        package.ticks = manifest.value("ticks", uint64_t{0});
        package.tick_rate_hz = manifest.value("tick_rate_hz", uint32_t{0});
        if (package.ticks == 0 || package.tick_rate_hz != 120) {
            if (error) *error = "package must be a non-empty 120 Hz segment";
            return false;
        }
        const nlohmann::json& files = manifest.at("files");
        auto verifiedPath = [&](const char* key, std::filesystem::path* path) {
            const nlohmann::json& entry = files.at(key);
            const std::string rel = entry.at("path").get<std::string>();
            const std::string expected = entry.at("sha256").get<std::string>();
            *path = root / rel;
            return verifyFileHash(*path, expected, error);
        };
        std::filesystem::path controlsPath, truthPath, fullStatePath, arenaPath;
        if (!verifiedPath("controls", &controlsPath) ||
            !verifiedPath("truth", &truthPath) ||
            !verifiedPath("production_fullstate", &fullStatePath) ||
            !verifiedPath("native_arena_serialize", &arenaPath)) {
            return false;
        }
        std::string controlsText, truthText;
        if (!readFile(controlsPath, &controlsText, error) ||
            !readFile(truthPath, &truthText, error)) {
            return false;
        }
        if (!parseControls(controlsText, &package, error) ||
            !parseTruth(truthText, &package, error)) {
            return false;
        }
        std::ifstream fullState(fullStatePath, std::ios::binary);
        if (!fullState) {
            if (error) *error = "cannot open production full-state container";
            return false;
        }
        package.production_full_state.assign(
            std::istreambuf_iterator<char>(fullState),
            std::istreambuf_iterator<char>());
        if (package.production_full_state.empty()) {
            if (error) *error = "production full-state container is empty";
            return false;
        }
        *out = std::move(package);
        return true;
    } catch (const std::exception& ex) {
        if (error) *error = std::string("package load error: ") + ex.what();
        return false;
    }
}

SimulationResult PackageVerifier::compare_tick(const ComparisonRequest& request,
                                               TickComparison* out) {
    if (!out) {
        return {SimulationStatus::InvalidState, "missing comparison output"};
    }
    *out = {};
    out->tick = request.tick;
    if (!package_) {
        return {SimulationStatus::NotAvailable, "no recording package loaded"};
    }
    if (!request.comparable) {
        return {};
    }
    if (request.tick >= package_->truth.size()) {
        return {SimulationStatus::InvalidState,
                "no expected truth tick for " + std::to_string(request.tick)};
    }
    const ExpectedState& expected = package_->truth[request.tick];
    const SimulationView& actual = request.actual.view;
    const size_t cars = std::min(expected.cars.size(), actual.cars.size());
    for (size_t i = 0; i < cars; ++i) {
        const ExpectedCarState& e = expected.cars[i];
        const CarView& a = actual.cars[i];
        compareBody("car" + std::to_string(i), e.position, a.position,
                    e.orientation_xyzw, a.orientation_xyzw, e.velocity,
                    a.velocity, e.angular_velocity, a.angular_velocity,
                    &out->divergences);
    }
    const BallView& ab = actual.ball;
    const Vec3 ap{ab.position.x, ab.position.y, ab.position.z};
    const Vec3 av{ab.velocity.x, ab.velocity.y, ab.velocity.z};
    const Vec3 aav{ab.angular_velocity.x, ab.angular_velocity.y,
                   ab.angular_velocity.z};
    compareBody("ball", expected.ball_position, ap,
                expected.ball_orientation_xyzw, ab.orientation_xyzw,
                expected.ball_velocity, av, expected.ball_angular_velocity, aav,
                &out->divergences);
    return {};
}

} // namespace rl_lab
