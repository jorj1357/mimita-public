// R-RL-PHYSICS-REPLAY-01: replay worker for recorded RL controls.
// R-RL-PHYSICS-FAULT-01: test-only single-fault mutations (never in game).
#include "rl_physics/rl_physics_core.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif

namespace {

using rl_physics::BallState;
using rl_physics::BodyState;
using rl_physics::CarConfig;
using rl_physics::CarState;
using rl_physics::Controls;
using rl_physics::Core;
using rl_physics::Mat3;
using rl_physics::Vec3;

constexpr size_t kCarFloats = 59;

struct Reader {
    std::istream& in;
    bool ok = true;

    double f() {
        double value = 0.0;
        if (!in.read(reinterpret_cast<char*>(&value), sizeof(value))) {
            ok = false;
            return 0.0;
        }
        return value;
    }
    Vec3 v() {
        const float x = static_cast<float>(f());
        const float y = static_cast<float>(f());
        const float z = static_cast<float>(f());
        return Vec3{x, y, z};
    }
    bool b() {
        return f() != 0.0;
    }
    Controls controls() {
        Controls c;
        c.throttle = static_cast<float>(f());
        c.steer = static_cast<float>(f());
        c.pitch = static_cast<float>(f());
        c.yaw = static_cast<float>(f());
        c.roll = static_cast<float>(f());
        c.jump = b();
        c.boost = b();
        c.handbrake = b();
        return c;
    }
};

struct Writer {
    std::ostream& out;
    void f(float value) {
        out.write(reinterpret_cast<const char*>(&value), sizeof(value));
    }
    void vec(const Vec3& v) {
        f(v.x);
        f(v.y);
        f(v.z);
    }
};

CarState decodeCar(const std::array<double, kCarFloats>& a) {
    size_t i = 0;
    auto f = [&]() { return static_cast<float>(a[i++]); };
    auto v = [&]() {
        const float x = f();
        const float y = f();
        const float z = f();
        return Vec3{x, y, z};
    };
    auto b = [&]() { return f() != 0.0f; };
    auto controls = [&]() {
        Controls c;
        c.throttle = f();
        c.steer = f();
        c.pitch = f();
        c.yaw = f();
        c.roll = f();
        c.jump = b();
        c.boost = b();
        c.handbrake = b();
        return c;
    };

    CarState s;
    s.body.position = v();
    s.body.rotation.forward = v();
    s.body.rotation.right = v();
    s.body.rotation.up = v();
    s.body.velocity = v();
    s.body.angularVelocity = v();
    s.lastControls = controls();
    s.hasJumped = b();
    s.hasDoubleJumped = b();
    s.hasFlipped = b();
    s.flipRelTorque = v();
    const float jumpTicks = f();
    s.flipTime = f();
    s.isFlipping = b();
    s.isJumping = b();
    (void)b(); // jump_hold_broken: not present in C++ CarState
    s.airTime = f();
    s.airTimeSinceJump = f();
    s.boost = f();
    s.handbrakeVal = f();
    s.isSupersonic = b();
    (void)f(); // supersonic_grace_timer
    s.timeSinceBoosted = f();
    s.boostingTime = f();
    s.isBoosting = b();
    s.isAutoFlipping = b();
    s.autoFlipTimer = f();
    s.autoFlipTorqueScale = f();
    s.carContactCooldown = f();
    const float victim = f();
    const float extraHit = f();
    (void)extraHit;
    s.isDemoed = b();
    s.demoRespawnTimer = f();
    s.isOnGround = b();
    for (int wheel = 0; wheel < 4; ++wheel)
        s.wheelsWithContact[wheel] = b();
    s.carContactOtherId = victim >= 0.0f ? static_cast<uint32_t>(victim) : 0u;
    s.jumpTime = jumpTicks / 120.0f;
    return s;
}

void writeBody(Writer& w, const BodyState& body) {
    w.vec(body.position);
    w.vec(body.velocity);
    w.vec(body.angularVelocity);
    w.vec(body.rotation.forward);
    w.vec(body.rotation.right);
    w.vec(body.rotation.up);
}

bool loadTriangles(const std::string& path,
                   std::vector<rl_physics::Triangle>& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    uint32_t count = 0;
    in.read(reinterpret_cast<char*>(&count), sizeof(count));
    if (!in || count == 0 || count > 1000000)
        return false;
    out.resize(count);
    for (uint32_t i = 0; i < count; ++i) {
        float values[9];
        in.read(reinterpret_cast<char*>(values), sizeof(values));
        if (!in)
            return false;
        out[i] = rl_physics::Triangle{
            Vec3{values[0], values[1], values[2]},
            Vec3{values[3], values[4], values[5]},
            Vec3{values[6], values[7], values[8]}};
    }
    return bool(in);
}

struct PlaneSpec {
    Vec3 point;
    Vec3 normal;
};

bool loadPlanes(const std::string& path, std::vector<PlaneSpec>& out) {
    std::ifstream in(path);
    if (!in)
        return false;
    std::string line;
    while (std::getline(in, line)) {
        const size_t first = line.find_first_not_of(" \t\r\n");
        if (first == std::string::npos || line[first] == '#')
            continue;
        std::istringstream stream(line);
        float values[6];
        if (!(stream >> values[0] >> values[1] >> values[2] >>
              values[3] >> values[4] >> values[5]))
            return false;
        out.push_back(PlaneSpec{
            Vec3{values[0], values[1], values[2]},
            Vec3{values[3], values[4], values[5]}});
    }
    return !out.empty();
}

} // namespace

int main(int argc, char** argv) {
#if defined(_WIN32)
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    int fault = 0;
    std::string meshPath;
    std::string planesPath;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--fault") == 0 && i + 1 < argc)
            fault = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--mesh") == 0 && i + 1 < argc)
            meshPath = argv[++i];
        else if (std::strcmp(argv[i], "--planes") == 0 && i + 1 < argc)
            planesPath = argv[++i];
    }
    std::vector<rl_physics::Triangle> triangles;
    if (!meshPath.empty() && !loadTriangles(meshPath, triangles)) {
        std::cerr << "could not load triangle mesh: " << meshPath << "\n";
        return 12;
    }
    std::vector<PlaneSpec> planes;
    if (!planesPath.empty() && !loadPlanes(planesPath, planes)) {
        std::cerr << "could not load plane file: " << planesPath << "\n";
        return 13;
    }
    Reader in{std::cin};
    Writer out{std::cout};
    for (;;) {
        const double nValue = in.f();
        if (!in.ok)
            return 2;
        if (nValue < 0.0)
            break;
        const size_t carCount = static_cast<size_t>(nValue);
        const size_t tickCount = static_cast<size_t>(in.f());
        if (carCount == 0 || carCount > 16 || tickCount == 0 || tickCount > 100000)
            return 3;

        struct PendingCar {
            size_t preset = 0;
            bool orange = false;
            std::array<double, kCarFloats> floats{};
        };
        std::vector<PendingCar> pending(carCount);
        for (size_t c = 0; c < carCount; ++c) {
            PendingCar& p = pending[c];
            p.preset = static_cast<size_t>(in.f());
            p.orange = in.f() != 0.0;
            for (double& value : p.floats)
                value = in.f();
        }
        BallState ball;
        ball.body.position = in.v();
        ball.body.rotation.forward = in.v();
        ball.body.rotation.right = in.v();
        ball.body.rotation.up = in.v();
        ball.body.velocity = in.v();
        ball.body.angularVelocity = in.v();
        const bool ballAsleep = in.b();
        (void)ballAsleep;
        const size_t padCount = static_cast<size_t>(in.f());
        if (padCount > 1024)
            return 4;
        for (size_t i = 0; i < padCount; ++i) {
            (void)in.f();
            (void)in.f();
            (void)in.f();
        }

        Core core;
        std::string error;
        if (!core.create(120.0f, triangles, error)) {
            std::cerr << "core create failed: " << error << "\n";
            return 5;
        }
        for (const PlaneSpec& plane : planes) {
            if (!core.addPlane(plane.point, plane.normal, error)) {
                std::cerr << "add plane failed: " << error << "\n";
                return 14;
            }
        }
        for (size_t c = 0; c < carCount; ++c) {
            const CarConfig config = Core::presetCarConfig(pending[c].preset);
            const CarState state = decodeCar(pending[c].floats);
            if (!core.addCar(static_cast<uint32_t>(c + 1), pending[c].orange,
                             config, state, error)) {
                std::cerr << "add car failed: " << error << "\n";
                return 6;
            }
        }
        if (!core.setBallState(ball, error)) {
            std::cerr << "ball create failed: " << error << "\n";
            return 7;
        }

        std::vector<Controls> applied(carCount);
        for (size_t t = 0; t < tickCount; ++t) {
            for (size_t c = 0; c < carCount; ++c) {
                Controls ctl = in.controls();
                const bool driving = in.b();
                (void)in.f(); // credit gain; boost pads are not in THE_VOID
                if (!driving)
                    ctl = Controls{0.0f, ctl.steer, 0.0f, 0.0f, 0.0f,
                                   false, false, false};
                if (fault == 1)
                    std::swap(ctl.throttle, ctl.steer);
                applied[c] = ctl;
                if (!core.setControls(static_cast<uint32_t>(c + 1), ctl,
                                      error)) {
                    std::cerr << "set controls failed: " << error << "\n";
                    return 8;
                }
            }
            const bool skip = fault == 2 && t == 1;
            const int steps = fault == 3 ? 2 : 1;
            if (!skip) {
                for (int s = 0; s < steps; ++s) {
                    if (!core.step(error)) {
                        std::cerr << "step failed: " << error << "\n";
                        return 9;
                    }
                }
            }
            for (size_t c = 0; c < carCount; ++c) {
                CarState state;
                if (!core.getCarState(static_cast<uint32_t>(c + 1), state))
                    return 10;
                BodyState body = state.body;
                if (fault == 4)
                    body.position.x += 0.002f * 50.0f;
                if (fault == 5) {
                    Vec3 tmp = body.rotation.right;
                    body.rotation.right = body.rotation.forward;
                    body.rotation.forward = tmp;
                }
                if (fault == 6)
                    body.velocity.y += 0.002f * 50.0f;
                writeBody(out, body);
            }
            BallState finalBall;
            if (!core.getBallState(finalBall))
                return 11;
            BodyState body = finalBall.body;
            if (fault == 4)
                body.position.x += 0.002f * 50.0f;
            if (fault == 5) {
                Vec3 tmp = body.rotation.right;
                body.rotation.right = body.rotation.forward;
                body.rotation.forward = tmp;
            }
            if (fault == 6)
                body.velocity.y += 0.002f * 50.0f;
            writeBody(out, body);
        }
        out.out.flush();
    }
    return 0;
}
