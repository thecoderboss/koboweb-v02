#include "raylib.h"
#include <vector>
#include <cmath>

struct Plat { Vector3 pos; Vector3 size; Color col; float moveAmp; float baseX; bool goal; };
struct Orb  { Vector3 pos; bool taken; };

int main() {
    InitWindow(900, 520, "CLASSIFIED // C++ 3D CYBER-CLIMB");
    SetTargetFPS(60);
    DisableCursor();

    Camera3D cam = { { 0.0f, 2.2f, 0.0f }, { 0.0f, 2.2f, -5.0f }, { 0.0f, 1.0f, 0.0f }, 70.0f, CAMERA_PERSPECTIVE };
    float yaw = -1.5708f, pitch = 0.0f;
    Vector3 vel = { 0, 0, 0 };
    int jumps = 0, level = 1, score = 0;
    float timeAcc = 0.0f;

    std::vector<Plat> plats;
    std::vector<Orb> orbs;

    auto buildTower = [&](int lvl) {
        plats.clear(); orbs.clear();
        plats.push_back({ { 0.0f, 0.0f, 0.0f }, { 6.0f, 1.0f, 6.0f }, SKYBLUE, 0.0f, 0.0f, false });
        float cx = 0.0f, cy = 0.0f, cz = -5.5f;
        int steps = 10 + lvl * 2;
        for (int i = 0; i < steps; i++) {
            cx += (float)GetRandomValue(-3, 3);
            cy += 1.45f;
            cz -= (float)GetRandomValue(4, 6);
            float w = fmaxf(2.2f, 4.2f - lvl * 0.25f);
            float amp = (i % 3 == 2) ? (1.8f + lvl * 0.3f) : 0.0f;
            Color c = (amp > 0.0f) ? MAGENTA : (Color){ 0, 220, 190, 255 };
            plats.push_back({ { cx, cy, cz }, { w, 0.7f, w }, c, amp, cx, false });
            if (i % 2 == 1) orbs.push_back({ { cx, cy + 1.3f, cz }, false });
        }
        plats.push_back({ { cx, cy + 1.6f, cz - 5.5f }, { 5.0f, 1.0f, 5.0f }, GOLD, 0.0f, cx, true });
        cam.position = { 0.0f, 2.2f, 0.0f };
        vel = { 0, 0, 0 }; yaw = -1.5708f; pitch = 0.0f; jumps = 0;
    };

    buildTower(level);

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        timeAcc += dt;

        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && !IsCursorHidden()) DisableCursor();

        // Mouse Look
        Vector2 md = GetMouseDelta();
        yaw   += md.x * 0.003f;
        pitch  = fmaxf(-1.3f, fminf(1.3f, pitch - md.y * 0.003f));

        Vector3 forward = { cosf(yaw), 0.0f, sinf(yaw) };
        Vector3 right   = { -sinf(yaw), 0.0f, cosf(yaw) };

        float moveSpd = 7.5f;
        vel.x = 0.0f; vel.z = 0.0f;
        if (IsKeyDown(KEY_W)) { vel.x += forward.x * moveSpd; vel.z += forward.z * moveSpd; }
        if (IsKeyDown(KEY_S)) { vel.x -= forward.x * moveSpd; vel.z -= forward.z * moveSpd; }
        if (IsKeyDown(KEY_D)) { vel.x += right.x * moveSpd;   vel.z += right.z * moveSpd; }
        if (IsKeyDown(KEY_A)) { vel.x -= right.x * moveSpd;   vel.z -= right.z * moveSpd; }

        if (IsKeyPressed(KEY_SPACE) && jumps < 2) {
            vel.y = (jumps == 0) ? 8.8f : 7.8f;
            jumps++;
        }

        vel.y -= 21.0f * dt; // Gravity
        cam.position.x += vel.x * dt;
        cam.position.y += vel.y * dt;
        cam.position.z += vel.z * dt;

        // Update Moving Platforms & Check Landings
        bool grounded = false;
        for (auto &p : plats) {
            if (p.moveAmp > 0.0f) {
                float prevX = p.pos.x;
                p.pos.x = p.baseX + sinf(timeAcc * 2.0f) * p.moveAmp;
                if (fabsf(cam.position.x - p.pos.x) < p.size.x * 0.55f &&
                    fabsf(cam.position.z - p.pos.z) < p.size.z * 0.55f &&
                    fabsf((cam.position.y - 1.6f) - (p.pos.y + p.size.y * 0.5f)) < 0.35f) {
                    cam.position.x += (p.pos.x - prevX);
                }
            }
            float topY = p.pos.y + p.size.y * 0.5f;
            if (vel.y <= 0.0f &&
                fabsf(cam.position.x - p.pos.x) < (p.size.x * 0.5f + 0.35f) &&
                fabsf(cam.position.z - p.pos.z) < (p.size.z * 0.5f + 0.35f) &&
                (cam.position.y - 1.6f) <= topY && (cam.position.y - 1.6f) >= topY - 0.65f) {
                cam.position.y = topY + 1.6f;
                vel.y = 0.0f;
                jumps = 0;
                grounded = true;
                if (p.goal) {
                    level++; score += 500;
                    buildTower(level);
                    break;
                }
            }
        }
        (void)grounded;

        // Collect 3D Data Orbs
        for (auto &o : orbs) {
            if (!o.taken && Vector3Distance(cam.position, o.pos) < 1.6f) {
                o.taken = true; score += 100;
            }
        }

        // Fell into the Void
        if (cam.position.y < -12.0f || IsKeyPressed(KEY_R)) {
            buildTower(level);
        }

        cam.target = {
            cam.position.x + cosf(yaw) * cosf(pitch),
            cam.position.y + sinf(pitch),
            cam.position.z + sinf(yaw) * cosf(pitch)
        };

        BeginDrawing();
        ClearBackground((Color){ 6, 8, 20, 255 });
        BeginMode3D(cam);
            DrawGrid(80, 3.0f);
            for (auto &p : plats) {
                DrawCube(p.pos, p.size.x, p.size.y, p.size.z, Fade(p.col, 0.45f));
                DrawCubeWires(p.pos, p.size.x, p.size.y, p.size.z, p.goal ? YELLOW : WHITE);
            }
            for (auto &o : orbs) {
                if (!o.taken) {
                    Vector3 bob = { o.pos.x, o.pos.y + sinf(timeAcc * 4.0f) * 0.2f, o.pos.z };
                    DrawCube(bob, 0.55f, 0.55f, 0.55f, GOLD);
                    DrawCubeWires(bob, 0.6f, 0.6f, 0.6f, WHITE);
                }
            }
        EndMode3D();

        DrawRectangle(0, 0, 900, 38, Fade(BLACK, 0.65f));
        DrawText(TextFormat("C++ 3D PARKOUR // TOWER %d   SCORE: %d   JUMPS: %d/2", level, score, 2 - jumps), 16, 10, 18, SKYBLUE);
        DrawText("[CLICK] Lock Mouse  [WASD] Move  [SPACE] Double-Jump  [R] Reset", 16, 492, 15, LIGHTGRAY);
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
