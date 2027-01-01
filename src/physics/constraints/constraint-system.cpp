// 2026-10-27
/* purpose
* Solve generalized Point, Hinge, and Slider constraints on PhysicalEntity
* bodies at the fixed physics step. Reuses the entity rigid-body data and
* public impulse helpers so no second inertia or mass source exists.
* Does NOT integrate bodies, resolve world collision, or own gameplay policy.
*/

#include "physics/constraints/constraint-system.h"

#include <algorithm>
#include <cmath>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

namespace {

constexpr float kEpsilon = 1.0e-6f;
// R-MAP-EDITOR-CONSTRAINT-01: inverse mass has different units from geometry.
bool solvableInverseMass(float value) { return std::isfinite(value) && value > 0.0f; }
// R-MAP-EDITOR-CONSTRAINT-01: offset-anchor joints (point/hinge/weld) couple
// translation and rotation; 24 iterations converge the residual velocity so a
// hanging body does not keep solver micro-jitter above the proof tolerance.
constexpr int kIterations = 24;
// R-MAP-EDITOR-CONSTRAINT-01: the map gravity step is large (about 1.17 m/s
// at 60 Hz), so a 0.2 Baumgarte factor leaves a steady anchor error of several
// centimetres on hanging joints. Project most of the one-step position error
// while keeping the bias speed bounded.
constexpr float kPositionBeta = 1.0f;
constexpr float kMaxBiasSpeed = 10.0f;
// R-EDITOR-AGENT-03: a taut rope corrects faster than a loose point joint so
// a heavy hanging body stays within its authored maximum separation.
constexpr float kRopePositionBeta = 0.35f;
constexpr float kRopeMaxBiasSpeed = 8.0f;

bool isDynamic(const PhysicalEntity* e)
{
    return e && e->motion == PhysicalEntityMotion::Dynamic && e->mass > 0.0f;
}

float inverseMassOf(const PhysicalEntity* e)
{
    return isDynamic(e) ? 1.0f / e->mass : 0.0f;
}

glm::vec3 inverseInertiaOf(const PhysicalEntity* e, const glm::vec3& v)
{
    return isDynamic(e) ? physicalEntityInverseInertiaWorld(*e, v) : glm::vec3(0.0f);
}

glm::vec3 anchorWorld(const PhysicalEntity* e, const glm::vec3& localAnchor)
{
    return e ? glm::vec3(e->transform[3]) + e->orientation * localAnchor
             : localAnchor;
}

glm::vec3 centerWorld(const PhysicalEntity* e)
{
    return e ? physicalEntityCenterOfMassWorld(*e) : glm::vec3(0.0f);
}

glm::vec3 pointVelocity(const PhysicalEntity* e, const glm::vec3& worldPoint)
{
    return e ? physicalEntityPointVelocity(*e, worldPoint) : glm::vec3(0.0f);
}

glm::vec3 axisWorld(const PhysicalEntity* e, const glm::vec3& localAxis)
{
    glm::vec3 axis = e ? e->orientation * localAxis : localAxis;
    const float lengthSq = glm::dot(axis, axis);
    return lengthSq > kEpsilon ? axis / std::sqrt(lengthSq)
                               : glm::vec3(0.0f, 0.0f, 1.0f);
}

void applyLinearImpulse(PhysicalEntity* e, const glm::vec3& impulse,
                        const glm::vec3& worldPoint)
{
    if (!isDynamic(e))
        return;
    applyPhysicalEntityImpulse(*e, impulse, worldPoint);
}

void applyAngularImpulse(PhysicalEntity* e, const glm::vec3& angularImpulse)
{
    if (!isDynamic(e))
        return;
    applyPhysicalEntityAngularImpulse(*e, angularImpulse);
}

float effectiveMassAlong(const PhysicalEntity* e, const glm::vec3& r,
                         const glm::vec3& direction)
{
    if (!isDynamic(e))
        return 0.0f;
    const glm::vec3 rCrossN = glm::cross(r, direction);
    return inverseMassOf(e) +
           glm::dot(rCrossN, inverseInertiaOf(e, rCrossN));
}

float effectiveAngularMass(const PhysicalEntity* e, const glm::vec3& axis)
{
    if (!isDynamic(e))
        return 0.0f;
    return glm::dot(axis, inverseInertiaOf(e, axis));
}

void wake(PhysicalEntity* e)
{
    if (!isDynamic(e))
        return;
    e->sleeping = false;
    e->sleepTicks = 0;
    e->sleepAnchorValid = false;
}

void syncTransform(PhysicalEntity& e)
{
    e.transform = glm::translate(glm::mat4(1.0f), glm::vec3(e.transform[3])) *
                  glm::mat4_cast(glm::normalize(e.orientation));
}

void makeTangents(const glm::vec3& axis, glm::vec3& t1, glm::vec3& t2)
{
    const glm::vec3 reference =
        std::fabs(axis.z) < 0.9f ? glm::vec3(0.0f, 0.0f, 1.0f)
                                 : glm::vec3(1.0f, 0.0f, 0.0f);
    t1 = glm::normalize(glm::cross(axis, reference));
    t2 = glm::normalize(glm::cross(axis, t1));
}

void correctPoint(
    Constraint& constraint, PhysicalEntity* a, PhysicalEntity* b, float dt,
    float biasScale = 1.0f)
{
    const glm::vec3 anchorA =
        anchorWorld(a, constraint.localAnchorA);
    const glm::vec3 anchorB =
        anchorWorld(b, constraint.localAnchorB);
    const glm::vec3 error = anchorB - anchorA;
    const float errorLength = glm::length(error);
    if (errorLength <= kEpsilon)
        return;

    const glm::vec3 normal = error / errorLength;
    const glm::vec3 rA = anchorA - centerWorld(a);
    const glm::vec3 rB = anchorB - centerWorld(b);
    const glm::vec3 relativeVelocity =
        pointVelocity(a, anchorA) - pointVelocity(b, anchorB);
    const float effectiveMass =
        effectiveMassAlong(a, rA, normal) +
        effectiveMassAlong(b, rB, normal);
    if (!solvableInverseMass(effectiveMass))
        return;

    const float bias = biasScale > 0.0f
        ? biasScale * std::clamp(kPositionBeta * errorLength / dt,
                                 -kMaxBiasSpeed, kMaxBiasSpeed)
        : 0.0f;
    const float normalSpeed = glm::dot(relativeVelocity, normal);
    const float lambda = (bias - normalSpeed) / effectiveMass;
    applyLinearImpulse(a, normal * lambda, anchorA);
    applyLinearImpulse(b, -normal * lambda, anchorB);
}

// R-MAP-EDITOR-CONSTRAINT-01: velocity-only solve plus a direct translational
// projection. Baumgarte velocity bias on a hanging offset joint either leaves
// a gravity-step position error or injects velocity every tick; projecting the
// remaining anchor error after the velocity solve removes it without adding
// kinetic energy.
void projectPointTranslation(Constraint& constraint, PhysicalEntity* a,
                             PhysicalEntity* b)
{
    const glm::vec3 anchorA = anchorWorld(a, constraint.localAnchorA);
    const glm::vec3 anchorB = anchorWorld(b, constraint.localAnchorB);
    const glm::vec3 error = anchorB - anchorA;
    const float inverseSum = inverseMassOf(a) + inverseMassOf(b);
    if (!solvableInverseMass(inverseSum)) return;
    const glm::vec3 correction = error / inverseSum;
    if (isDynamic(a))
    {
        const glm::vec3 delta = correction * inverseMassOf(a);
        a->transform[3] += glm::vec4(delta, 0.0f);
        a->previousTransform[3] += glm::vec4(delta, 0.0f);
    }
    if (isDynamic(b))
    {
        const glm::vec3 delta = -correction * inverseMassOf(b);
        b->transform[3] += glm::vec4(delta, 0.0f);
        b->previousTransform[3] += glm::vec4(delta, 0.0f);
    }
}

void applyPositionRotation(PhysicalEntity* e, const glm::vec3& rotation)
{
    if (!isDynamic(e)) return;
    const float angle = glm::length(rotation);
    if (angle <= kEpsilon) return;
    const glm::quat delta =
        glm::angleAxis(angle, rotation / angle);
    e->orientation = glm::normalize(delta * e->orientation);
}

// Free ball joints can tumble, so a translation-only projection cannot keep an
// offset anchor on the pivot. Distribute the positional correction through the
// same inverse mass/inertia as the impulse solver, without changing velocity.
void projectPointFull(Constraint& constraint, PhysicalEntity* a,
                      PhysicalEntity* b)
{
    for (int iteration = 0; iteration < 8; ++iteration)
    {
        const glm::vec3 anchorA = anchorWorld(a, constraint.localAnchorA);
        const glm::vec3 anchorB = anchorWorld(b, constraint.localAnchorB);
        const glm::vec3 error = anchorB - anchorA;
        const float errorLength = glm::length(error);
        if (errorLength <= 1.0e-5f) return;
        const glm::vec3 normal = error / errorLength;
        const glm::vec3 rA = anchorA - centerWorld(a);
        const glm::vec3 rB = anchorB - centerWorld(b);
        const glm::vec3 rnA = glm::cross(rA, normal);
        const glm::vec3 rnB = glm::cross(rB, normal);
        const float inverseMass =
            inverseMassOf(a) + inverseMassOf(b) +
            glm::dot(rnA, inverseInertiaOf(a, rnA)) +
            glm::dot(rnB, inverseInertiaOf(b, rnB));
        if (!solvableInverseMass(inverseMass)) return;
        const float lambda = errorLength / inverseMass;
        const glm::vec3 pushA = normal * lambda;
        const glm::vec3 pushB = -normal * lambda;
        if (isDynamic(a))
        {
            const glm::vec3 delta = pushA * inverseMassOf(a);
            a->transform[3] += glm::vec4(delta, 0.0f);
            a->previousTransform[3] += glm::vec4(delta, 0.0f);
            applyPositionRotation(
                a, inverseInertiaOf(a, glm::cross(rA, pushA)));
        }
        if (isDynamic(b))
        {
            const glm::vec3 delta = pushB * inverseMassOf(b);
            b->transform[3] += glm::vec4(delta, 0.0f);
            b->previousTransform[3] += glm::vec4(delta, 0.0f);
            applyPositionRotation(
                b, inverseInertiaOf(b, glm::cross(rB, pushB)));
        }
    }
}

void solvePoint(Constraint& constraint, PhysicalEntity* a, PhysicalEntity* b,
                float dt)
{
    for (int i = 0; i < kIterations; ++i)
        correctPoint(constraint, a, b, dt, 0.0f);
    projectPointFull(constraint, a, b);
}

void solveHingePoint(Constraint& constraint, PhysicalEntity* a,
                     PhysicalEntity* b, float dt)
{
    for (int i = 0; i < kIterations; ++i)
        correctPoint(constraint, a, b, dt, 0.0f);
    projectPointTranslation(constraint, a, b);
}

void correctRope(Constraint& constraint, PhysicalEntity* a,
                 PhysicalEntity* b, float dt)
{
    const float maxLength = constraint.ropeLength > 0.0f
        ? constraint.ropeLength : constraint.restLength;
    if (!(maxLength > kEpsilon))
        return;
    const glm::vec3 anchorA = anchorWorld(a, constraint.localAnchorA);
    const glm::vec3 anchorB = anchorWorld(b, constraint.localAnchorB);
    const glm::vec3 delta = anchorB - anchorA;
    const float length = glm::length(delta);
    if (length <= maxLength + 1.0e-4f)
        return;

    const glm::vec3 normal = delta / length;
    const float excess = length - maxLength;
    const glm::vec3 rA = anchorA - centerWorld(a);
    const glm::vec3 rB = anchorB - centerWorld(b);
    const float effectiveMass =
        effectiveMassAlong(a, rA, normal) +
        effectiveMassAlong(b, rB, normal);
    if (!solvableInverseMass(effectiveMass))
        return;

    const glm::vec3 relativeVelocity =
        pointVelocity(a, anchorA) - pointVelocity(b, anchorB);
    const float bias = std::clamp(kRopePositionBeta * excess / dt,
                                  0.0f, kRopeMaxBiasSpeed);
    const float lambda =
        (bias - glm::dot(relativeVelocity, normal)) / effectiveMass;
    applyLinearImpulse(a, normal * lambda, anchorA);
    applyLinearImpulse(b, -normal * lambda, anchorB);
}

void solveRope(Constraint& constraint, PhysicalEntity* a, PhysicalEntity* b,
               float dt)
{
    for (int i = 0; i < kIterations; ++i)
        correctRope(constraint, a, b, dt);
}

// R-MAP-EDITOR-CONSTRAINT-01: rigid two-sided distance. Positive error pushes
// the anchors together; negative error pushes them apart.
void correctRod(Constraint& constraint, PhysicalEntity* a, PhysicalEntity* b,
                float dt)
{
    const float target = constraint.restLength > 0.0f
        ? constraint.restLength : constraint.ropeLength;
    if (!(target > kEpsilon)) return;
    const glm::vec3 anchorA = anchorWorld(a, constraint.localAnchorA);
    const glm::vec3 anchorB = anchorWorld(b, constraint.localAnchorB);
    const glm::vec3 delta = anchorB - anchorA;
    const float length = glm::length(delta);
    if (length <= kEpsilon) return;

    const glm::vec3 normal = delta / length;
    const float error = length - target;
    if (std::fabs(error) <= 1.0e-4f) return;
    const glm::vec3 rA = anchorA - centerWorld(a);
    const glm::vec3 rB = anchorB - centerWorld(b);
    const float effectiveMass =
        effectiveMassAlong(a, rA, normal) +
        effectiveMassAlong(b, rB, normal);
    if (!solvableInverseMass(effectiveMass)) return;

    const glm::vec3 relativeVelocity =
        pointVelocity(a, anchorA) - pointVelocity(b, anchorB);
    const float bias = std::clamp(kRopePositionBeta * error / dt,
                                  -kRopeMaxBiasSpeed, kRopeMaxBiasSpeed);
    const float lambda =
        (bias - glm::dot(relativeVelocity, normal)) / effectiveMass;
    applyLinearImpulse(a, normal * lambda, anchorA);
    applyLinearImpulse(b, -normal * lambda, anchorB);
}

void solveRod(Constraint& constraint, PhysicalEntity* a, PhysicalEntity* b,
              float dt)
{
    for (int i = 0; i < kIterations; ++i)
        correctRod(constraint, a, b, dt);
}

glm::quat referenceOrientation(const PhysicalEntity* e, const glm::quat& ref)
{
    if (!isDynamic(e)) return glm::normalize(ref);
    return glm::normalize(e->orientation * ref);
}

void solveFixedOrientationIteration(Constraint& constraint, PhysicalEntity* a,
                                    PhysicalEntity* b, float dt)
{
    const glm::quat frameA =
        referenceOrientation(a, constraint.refOrientationA);
    const glm::quat frameB =
        referenceOrientation(b, constraint.refOrientationB);
    glm::quat error = glm::normalize(frameB * glm::inverse(frameA));
    if (error.w < 0.0f) error = -error;
    const glm::vec3 imag(error.x, error.y, error.z);
    const float sinHalf = glm::length(imag);
    if (sinHalf <= kEpsilon) return;
    const float angle = 2.0f * std::atan2(sinHalf, error.w);
    const glm::vec3 rotationError = imag / sinHalf * angle;

    for (int axisIndex = 0; axisIndex < 3; ++axisIndex) {
        glm::vec3 axis(0.0f);
        axis[axisIndex] = 1.0f;
        const float effectiveMass =
            effectiveAngularMass(a, axis) + effectiveAngularMass(b, axis);
        if (!solvableInverseMass(effectiveMass)) continue;
        glm::vec3 angularA(0.0f), angularB(0.0f);
        if (isDynamic(a)) angularA = a->angularVelocity;
        if (isDynamic(b)) angularB = b->angularVelocity;
        const float relativeSpeed =
            glm::dot(angularA - angularB, axis);
        const float bias = std::clamp(
            kPositionBeta * glm::dot(rotationError, axis) / dt,
            -kMaxBiasSpeed, kMaxBiasSpeed);
        const float lambda = (bias - relativeSpeed) / effectiveMass;
        applyAngularImpulse(a, axis * lambda);
        applyAngularImpulse(b, -axis * lambda);
    }
}

void solveFixed(Constraint& constraint, PhysicalEntity* a, PhysicalEntity* b,
                float dt)
{
    for (int i = 0; i < kIterations; ++i) {
        correctPoint(constraint, a, b, dt);
        solveFixedOrientationIteration(constraint, a, b, dt);
    }
}

void alignAxes(Constraint& constraint, PhysicalEntity* a, PhysicalEntity* b,
               float dt)
{
    const glm::vec3 axisA = axisWorld(a, constraint.localAxisA);
    const glm::vec3 axisB = axisWorld(b, constraint.localAxisB);
    if (glm::dot(axisA, axisA) <= kEpsilon ||
        glm::dot(axisB, axisB) <= kEpsilon)
        return;

    glm::vec3 t1, t2;
    makeTangents(axisA, t1, t2);
    const glm::vec3 crossAB = glm::cross(axisA, axisB);

    for (int iteration = 0; iteration < kIterations; ++iteration)
    {
        for (const glm::vec3& tangent : {t1, t2})
        {
            const float effectiveMass =
                effectiveAngularMass(a, tangent) +
                effectiveAngularMass(b, tangent);
            if (!solvableInverseMass(effectiveMass))
                continue;

            glm::vec3 angularA(0.0f);
            glm::vec3 angularB(0.0f);
            if (isDynamic(a))
                angularA = a->angularVelocity;
            if (isDynamic(b))
                angularB = b->angularVelocity;
            const float relativeSpeed =
                glm::dot(angularA - angularB, tangent);
            const float angleError = glm::dot(crossAB, tangent);
            const float bias = std::clamp(
                kPositionBeta * angleError / dt, -kMaxBiasSpeed,
                kMaxBiasSpeed);
            const float lambda = (bias - relativeSpeed) / effectiveMass;
            applyAngularImpulse(a, tangent * lambda);
            applyAngularImpulse(b, -tangent * lambda);
        }
    }
}

void solveHingeMotor(Constraint& constraint, PhysicalEntity* a,
                     PhysicalEntity* b, float dt)
{
    if (!constraint.motorEnabled)
        return;

    const glm::vec3 axis = axisWorld(a, constraint.localAxisA);
    const float effectiveMass =
        effectiveAngularMass(a, axis) + effectiveAngularMass(b, axis);
    if (!solvableInverseMass(effectiveMass))
        return;

    glm::vec3 angularA(0.0f);
    glm::vec3 angularB(0.0f);
    if (isDynamic(a))
        angularA = a->angularVelocity;
    if (isDynamic(b))
        angularB = b->angularVelocity;
    const float relativeSpeed = glm::dot(angularA - angularB, axis);
    float lambda = (constraint.motorSpeed - relativeSpeed) / effectiveMass;
    if (constraint.motorMaxForce > 0.0f)
    {
        const float maxImpulse = constraint.motorMaxForce * dt;
        lambda = std::clamp(lambda, -maxImpulse, maxImpulse);
    }
    applyAngularImpulse(a, axis * lambda);
    applyAngularImpulse(b, -axis * lambda);
}

void solveSpring(Constraint& constraint, PhysicalEntity* a, PhysicalEntity* b,
                 float dt)
{
    const glm::vec3 anchorA = anchorWorld(a, constraint.localAnchorA);
    const glm::vec3 anchorB = anchorWorld(b, constraint.localAnchorB);
    const glm::vec3 error = anchorB - anchorA;
    const float length = glm::length(error);
    const glm::vec3 relativeVelocity =
        pointVelocity(a, anchorA) - pointVelocity(b, anchorB);

    glm::vec3 force = -constraint.springDamping * relativeVelocity;
    if (length > kEpsilon)
    {
        const float extension = 1.0f - constraint.restLength / length;
        force += constraint.springStiffness * extension * error;
    }
    if (constraint.maxForce > 0.0f)
    {
        const float magnitude = glm::length(force);
        if (magnitude > constraint.maxForce)
            force *= constraint.maxForce / magnitude;
    }

    const glm::vec3 impulse = force * dt;
    applyLinearImpulse(a, impulse, anchorA);
    applyLinearImpulse(b, -impulse, anchorB);

    if (constraint.breakForce > 0.0f && glm::length(force) > constraint.breakForce)
        constraint.enabled = false;
}

void solveSlider(Constraint& constraint, PhysicalEntity* a, PhysicalEntity* b,
                 float dt)
{    const glm::vec3 axis = axisWorld(a, constraint.localAxisA);
    const glm::vec3 anchorA =
        anchorWorld(a, constraint.localAnchorA);
    const glm::vec3 anchorB =
        anchorWorld(b, constraint.localAnchorB);
    const glm::vec3 delta = anchorB - anchorA;
    const glm::vec3 rA = anchorA - centerWorld(a);
    const glm::vec3 rB = anchorB - centerWorld(b);

    glm::vec3 t1, t2;
    makeTangents(axis, t1, t2);

    // Lock the two axes perpendicular to the slider axis.
    for (int iteration = 0; iteration < kIterations; ++iteration)
    {
        for (const glm::vec3& tangent : {t1, t2})
        {
            const float error = glm::dot(delta, tangent);
            const float effectiveMass =
                effectiveMassAlong(a, rA, tangent) +
                effectiveMassAlong(b, rB, tangent);
            if (!solvableInverseMass(effectiveMass))
                continue;
            const glm::vec3 relativeVelocity =
                pointVelocity(a, anchorA) - pointVelocity(b, anchorB);
            const float bias = std::clamp(
                kPositionBeta * error / dt, -kMaxBiasSpeed, kMaxBiasSpeed);
            const float lambda =
                (bias - glm::dot(relativeVelocity, tangent)) / effectiveMass;
            applyLinearImpulse(a, tangent * lambda, anchorA);
            applyLinearImpulse(b, -tangent * lambda, anchorB);
        }
    }

    // Spring/damper along the free axis.
    const float length = glm::dot(delta, axis);
    const glm::vec3 relativeVelocity =
        pointVelocity(a, anchorA) - pointVelocity(b, anchorB);
    const float axisSpeed = glm::dot(relativeVelocity, axis);
    float impulse = 0.0f;
    if (constraint.springStiffness > 0.0f ||
        constraint.springDamping > 0.0f)
    {
        const float force = constraint.springStiffness *
                                (length - constraint.restLength) -
                            constraint.springDamping * axisSpeed;
        impulse = force * dt;
    }

    if (constraint.limitsEnabled)
    {
        if (length < constraint.minLimit)
        {
            const float error = constraint.minLimit - length;
            impulse += std::min(error / dt, kMaxBiasSpeed) *
                       (inverseMassOf(a) + inverseMassOf(b) > 0.0f
                            ? 1.0f / (inverseMassOf(a) + inverseMassOf(b))
                            : 0.0f);
        }
        else if (length > constraint.maxLimit)
        {
            const float error = constraint.maxLimit - length;
            impulse += std::max(error / dt, -kMaxBiasSpeed) *
                       (inverseMassOf(a) + inverseMassOf(b) > 0.0f
                            ? 1.0f / (inverseMassOf(a) + inverseMassOf(b))
                            : 0.0f);
        }
    }

    if (std::fabs(impulse) > kEpsilon)
    {
        applyLinearImpulse(a, axis * impulse, anchorA);
        applyLinearImpulse(b, -axis * impulse, anchorB);
    }

    alignAxes(constraint, a, b, dt);
}

} // namespace

ConstraintSystem& ConstraintSystem::instance()
{
    static ConstraintSystem system;
    return system;
}

uint32_t ConstraintSystem::add(const Constraint& constraint)
{
    Constraint stored = constraint;
    stored.id = mNextId++;
    mConstraints.push_back(stored);
    return stored.id;
}

bool ConstraintSystem::remove(uint32_t id)
{
    for (auto it = mConstraints.begin(); it != mConstraints.end(); ++it)
    {
        if (it->id == id)
        {
            mConstraints.erase(it);
            return true;
        }
    }
    return false;
}

void ConstraintSystem::clear()
{
    mConstraints.clear();
    mNextId = 1;
}

void ConstraintSystem::solve(float dt)
{
    if (dt <= 0.0f)
        return;

    PhysicalEntitySystem& entities = PhysicalEntitySystem::instance();
    for (Constraint& constraint : mConstraints)
    {
        if (!constraint.enabled)
            continue;

        PhysicalEntity* a = constraint.entityA != 0
                                ? entities.find(constraint.entityA)
                                : nullptr;
        PhysicalEntity* b = constraint.entityB != 0
                                ? entities.find(constraint.entityB)
                                : nullptr;
        if (constraint.entityA != 0 && !a)
            continue;
        if (constraint.entityB != 0 && !b)
            continue;
        if (!isDynamic(a) && !isDynamic(b))
            continue;

        wake(a);
        wake(b);

        switch (constraint.type)
        {
            case ConstraintType::Point:
                solvePoint(constraint, a, b, dt);
                break;
            case ConstraintType::Hinge:
                solveHingePoint(constraint, a, b, dt);
                alignAxes(constraint, a, b, dt);
                solveHingeMotor(constraint, a, b, dt);
                break;
            case ConstraintType::Slider:
                solveSlider(constraint, a, b, dt);
                break;
            case ConstraintType::Spring:
                solveSpring(constraint, a, b, dt);
                break;
            case ConstraintType::Rope:
                solveRope(constraint, a, b, dt);
                break;
            case ConstraintType::Rod:
                solveRod(constraint, a, b, dt);
                break;
            case ConstraintType::Fixed:
                solveFixed(constraint, a, b, dt);
                break;
        }

        if (a && a->motion == PhysicalEntityMotion::Dynamic)
            syncTransform(*a);
        if (b && b->motion == PhysicalEntityMotion::Dynamic)
            syncTransform(*b);
    }
}
