#pragma once
#include "raylib.h"

// A single rigid block in the tower simulation
struct Block {
    Vector3 position;                   // Center of the block in world space
    Vector3 size;                       // Width (X), Height (Y), Depth (Z)
    Vector3 rotation = {0, 0, 0};       // Pitch (X), Yaw (Y), Roll (Z) in degrees
    Color color;
    Vector3 velocity = {0, 0, 0};       // Linear velocity (m/s)
    Vector3 angularVelocity = {0, 0, 0};// Spin speed (degrees/sec)
    float mass = 1.0f;                  // Mass in kg
};
