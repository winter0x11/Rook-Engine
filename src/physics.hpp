#pragma once
#include <vector>
#include "block.hpp"

// ============================================================
// PHYSICS ONLY — everything here mutates state over time.
// Called once per frame with the elapsed time (dt).
// ============================================================

struct PhysicsParams {
    float gravity    = 9.8f;  // Downward acceleration (m/s^2)
    float airDrag    = 0.5f;  // Air resistance coefficient
    float restitution = 0.35f;// Bounciness (0 = no bounce, 1 = perfect bounce)
};

// Advance the whole tower one timestep:
//   1. Integrate gravity + drag into motion
//   2. Resolve block-vs-block collisions (impulse + separation)
//   3. Resolve block-vs-ground collisions (bounce, friction, tumble)
void StepPhysics(std::vector<Block>& tower, float dt, const PhysicsParams& params);
