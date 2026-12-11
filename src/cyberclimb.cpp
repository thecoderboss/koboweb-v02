#include "raylib.h"
#include "raymath.h"
#include <vector>
#include <cmath>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

// Platform types: 0 = Normal, 1 = Moving, 2 = Spring Pad, 3 = Goal
struct Plat { Vector3 pos; Vector3 size; Color col; float moveAmp; float baseX; int type; };
struct Orb  { Vector3 pos; bool taken; };
struct Spark { Vector3 pos; Vector3 vel; Color col; float life; };

Sound GenTone(float f1, float f2, float dur) {
    int rate = 22050, samples = (int)(rate * dur);
    short *data = (short *)MemAlloc(samples * sizeof(short));
    float phase = 0.0f;
    for (int i = 0; i < samples; i++) {
        float t = (float)i / samples;
        float freq = f1 + (f2 - f1) * t;
        phase += 6.283185f * freq / rate;
        float env = (1.0f - t) * (1.0f - t);
        data[i] = (short)(sinf(phase) * 12000.0f * env);
    }
    Wave w = { (unsigned int)samples, (unsigned int)rate, 16, 1, data };
    Sound s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}

Camera3D cam = { { 0.0f, 2.2f, 8.0f }, { 0.0f, 2.2f, 0.0f }, { 0.0f, 1.0f, 0.0f }, 72.0f, CAMERA_PERSPECTIVE };
float yaw = -1.5708f, pitch = 0.0f, timeAcc = 0.0f, lavaY = -10.0f;
float dashCd = 0.0f, dashTime = 0.0f, coyote = 0.0f, towerTopY = 30.0f;
Vector3 vel = { 0, 0, 0 }, dashDir = { 0, 0, 0 };
int jumps = 0, level = 1, score = 0;
std::vector<Plat> plats;
std::vector<Orb> orbs;
std::vector<Spark> sparks;
Sound sfxJump, sfxDash, sfxOrb, sfxSpring, sfxWin;

void SpawnSparks(Vector3 p, Color c, int count) {
    for (int i = 0; i < count; i++) {
        Vector3 v = { (float)GetRandomValue(-50, 50) * 0.1f, (float)GetRandomValue(10, 60) * 0.1f, (float)GetRandomValue(-50, 50) * 0.1f };
        sparks.push_back({ p, v, c, 0.45f });
    }
}

void BuildTower(int lvl) {
    plats.clear(); orbs.clear(); sparks.clear();
    plats.push_back({ { 0.0f, 0.0f, 8.5f }, { 6.5f, 1.0f, 6.5f }, SKYBLUE, 0.0f, 0.0f, 0 });
    float angle = 1.5708f, cy = 0.0f, radius = 8.5f;
    int steps = 14 + lvl * 3;
    for (int i = 0; i < steps; i++) {
        angle += 0.58f;
        cy += (i % 4 == 3) ? 2.4f : 1.55f;
        float px = cosf(angle) * radius;
        float pz = sinf(angle) * radius;
        float w = fmaxf(2.4f, 4.1f - lvl * 0.18f);
        int type = 0;
        float amp = 0.0f;
        Color col = (Color){ 0, 230, 200, 255 };
        if (i > 1 && i % 4 == 2) { type = 2; col = LIME; } // Spring Launch Pad
        else if (i % 3 == 1) { type = 1; amp = 1.6f + lvl * 0.25f; col = MAGENTA; } // Moving
        plats.push_back({ { px, cy, pz }, { w, 0.65f, w }, col, amp, px, type });
        if (i % 2 == 0) orbs.push_back({ { px, cy + 1.35f, pz }, false });
    }
    angle += 0.6f; cy += 1.8f;
    float gx = cosf(angle) * radius, gz = sinf(angle) * radius;
    plats.push_back({ { gx, cy, gz }, { 5.5f, 1.0f, 5.5f }, GOLD, 0.0f, gx, 3 });
    towerTopY = cy;
    cam.position = { 0.0f, 2.3f, 8.5f };
    vel = { 0, 0, 0 }; yaw = -1.5708f; pitch = 0.05f; jumps = 0; dashCd = 0.0f; dashTime = 0.0f;
    lavaY = -8.0f;
}

void UpdateFrame() {
    float dt = fminf(GetFrameTime(), 0.05f);
    timeAcc += dt;
    if (dashCd > 0.0f) dashCd -= dt;
    if (coyote > 0.0f) coyote -= dt;

    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && !IsCursorHidden()) DisableCursor();

    Vector2 md = GetMouseDelta();
    yaw  += md.x * 0.0028f;
    pitch = fmaxf(-1.35f, fminf(1.35f, pitch - md.y * 0.0028f));

    Vector3 forward = { cosf(yaw), 0.0f, sinf(yaw) };
    Vector3 right   = { -sinf(yaw), 0.0f, cosf(yaw) };

    // Air-Dash (SHIFT or E)
    if ((IsKeyPressed(KEY_LEFT_SHIFT) || IsKeyPressed(KEY_E)) && dashCd <= 0.0f && dashTime <= 0.0f) {
        dashTime = 0.18f; dashCd = 1.25f;
        dashDir = { cosf(yaw) * cosf(pitch), fmaxf(0.18f, sinf(pitch) * 0.6f), sinf(yaw) * cosf(pitch) };
        dashDir = Vector3Normalize(dashDir);
        PlaySound(sfxDash);
        SpawnSparks(cam.position, (Color){ 0, 255, 204, 255 }, 14);
    }

    if (dashTime > 0.0f) {
        dashTime -= dt;
        vel = Vector3Scale(dashDir, 22.0f);
        cam.fovy = Lerp(cam.fovy, 86.0f, 15.0f * dt);
    } else {
        cam.fovy = Lerp(cam.fovy, 72.0f, 10.0f * dt);
        Vector3 wish = { 0, 0, 0 };
        if (IsKeyDown(KEY_W)) wish = Vector3Add(wish, forward);
        if (IsKeyDown(KEY_S)) wish = Vector3Subtract(wish, forward);
        if (IsKeyDown(KEY_D)) wish = Vector3Add(wish, right);
        if (IsKeyDown(KEY_A)) wish = Vector3Subtract(wish, right);
        if (Vector3Length(wish) > 0.01f) wish = Vector3Normalize(wish);

        float accel = (coyote > 0.0f) ? 48.0f : 28.0f;
        vel.x = Lerp(vel.x, wish.x * 8.5f, fminf(1.0f, accel * dt));
        vel.z = Lerp(vel.z, wish.z * 8.5f, fminf(1.0f, accel * dt));

        if (IsKeyPressed(KEY_SPACE) && (coyote > 0.0f || jumps < 2)) {
            vel.y = (coyote > 0.0f || jumps == 0) ? 9.2f : 8.2f;
            if (coyote <= 0.0f && jumps == 0) jumps = 1;
            jumps++; coyote = 0.0f;
            PlaySound(sfxJump);
            SpawnSparks({ cam.position.x, cam.position.y - 1.4f, cam.position.z }, SKYBLUE, 8);
        }
        vel.y -= 21.5f * dt;
    }
    cam.position.x += vel.x * dt;
    cam.position.y += vel.y * dt;
    cam.position.z += vel.z * dt;

    // Rising Cyber-Lava chases the player up the spiral tower
    float lavaSpd = 0.85f + level * 0.22f;
    if (cam.position.y > 4.0f || lavaY > -7.5f) lavaY += lavaSpd * dt;
    if (lavaY < cam.position.y - 16.0f) lavaY = cam.position.y - 16.0f;

    // Platform Movement & Landing Checks
    for (auto &p : plats) {
        if (p.type == 1 && p.moveAmp > 0.0f) {
            float prevX = p.pos.x;
            p.pos.x = p.baseX + sinf(timeAcc * 2.2f) * p.moveAmp;
            if (fabsf(cam.position.x - p.pos.x) < p.size.x * 0.55f &&
                fabsf(cam.position.z - p.pos.z) < p.size.z * 0.55f &&
                fabsf((cam.position.y - 1.6f) - (p.pos.y + p.size.y * 0.5f)) < 0.35f) {
                cam.position.x += (p.pos.x - prevX);
            }
        }
        float topY = p.pos.y + p.size.y * 0.5f;
        if (vel.y <= 0.0f &&
            fabsf(cam.position.x - p.pos.x) < (p.size.x * 0.5f + 0.38f) &&
            fabsf(cam.position.z - p.pos.z) < (p.size.z * 0.5f + 0.38f) &&
            (cam.position.y - 1.6f) <= topY && (cam.position.y - 1.6f) >= topY - 0.7f) {
            cam.position.y = topY + 1.6f;
            jumps = 0;
            coyote = 0.14f;
            if (p.type == 2) {
                vel.y = 16.5f; jumps = 1; coyote = 0.0f;
                PlaySound(sfxSpring);
                SpawnSparks(p.pos, LIME, 18);
            } else {
                vel.y = 0.0f;
            }
            if (p.type == 3) {
                level++; score += 500;
                PlaySound(sfxWin);
                BuildTower(level);
                break;
            }
        }
    }

    // Collect 3D Data Orbs
    for (auto &o : orbs) {
        if (!o.taken && Vector3Distance(cam.position, o.pos) < 1.7f) {
            o.taken = true; score += 100;
            PlaySound(sfxOrb);
            SpawnSparks(o.pos, GOLD, 12);
        }
    }

    // Update 3D Sparks
    for (int i = (int)sparks.size() - 1; i >= 0; i--) {
        sparks[i].pos = Vector3Add(sparks[i].pos, Vector3Scale(sparks[i].vel, dt));
        sparks[i].vel.y -= 12.0f * dt;
        sparks[i].life -= dt;
        if (sparks[i].life <= 0.0f) sparks.erase(sparks.begin() + i);
    }

    // Touched Rising Laser-Void or Manual Reset
    if (cam.position.y - 1.4f < lavaY || IsKeyPressed(KEY_R)) {
        BuildTower(level);
    }

    cam.target = {
        cam.position.x + cosf(yaw) * cosf(pitch),
        cam.position.y + sinf(pitch),
        cam.position.z + sinf(yaw) * cosf(pitch)
    };

    BeginDrawing();
    ClearBackground((Color){ 5, 7, 18, 255 });
    BeginMode3D(cam);
        // Central Glowing Cyber-Tower Core & Rings
        DrawCylinder((Vector3){ 0.0f, -10.0f, 0.0f }, 3.4f, 3.4f, towerTopY + 30.0f, 16, (Color){ 12, 20, 42, 255 });
        DrawCylinderWires((Vector3){ 0.0f, -10.0f, 0.0f }, 3.45f, 3.45f, towerTopY + 30.0f, 16, Fade((Color){ 0, 255, 204, 255 }, 0.35f));
        for (float ry = 4.0f; ry < towerTopY + 10.0f; ry += 8.0f) {
            DrawCircle3D((Vector3){ 0.0f, ry, 0.0f }, 5.2f + sinf(timeAcc * 2.0f + ry) * 0.3f, (Vector3){ 1, 0, 0 }, 90.0f, Fade(SKYBLUE, 0.3f));
        }

        // Platforms
        for (auto &p : plats) {
            DrawCube(p.pos, p.size.x, p.size.y, p.size.z, Fade(p.col, 0.55f));
            DrawCubeWires(p.pos, p.size.x, p.size.y, p.size.z, p.type == 3 ? YELLOW : WHITE);
            if (p.type == 2) DrawCube((Vector3){ p.pos.x, p.pos.y + 0.4f, p.pos.z }, p.size.x * 0.55f, 0.2f, p.size.z * 0.55f, LIME);
        }

        // Data Orbs
        for (auto &o : orbs) {
            if (!o.taken) {
                Vector3 bob = { o.pos.x, o.pos.y + sinf(timeAcc * 4.5f) * 0.22f, o.pos.z };
                DrawCube(bob, 0.55f, 0.55f, 0.55f, GOLD);
                DrawCubeWires(bob, 0.65f, 0.65f, 0.65f, WHITE);
            }
        }

        // 3D Particles
        for (auto &s : sparks) DrawCube(s.pos, 0.16f, 0.16f, 0.16f, Fade(s.col, s.life * 2.0f));

        // Rising Laser-Void Floor
        DrawCube((Vector3){ 0.0f, lavaY - 0.5f, 0.0f }, 48.0f, 1.0f, 48.0f, Fade((Color){ 255, 0, 85, 255 }, 0.45f));
        DrawGrid(32, 1.5f);
    EndMode3D();

    // Top HUD & Dash Charge Bar
    DrawRectangle(0, 0, 900, 42, Fade(BLACK, 0.72f));
    float pct = fmaxf(0.0f, fminf(100.0f, (cam.position.y / fmaxf(1.0f, towerTopY)) * 100.0f));
    DrawText(TextFormat("TOWER %d  |  HEIGHT: %.0f%%  |  SCORE: %d  |  JUMPS: %d/2", level, pct, score, 2 - jumps), 16, 12, 17, SKYBLUE);

    float dashReady = fmaxf(0.0f, fminf(1.0f, 1.0f - (dashCd / 1.25f)));
    DrawRectangle(710, 12, 170, 18, (Color){ 25, 30, 45, 255 });
    DrawRectangle(710, 12, (int)(170 * dashReady), 18, dashReady >= 0.99f ? (Color){ 0, 255, 204, 255 } : ORANGE);
    DrawRectangleLines(710, 12, 170, 18, WHITE);
    DrawText(dashReady >= 0.99f ? "DASH READY" : "CHARGING", 745, 14, 12, BLACK);

    // Center Crosshair & Bottom Controls
    DrawCircleLines(450, 260, 4, Fade(WHITE, 0.6f));
    DrawText("[CLICK] Lock Mouse  [WASD] Move  [SPACE] Double-Jump  [SHIFT/E] Air-Dash  [R] Reset", 16, 494, 14, LIGHTGRAY);
    EndDrawing();
}

int main() {
    InitWindow(900, 520, "CLASSIFIED // C++ 3D CYBER-CLIMB");
    InitAudioDevice();
    sfxJump   = GenTone(260.0f, 540.0f, 0.14f);
    sfxDash   = GenTone(780.0f, 220.0f, 0.18f);
    sfxOrb    = GenTone(660.0f, 1180.0f, 0.15f);
    sfxSpring = GenTone(300.0f, 980.0f, 0.26f);
    sfxWin    = GenTone(440.0f, 1320.0f, 0.45f);
    DisableCursor();
    BuildTower(level);

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop(UpdateFrame, 0, 1);
#else
    SetTargetFPS(60);
    while (!WindowShouldClose()) UpdateFrame();
#endif
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
