#include "raylib.h"
#include "raymath.h"
#include <vector>
#include <cmath>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

// Platform types: 0 = Normal, 1 = Moving, 2 = Spring Pad, 3 = Goal, 4 = Crumbling
struct Plat { Vector3 pos; Vector3 size; Color col; float moveAmp; float baseX; int type; float crumbleTimer; bool broken; };
struct Orb  { Vector3 pos; bool taken; };
struct Spark { Vector3 pos; Vector3 vel; Color col; float life; };
struct Laser { float y; float angle; float speed; float len; };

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

Camera3D cam = { { 0.0f, 2.2f, 8.5f }, { 0.0f, 2.2f, 0.0f }, { 0.0f, 1.0f, 0.0f }, 72.0f, CAMERA_PERSPECTIVE };
float yaw = -1.5708f, pitch = 0.0f, timeAcc = 0.0f, lavaY = -8.0f;
float dashCd = 0.0f, dashTime = 0.0f, coyote = 0.0f, towerTopY = 30.0f;
Vector3 vel = { 0, 0, 0 }, dashDir = { 0, 0, 0 };
int jumps = 0, level = 1, score = 0;
std::vector<Plat> plats;
std::vector<Orb> orbs;
std::vector<Spark> sparks;
std::vector<Laser> lasers;
Sound sfxJump, sfxDash, sfxOrb, sfxSpring, sfxWin, sfxHit;

void SpawnSparks(Vector3 p, Color c, int count) {
    for (int i = 0; i < count; i++) {
        Vector3 v = { (float)GetRandomValue(-55, 55) * 0.1f, (float)GetRandomValue(10, 65) * 0.1f, (float)GetRandomValue(-55, 55) * 0.1f };
        sparks.push_back({ p, v, c, 0.45f });
    }
}

void BuildTower(int lvl) {
    plats.clear(); orbs.clear(); sparks.clear(); lasers.clear();
    plats.push_back({ { 0.0f, 0.0f, 8.5f }, { 6.0f, 1.0f, 6.0f }, SKYBLUE, 0.0f, 0.0f, 0, 0.0f, false });
    float angle = 1.5708f, cy = 0.0f, radius = 8.8f;
    int steps = 16 + lvl * 4;
    for (int i = 0; i < steps; i++) {
        angle += 0.64f;
        cy += (i % 5 == 4) ? 2.5f : 1.65f;
        float px = cosf(angle) * radius;
        float pz = sinf(angle) * radius;
        float w = fmaxf(1.85f, 3.6f - lvl * 0.22f);
        int type = 0;
        float amp = 0.0f;
        Color col = (Color){ 0, 230, 200, 255 };

        if (i > 1 && i % 5 == 3) { type = 2; col = LIME; } // Spring Pad
        else if (i > 0 && i % 3 == 2) { type = 4; col = ORANGE; } // Crumbling Platform
        else if (i % 3 == 1) { type = 1; amp = 2.0f + lvl * 0.35f; col = MAGENTA; } // Fast Moving

        plats.push_back({ { px, cy, pz }, { w, 0.65f, w }, col, amp, px, type, 0.0f, false });
        if (i % 2 == 0) orbs.push_back({ { px, cy + 1.35f, pz }, false });

        // Add spinning laser sweepers every 5 steps
        if (i > 2 && i % 5 == 0) {
            float dir = (i % 10 == 0) ? 1.0f : -1.0f;
            lasers.push_back({ cy + 0.9f, (float)i, dir * (1.4f + lvl * 0.25f), 11.5f });
        }
    }
    angle += 0.65f; cy += 1.85f;
    float gx = cosf(angle) * radius, gz = sinf(angle) * radius;
    plats.push_back({ { gx, cy, gz }, { 5.0f, 1.0f, 5.0f }, GOLD, 0.0f, gx, 3, 0.0f, false });
    towerTopY = cy;
    cam.position = { 0.0f, 2.3f, 8.5f };
    vel = { 0, 0, 0 }; yaw = -1.5708f; pitch = 0.05f; jumps = 0; dashCd = 0.0f; dashTime = 0.0f;
    lavaY = -7.0f;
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
        dashTime = 0.18f; dashCd = 1.45f;
        dashDir = { cosf(yaw) * cosf(pitch), fmaxf(0.16f, sinf(pitch) * 0.55f), sinf(yaw) * cosf(pitch) };
        dashDir = Vector3Normalize(dashDir);
        PlaySound(sfxDash);
        SpawnSparks(cam.position, (Color){ 0, 255, 204, 255 }, 14);
    }

    if (dashTime > 0.0f) {
        dashTime -= dt;
        vel = Vector3Scale(dashDir, 21.5f);
        cam.fovy = Lerp(cam.fovy, 86.0f, 15.0f * dt);
    } else {
        cam.fovy = Lerp(cam.fovy, 72.0f, 10.0f * dt);
        Vector3 wish = { 0, 0, 0 };
        if (IsKeyDown(KEY_W)) wish = Vector3Add(wish, forward);
        if (IsKeyDown(KEY_S)) wish = Vector3Subtract(wish, forward);
        if (IsKeyDown(KEY_D)) wish = Vector3Add(wish, right);
        if (IsKeyDown(KEY_A)) wish = Vector3Subtract(wish, right);
        if (Vector3Length(wish) > 0.01f) wish = Vector3Normalize(wish);

        float accel = (coyote > 0.0f) ? 46.0f : 24.0f;
        vel.x = Lerp(vel.x, wish.x * 8.4f, fminf(1.0f, accel * dt));
        vel.z = Lerp(vel.z, wish.z * 8.4f, fminf(1.0f, accel * dt));

        // SINGLE JUMP ONLY (No Double-Jump!)
        if (IsKeyPressed(KEY_SPACE) && (coyote > 0.0f || jumps < 1)) {
            vel.y = 9.8f;
            jumps = 1; coyote = 0.0f;
            PlaySound(sfxJump);
            SpawnSparks({ cam.position.x, cam.position.y - 1.4f, cam.position.z }, SKYBLUE, 8);
        }
        vel.y -= 22.0f * dt;
    }
    cam.position.x += vel.x * dt;
    cam.position.y += vel.y * dt;
    cam.position.z += vel.z * dt;

    // Faster Rising Cyber-Void
    float lavaSpd = 1.25f + level * 0.30f;
    if (cam.position.y > 3.5f || lavaY > -6.5f) lavaY += lavaSpd * dt;
    if (lavaY < cam.position.y - 14.0f) lavaY = cam.position.y - 14.0f;

    // Update Crumbling Timers, Moving Platforms & Landing Checks
    for (auto &p : plats) {
        if (p.broken) continue;
        if (p.type == 4 && p.crumbleTimer > 0.0f) {
            p.crumbleTimer -= dt;
            if (p.crumbleTimer <= 0.0f) {
                p.broken = true;
                SpawnSparks(p.pos, ORANGE, 16);
                continue;
            }
        }
        if (p.type == 1 && p.moveAmp > 0.0f) {
            float prevX = p.pos.x;
            p.pos.x = p.baseX + sinf(timeAcc * 2.5f) * p.moveAmp;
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
            (cam.position.y - 1.6f) <= topY && (cam.position.y - 1.6f) >= topY - 0.7f) {
            cam.position.y = topY + 1.6f;
            jumps = 0;
            coyote = 0.13f;
            if (p.type == 4 && p.crumbleTimer == 0.0f) p.crumbleTimer = 0.75f;
            if (p.type == 2) {
                vel.y = 16.2f; jumps = 1; coyote = 0.0f;
                PlaySound(sfxSpring);
                SpawnSparks(p.pos, LIME, 18);
            } else {
                vel.y = 0.0f;
            }
            if (p.type == 3) {
                level++; score += 750;
                PlaySound(sfxWin);
                BuildTower(level);
                break;
            }
        }
    }

    // Spinning Laser Sweepers (Knockback Hazard)
    for (auto &l : lasers) {
        l.angle += l.speed * dt;
        Vector3 start = { 0.0f, l.y, 0.0f };
        Vector3 end   = { cosf(l.angle) * l.len, l.y, sinf(l.angle) * l.len };
        Vector3 playerMid = { cam.position.x, cam.position.y - 0.8f, cam.position.z };
        Vector3 ab = Vector3Subtract(end, start);
        float t = Clamp(Vector3DotProduct(Vector3Subtract(playerMid, start), ab) / Vector3DotProduct(ab, ab), 0.0f, 1.0f);
        Vector3 closest = Vector3Add(start, Vector3Scale(ab, t));
        if (Vector3Distance(playerMid, closest) < 0.75f && dashTime <= 0.0f) {
            Vector3 push = Vector3Normalize(Vector3Subtract(playerMid, closest));
            vel.x = push.x * 14.0f;
            vel.z = push.z * 14.0f;
            vel.y = 6.5f;
            jumps = 1;
            PlaySound(sfxHit);
            SpawnSparks(playerMid, RED, 16);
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

    // Fell into Rising Void or Reset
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
        // Central Cyber-Tower Core
        DrawCylinder((Vector3){ 0.0f, -10.0f, 0.0f }, 3.4f, 3.4f, towerTopY + 30.0f, 16, (Color){ 12, 20, 42, 255 });
        DrawCylinderWires((Vector3){ 0.0f, -10.0f, 0.0f }, 3.45f, 3.45f, towerTopY + 30.0f, 16, Fade((Color){ 0, 255, 204, 255 }, 0.35f));

        // Platforms (with Crumble Shake Effect)
        for (auto &p : plats) {
            if (p.broken) continue;
            Vector3 drawPos = p.pos;
            if (p.type == 4 && p.crumbleTimer > 0.0f) {
                drawPos.x += sinf(timeAcc * 65.0f) * 0.14f;
                drawPos.z += cosf(timeAcc * 65.0f) * 0.14f;
            }
            DrawCube(drawPos, p.size.x, p.size.y, p.size.z, Fade(p.col, 0.58f));
            DrawCubeWires(drawPos, p.size.x, p.size.y, p.size.z, p.type == 3 ? YELLOW : WHITE);
            if (p.type == 2) DrawCube((Vector3){ drawPos.x, drawPos.y + 0.4f, drawPos.z }, p.size.x * 0.55f, 0.2f, p.size.z * 0.55f, LIME);
        }

        // Spinning Laser Barriers
        for (auto &l : lasers) {
            Vector3 start = { 0.0f, l.y, 0.0f };
            Vector3 end   = { cosf(l.angle) * l.len, l.y, sinf(l.angle) * l.len };
            DrawCylinderEx(start, end, 0.16f, 0.16f, 8, RED);
            DrawCylinderEx(start, end, 0.28f, 0.28f, 8, Fade(MAROON, 0.4f));
        }

        // Data Orbs
        for (auto &o : orbs) {
            if (!o.taken) {
                Vector3 bob = { o.pos.x, o.pos.y + sinf(timeAcc * 4.5f) * 0.22f, o.pos.z };
                DrawCube(bob, 0.55f, 0.55f, 0.55f, GOLD);
                DrawCubeWires(bob, 0.65f, 0.65f, 0.65f, WHITE);
            }
        }

        for (auto &s : sparks) DrawCube(s.pos, 0.16f, 0.16f, 0.16f, Fade(s.col, s.life * 2.0f));

        // Rising Laser-Void Floor
        DrawCube((Vector3){ 0.0f, lavaY - 0.5f, 0.0f }, 48.0f, 1.0f, 48.0f, Fade((Color){ 255, 0, 85, 255 }, 0.52f));
        DrawGrid(32, 1.5f);
    EndMode3D();

    // Top HUD
    DrawRectangle(0, 0, 900, 42, Fade(BLACK, 0.72f));
    float pct = fmaxf(0.0f, fminf(100.0f, (cam.position.y / fmaxf(1.0f, towerTopY)) * 100.0f));
    DrawText(TextFormat("HARDCORE TOWER %d  |  HEIGHT: %.0f%%  |  SCORE: %d  |  JUMP: %d/1", level, pct, score, 1 - jumps), 16, 12, 17, SKYBLUE);

    float dashReady = fmaxf(0.0f, fminf(1.0f, 1.0f - (dashCd / 1.45f)));
    DrawRectangle(710, 12, 170, 18, (Color){ 25, 30, 45, 255 });
    DrawRectangle(710, 12, (int)(170 * dashReady), 18, dashReady >= 0.99f ? (Color){ 0, 255, 204, 255 } : ORANGE);
    DrawRectangleLines(710, 12, 170, 18, WHITE);
    DrawText(dashReady >= 0.99f ? "DASH READY" : "CHARGING", 745, 14, 12, BLACK);

    DrawCircleLines(450, 260, 4, Fade(WHITE, 0.6f));
    DrawText("[CLICK] Lock Mouse  [WASD] Move  [SPACE] Jump (1x)  [SHIFT/E] Air-Dash (Phases Lasers!)  [R] Reset", 16, 494, 14, LIGHTGRAY);
    EndDrawing();
}

int main() {
    InitWindow(900, 520, "CLASSIFIED // C++ 3D CYBER-CLIMB (HARDCORE)");
    InitAudioDevice();
    sfxJump   = GenTone(260.0f, 540.0f, 0.14f);
    sfxDash   = GenTone(780.0f, 220.0f, 0.18f);
    sfxOrb    = GenTone(660.0f, 1180.0f, 0.15f);
    sfxSpring = GenTone(300.0f, 980.0f, 0.26f);
    sfxWin    = GenTone(440.0f, 1320.0f, 0.45f);
    sfxHit    = GenTone(180.0f, 75.0f, 0.28f);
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
