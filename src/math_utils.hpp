#pragma once
#include "raylib.h"
#include "raymath.h"
#include <cmath>
#include "block.hpp"

// ============================================================
// MATH ONLY — pure geometry/trigonometry, no simulation state.
// Nothing here changes over time; it only converts inputs to
// outputs (angles -> positions, rotations -> corner points).
// ============================================================

// 8 world-space corners of an oriented (rotated) box.
// 1. Build a rotation matrix from the block's Euler angles
// 2. Rotate each of the 8 local corners around the center
// 3. Translate by the block's position
inline void GetBlockCorners(const Block& b, Vector3 corners[8]) {
    Matrix mat = MatrixRotateXYZ(Vector3{
        b.rotation.x * DEG2RAD,
        b.rotation.y * DEG2RAD,
        b.rotation.z * DEG2RAD
    });

    float hx = b.size.x * 0.5f;
    float hy = b.size.y * 0.5f;
    float hz = b.size.z * 0.5f;

    // The 8 corners of a box centered on the origin (local space)
    Vector3 local[8] = {
        {-hx, -hy, -hz}, { hx, -hy, -hz}, { hx, -hy,  hz}, {-hx, -hy,  hz},
        {-hx,  hy, -hz}, { hx,  hy, -hz}, { hx,  hy,  hz}, {-hx,  hy,  hz}
    };

    for (int i = 0; i < 8; i++) {
        corners[i] = Vector3Add(b.position, Vector3Transform(local[i], mat));
    }
}

// Spherical coordinates -> 3D camera position.
// azimuth = angle around the Y axis, radius = distance, height = Y height
inline Vector3 OrbitCameraPosition(Vector3 center, float radius, float height, float azimuthDeg) {
    float rad = azimuthDeg * DEG2RAD;
    return {
        center.x + radius * std::sin(rad),
        height,
        center.z + radius * std::cos(rad)
    };
}

// Two angles -> a unit-length light direction vector (azimuth around Y, elevation above horizon)
inline Vector3 LightDirection(float azimuthDeg, float elevationDeg) {
    float az = azimuthDeg * DEG2RAD;
    float el = elevationDeg * DEG2RAD;
    Vector3 dir = {
        std::cos(el) * std::sin(az),
        std::sin(el),
        std::cos(el) * std::cos(az)
    };
    return Vector3Normalize(dir);
}
