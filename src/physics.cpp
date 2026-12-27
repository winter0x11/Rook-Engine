#include "physics.hpp"
#include "raymath.h"
#include "math_utils.hpp"
#include <cmath>
#include <algorithm>

// ------------------------------------------------------------
// Step 1: Forces -> velocity -> position (semi-implicit Euler)
//   force = gravity + air drag
//   accel = force / mass
//   velocity += accel * dt
//   position += velocity * dt
// ------------------------------------------------------------
static void IntegrateMotion(std::vector<Block>& tower, float dt, const PhysicsParams& p) {
    for (auto& b : tower) {
        // Drag force opposes motion, magnitude grows with speed^2
        float speed = Vector3Length(b.velocity);
        Vector3 dragForce = (speed > 0.001f)
            ? Vector3Scale(b.velocity, -p.airDrag * speed)
            : Vector3{ 0.0f, 0.0f, 0.0f };

        Vector3 accel = {
            dragForce.x / b.mass,
            -p.gravity + (dragForce.y / b.mass),
            dragForce.z / b.mass
        };

        b.velocity += accel * dt;
        b.position += b.velocity * dt;
        b.rotation += b.angularVelocity * dt;

        // Angular drag: tumbling slowly decays to rest
        b.angularVelocity *= 0.96f;
    }
}

// ------------------------------------------------------------
// Step 2: Block vs block collisions.
// Approximates each box as a sphere (radius ~ 0.44 * diagonal)
// so we only need distance checks, then:
//   - pushes overlapping boxes apart (mass-weighted)
//   - applies an impulse along the hit direction (with bounce)
//   - adds spin when the hit is off-center / fast
// ------------------------------------------------------------
static void ResolveBoxCollisions(std::vector<Block>& tower, const PhysicsParams& p) {
    for (size_t i = 0; i < tower.size(); i++) {
        for (size_t j = i + 1; j < tower.size(); j++) {
            Block& A = tower[i];
            Block& B = tower[j];

            Vector3 delta = B.position - A.position;
            float dist = Vector3Length(delta);

            // Approximate radius: fraction of the box's space diagonal
            float rA = Vector3Length(A.size) * 0.44f;
            float rB = Vector3Length(B.size) * 0.44f;

            if (dist >= rA + rB || dist <= 0.001f) continue;

            float overlap = (rA + rB) - dist;
            Vector3 normal = delta * (1.0f / dist);   // unit vector from A to B

            Vector3 relVel = B.velocity - A.velocity;
            float relSpeed = Vector3Length(relVel);

            // On fast twisted hits, deflect sideways using the yaw difference
            Vector3 hitDir = normal;
            if (relSpeed > 0.4f) {
                float twist = (B.rotation.y - A.rotation.y) * DEG2RAD;
                Vector3 lateral = { std::sin(twist) * 0.4f, 0.0f, std::cos(twist) * 0.4f };
                hitDir = Vector3Normalize(normal + lateral);
            }

            float invA = 1.0f / A.mass;
            float invB = 1.0f / B.mass;
            float totalInv = invA + invB;

            // Positional correction: separate by the overlap, split by mass
            // (heavier block moves less)
            A.position -= hitDir * (overlap * (invA / totalInv));
            B.position += hitDir * (overlap * (invB / totalInv));

            // Only bounce if the boxes are moving toward each other
            float vNorm = Vector3DotProduct(relVel, hitDir);
            if (vNorm >= 0.0f) continue;

            float bounce = (std::abs(vNorm) > 0.8f) ? p.restitution : 0.0f;

            // Impulse formula: j = -(1 + e) * v_rel·n / (1/mA + 1/mB)
            float impulseMag = -(1.0f + bounce) * vNorm / totalInv;
            Vector3 impulse = hitDir * impulseMag;

            A.velocity -= impulse * invA;
            B.velocity += impulse * invB;

            // Fast off-center hits add tumble (scaled 'lever arm' effect)
            if (std::abs(vNorm) > 0.5f) {
                B.angularVelocity.x += (hitDir.z * impulseMag * invB) * 25.0f;
                B.angularVelocity.z -= (hitDir.x * impulseMag * invB) * 25.0f;

                A.angularVelocity.x -= (hitDir.z * impulseMag * invA) * 25.0f;
                A.angularVelocity.z += (hitDir.x * impulseMag * invA) * 25.0f;
            }
        }
    }
}

// ------------------------------------------------------------
// Step 3: Ground collision (floor at Y = 0).
// Uses the real rotated corners (not the sphere approximation),
// so a tilted block rests on its lowest corner.
//   - fast impact  -> bounce + friction + torque (tumble)
//   - slow impact  -> rest: kill jitter, clamp to a stop
// ------------------------------------------------------------
static void ResolveGroundCollisions(std::vector<Block>& tower, const PhysicsParams& p) {
    for (auto& b : tower) {
        Vector3 corners[8];
        GetBlockCorners(b, corners);

        // Find the lowest corner of the rotated box
        float minY = 9999.0f;
        Vector3 lowestCorner = b.position;
        for (int k = 0; k < 8; k++) {
            if (corners[k].y < minY) {
                minY = corners[k].y;
                lowestCorner = corners[k];
            }
        }

        if (minY >= 0.0f) continue; // nothing below the floor

        // Push the block up so the lowest corner sits exactly on Y = 0
        b.position.y += -minY;

        if (b.velocity.y < -0.8f) {
            // --- Fast impact: bounce ---
            float impactSpeed = -b.velocity.y;
            b.velocity.y = impactSpeed * p.restitution;

            // Sliding friction on impact
            b.velocity.x *= 0.80f;
            b.velocity.z *= 0.80f;

            // Torque = lever arm x impact (hit far from center -> tumble)
            Vector3 arm = lowestCorner - b.position;
            b.angularVelocity.x += arm.z * impactSpeed * 2.5f;
            b.angularVelocity.z -= arm.x * impactSpeed * 2.5f;
            b.angularVelocity.y *= 0.85f;
        } else {
            // --- Slow contact: settle to rest without jitter ---
            b.velocity.y = 0.0f;
            b.velocity.x *= 0.82f;
            b.velocity.z *= 0.82f;
            b.angularVelocity = Vector3Scale(b.angularVelocity, 0.82f);

            // Clamp tiny motion to a full stop
            if (Vector3Length(b.velocity) < 0.05f) b.velocity = {0, 0, 0};
            if (Vector3Length(b.angularVelocity) < 0.2f) b.angularVelocity = {0, 0, 0};
        }
    }
}

void StepPhysics(std::vector<Block>& tower, float dt, const PhysicsParams& params) {
    IntegrateMotion(tower, dt, params);
    ResolveBoxCollisions(tower, params);
    ResolveGroundCollisions(tower, params);
}
