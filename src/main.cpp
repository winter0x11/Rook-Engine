#include "raylib.h"
#include "raymath.h"
#include "rlgl.h" // Raylib's friendly OpenGL helper (let push/pop matrices easily)
#include <cmath>
#include <vector>

#include "gui.hpp"
#include "block.hpp"
#include "math_utils.hpp"
#include "physics.hpp"

int main() {
    // 1. Open the game window
    const int screenWidth = 1280;
    const int screenHeight = 720;
    SetConfigFlags(FLAG_MSAA_4X_HINT); // 4x anti-aliasing for smooth edges
    InitWindow(screenWidth, screenHeight, "Rook Engine");
    SetTargetFPS(60); // Lock simulation to a smooth 60 FPS

    // 2. Set up our Orbit Camera parameters (matching the screenshot)
    Vector3 orbitPoint = { 0.0f, 4.225f, 0.0f }; // Center point the camera stares at
    float radius = 13.598f;                      // How far the camera is from the center
    float height = 10.600f;                      // Camera height above ground
    float frequency = 0.300f;                    // How fast the camera spins when playing
    float azimuth = 45.0f;                       // Current camera angle in degrees
    bool play = true;                            // True = auto spin camera, False = paused
    bool showGrid = true;                        // Toggle the 3D grid floor on/off

    // Directional light angles (controls the dynamic shadow on the ground)
    float lightAzimuth = 124.335f;
    float lightElevation = 52.488f;

    // Physics settings (exposed to the GUI sliders)
    PhysicsParams phys;

    // Raylib's 3D Camera structure
    Camera3D camera{};
    camera.target = orbitPoint;
    camera.up = Vector3{ 0.0f, 1.0f, 0.0f }; // Y is up in 3D space
    camera.fovy = 45.0f;                     // Field of view in degrees
    camera.projection = CAMERA_PERSPECTIVE;

    // 3. Define the 5 stacked blocks in the tower with different weights (mass in kg)
    // They start twisted in the air so when they crash down, their corners deflect each other into a dynamic scramble!
    const std::vector<float> initialYaws = { 0.0f, 18.0f, -14.0f, 25.0f, -6.0f };
    std::vector<Block> tower = {
        { { 0.0f,  4.0f, 0.0f }, { 2.6f, 1.7f, 2.6f }, { 0.0f,   0.0f, 0.0f }, Color{ 175, 110,  55, 255 }, {0,0,0}, {0,0,0}, 10.0f }, // 10.0 kg (heavy base)
        { { 0.0f,  7.0f, 0.0f }, { 2.6f, 1.7f, 2.6f }, { 0.0f,  18.0f, 0.0f }, Color{ 165, 105,  50, 255 }, {0,0,0}, {0,0,0},  5.0f }, //  5.0 kg
        { { 0.0f, 10.0f, 0.0f }, { 2.6f, 1.7f, 2.6f }, { 0.0f, -14.0f, 0.0f }, Color{ 180, 115,  60, 255 }, {0,0,0}, {0,0,0},  2.5f }, //  2.5 kg
        { { 0.0f, 13.0f, 0.0f }, { 2.6f, 1.7f, 2.6f }, { 0.0f,  25.0f, 0.0f }, Color{ 160, 100,  45, 255 }, {0,0,0}, {0,0,0},  1.2f }, //  1.2 kg
        { { 0.0f, 16.0f, 0.0f }, { 2.6f, 1.7f, 2.6f }, { 0.0f,  -6.0f, 0.0f }, Color{ 185, 120,  65, 255 }, {0,0,0}, {0,0,0},  0.5f }  //  0.5 kg (light top)
    };

    // Beautiful teal floor color from your screenshot
    Color tealFloor = { 15, 100, 110, 255 };

    // Track mouse dragging for manual camera rotation
    bool isDraggingMouse = false;
    float lastMouseX = 0.0f;

    // Helper lambda to reset blocks up in the air
    auto restartFall = [&tower, &initialYaws]() {
        for (size_t i = 0; i < tower.size(); i++) {
            tower[i].position = { 0.0f, 4.0f + (float)i * 3.0f, 0.0f };
            tower[i].velocity = { 0.0f, 0.0f, 0.0f };
            tower[i].rotation = { 0.0f, initialYaws[i], 0.0f };
            tower[i].angularVelocity = { 0.0f, 0.0f, 0.0f };
        }
    };

    // -------------------------------------------------------------
    // Main Game / Engine Loop (Runs 60 times every second)
    // -------------------------------------------------------------
    while (!WindowShouldClose()) {
        float dt = std::min(GetFrameTime(), 0.05f); // Seconds since last frame (clamped)

        // --- Step A: Physics simulation (see physics.cpp) ---
        if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_R)) {
            restartFall();
        }
        StepPhysics(tower, dt, phys);

        // --- Step B: Update Camera Position (see math_utils.hpp) ---
        if (play) {
            azimuth += frequency * 360.0f * dt;
            if (azimuth >= 360.0f) azimuth -= 360.0f;
        }

        // Allow manual mouse dragging when the user isn't clicking a GUI button
        Vector2 mouse = GetMousePosition();
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !gui::IsMouseBusy()) {
            isDraggingMouse = true;
            lastMouseX = mouse.x;
        }
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            isDraggingMouse = false;
        }
        if (isDraggingMouse && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            float dx = mouse.x - lastMouseX;
            lastMouseX = mouse.x;
            azimuth -= dx * 0.4f; // Rotate based on mouse drag speed
        }

        camera.position = OrbitCameraPosition(orbitPoint, radius, height, azimuth);
        camera.target = orbitPoint;

        Vector3 lightDir = LightDirection(lightAzimuth, lightElevation);

        // --- Step C: Start Drawing ---
        BeginDrawing();
            // Clear screen to dark charcoal/slate
            ClearBackground(Color{ 8, 12, 18, 255 });

            // ---------------------------------------------------------
            // 3D Rendering Pass
            // ---------------------------------------------------------
            BeginMode3D(camera);

                // 1. Draw the Teal Ground Floor
                DrawPlane(Vector3{ 0.0f, 0.0f, 0.0f }, Vector2{ 50.0f, 50.0f }, tealFloor);

                // 2. Draw Dynamic Ground Shadows (Flush with floor, no 3D tilt clipping)
                Color shadowColor = Color{ 5, 45, 50, 190 }; // Dark silhouette on the teal floor

                for (const auto& block : tower) {
                    rlPushMatrix();
                        float shadowX = block.position.x - lightDir.x * (block.position.y * 0.6f);
                        float shadowZ = block.position.z - lightDir.z * (block.position.y * 0.6f);

                        rlTranslatef(shadowX, 0.002f, shadowZ);
                        // Rotate only around Y (yaw) so the planar shadow remains flush with the floor
                        rlRotatef(block.rotation.y, 0.0f, 1.0f, 0.0f);

                        // Draw flattened shadow box right on the floor
                        DrawCube(Vector3{ 0.0f, 0.0f, 0.0f }, block.size.x, 0.005f, block.size.z, shadowColor);
                    rlPopMatrix();
                }

                // 3. Draw the 5 Stacked Blocks
                for (const auto& block : tower) {
                    rlPushMatrix();
                        rlTranslatef(block.position.x, block.position.y, block.position.z);
                        // Exact matrix matching our physical corners
                        Matrix rotMat = MatrixRotateXYZ(Vector3{ block.rotation.x * DEG2RAD, block.rotation.y * DEG2RAD, block.rotation.z * DEG2RAD });
                        rlMultMatrixf(MatrixToFloat(rotMat));

                        // Draw the solid block
                        DrawCube(Vector3{ 0.0f, 0.0f, 0.0f }, block.size.x, block.size.y, block.size.z, block.color);

                        // Draw slightly darker outlines for that clean architectural look
                        DrawCubeWires(Vector3{ 0.0f, 0.0f, 0.0f }, block.size.x, block.size.y, block.size.z, Color{ 70, 40, 20, 180 });
                    rlPopMatrix();
                }

                // 4. Draw the 3D Grid floor (if enabled)
                if (showGrid) {
                    DrawGrid(25, 1.0f);
                }

            EndMode3D();

            // ---------------------------------------------------------
            // 2D Immediate-Mode GUI Pass (Drawn on top of 3D)
            // ---------------------------------------------------------
            gui::Begin("Point orbit GUI", 15.0f, 15.0f, 240.0f);
                if (gui::Button("Restart Fall")) {
                    restartFall();
                }
                gui::Checkbox("Play", &play);
                gui::Checkbox("Show grid", &showGrid);
                gui::SliderFloat("gravity", &phys.gravity, 0.0f, 30.0f);
                gui::SliderFloat("bounciness", &phys.restitution, 0.0f, 0.8f);
                gui::SliderFloat("air drag", &phys.airDrag, 0.0f, 2.0f);
                gui::SliderFloat("radius", &radius, 1.0f, 35.0f);
                gui::SliderFloat("frequency", &frequency, 0.0f, 2.0f);
                gui::SliderFloat("height", &height, -5.0f, 30.0f);
                gui::DragFloat3("orbit point", &orbitPoint.x, &orbitPoint.y, &orbitPoint.z, -20.0f, 20.0f);
                gui::SliderFloat("Direction...", &lightAzimuth, 0.0f, 360.0f);
                gui::SliderFloat("Direction...", &lightElevation, 10.0f, 85.0f);
            gui::End();

            // Quick reminder of interactive controls
            DrawText("Click 'Restart Fall' or press SPACE / R to drop blocks", 15, screenHeight - 25, 14, Color{ 180, 200, 220, 180 });

        EndDrawing();
    }

    // 4. Cleanup when window closes
    CloseWindow();
    return 0;
}
