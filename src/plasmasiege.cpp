#include "raylib.h"
#include "raymath.h"
#include <vector>
#include <cmath>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

struct Block { Vector3 pos; Vector3 size; Vector3 vel; Color col; bool isCore; bool destroyed; };
struct Shell { Vector3 pos; Vector3 vel; bool active; };
struct Spark { Vector3 pos; Vector3 vel; Color col; float life; };

Sound GenTone(float f1, float f2, float dur) {
    int rate = 22050, samples = (int)(rate * dur);
    short *data = (short *)MemAlloc(samples * sizeof(short));
    float phase = 0.0f;
    for (int i = 0; i < samples; i++) {
        float t = (float)i / samples;
        float freq = f1 + (f2 - f1) * t;
        phase += 6.283185f * freq / rate;
        data[i] = (short)(sinf(phase) * 12000.0f * (1.0f - t) * (1.0f - t));
    }
    Wave w = { (unsigned int)samples, (unsigned int)rate, 16, 1, data };
    Sound s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}

Camera3D cam = { { 0.0f, 7.5f, 18.0f }, { 0.0f, 5.0f, -12.0f }, { 0.0f, 1.0f, 0.0f }, 62.0f, CAMERA_PERSPECTIVE };
float aimYaw = 0.0f, aimPitch = 0.48f, aimPower = 26.0f, timeAcc = 0.0f;
int stage = 1, score = 0, shotsLeft = 5;
bool stageClear = false, outOfAmmo = false;

std::vector<Block> blocks;
std::vector<Spark> sparks;
Shell shell = { { 0, 0, 0 }, { 0, 0, 0 }, false };
Sound sfxFire, sfxBoom, sfxCore, sfxWin;

void SpawnSparks(Vector3 p, Color c, int count) {
    for (int i = 0; i < count; i++) {
        Vector3 v = { (float)GetRandomValue(-70, 70) * 0.1f, (float)GetRandomValue(15, 85) * 0.1f, (float)GetRandomValue(-70, 70) * 0.1f };
        sparks.push_back({ p, v, c, 0.55f });
    }
}

void BuildFortress(int stg) {
    blocks.clear(); sparks.clear(); shell.active = false;
    stageClear = false; outOfAmmo = false;
    shotsLeft = 4 + (stg % 2);
    float baseZ = -14.0f - (stg % 3) * 2.5f;
    int rows = 3 + (stg > 3 ? 1 : 0);
    int cols = 3;

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            float bx = (c - 1) * 3.1f + ((stg % 2 == 1 && r % 2 == 1) ? 0.5f : 0.0f);
            float by = 1.1f + r * 2.2f;
            bool core = (r == rows - 1 && c == 1) || (stg >= 2 && r == 1 && c == (stg % 3));
            Color col = core ? RED : ((r % 2 == 0) ? SKYBLUE : (Color){ 0, 220, 190, 255 });
            blocks.push_back({ { bx, by, baseZ }, { 2.4f, 2.0f, 2.4f }, { 0, 0, 0 }, col, core, false });
        }
    }
}

Vector3 GetLaunchVel() {
    float vx = sinf(aimYaw) * cosf(aimPitch) * aimPower;
    float vy = sinf(aimPitch) * aimPower;
    float vz = -cosf(aimYaw) * cosf(aimPitch) * aimPower;
    return { vx, vy, vz };
}

void Detonate(Vector3 hitPos, float radius, bool bigCore) {
    PlaySound(bigCore ? sfxCore : sfxBoom);
    SpawnSparks(hitPos, bigCore ? MAGENTA : GOLD, bigCore ? 32 : 18);
    for (auto &b : blocks) {
        if (b.destroyed) continue;
        float d = Vector3Distance(hitPos, b.pos);
        if (d < radius) {
            b.destroyed = true;
            score += b.isCore ? 500 : 120;
            if (b.isCore && !bigCore) {
                Detonate(b.pos, 6.2f, true); // Chain-reaction explosion!
            }
        }
    }
}

void UpdateFrame() {
    float dt = fminf(GetFrameTime(), 0.05f);
    timeAcc += dt;

    if (stageClear) {
        if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER)) {
            stage++;
            BuildFortress(stage);
        }
    } else if (outOfAmmo) {
        if (IsKeyPressed(KEY_R)) BuildFortress(stage);
    } else {
        // Aim Controls
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  aimYaw   = Clamp(aimYaw - 0.85f * dt, -0.65f, 0.65f);
        if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) aimYaw   = Clamp(aimYaw + 0.85f * dt, -0.65f, 0.65f);
        if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    aimPitch = Clamp(aimPitch + 0.75f * dt, 0.15f, 1.15f);
        if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  aimPitch = Clamp(aimPitch - 0.75f * dt, 0.15f, 1.15f);
        if (IsKeyDown(KEY_E)) aimPower = Clamp(aimPower + 12.0f * dt, 16.0f, 38.0f);
        if (IsKeyDown(KEY_Q)) aimPower = Clamp(aimPower - 12.0f * dt, 16.0f, 38.0f);

        // Fire Plasma Shell
        if (IsKeyPressed(KEY_SPACE) && !shell.active && shotsLeft > 0) {
            shell.pos = { 0.0f, 1.4f, 10.5f };
            shell.vel = GetLaunchVel();
            shell.active = true;
            shotsLeft--;
            PlaySound(sfxFire);
        }
        if (IsKeyPressed(KEY_R)) BuildFortress(stage);
    }
    // Update Active Plasma Shell
    if (shell.active) {
        shell.vel.y -= 18.0f * dt;
        shell.pos = Vector3Add(shell.pos, Vector3Scale(shell.vel, dt));

        bool hit = false;
        for (auto &b : blocks) {
            if (b.destroyed) continue;
            if (fabsf(shell.pos.x - b.pos.x) < b.size.x * 0.58f &&
                fabsf(shell.pos.y - b.pos.y) < b.size.y * 0.58f &&
                fabsf(shell.pos.z - b.pos.z) < b.size.z * 0.58f) {
                Detonate(shell.pos, 3.6f, false);
                hit = true;
                break;
            }
        }
        if (!hit && shell.pos.y <= 0.3f) {
            Detonate(shell.pos, 2.8f, false);
            hit = true;
        }
        if (hit || shell.pos.z < -45.0f) shell.active = false;
    }

    // Simple Gravity Collapse for Unsupported Upper Blocks
    for (auto &b : blocks) {
        if (b.destroyed || b.pos.y <= 1.15f) continue;
        bool supported = false;
        for (auto &other : blocks) {
            if (&b == &other || other.destroyed) continue;
            if (fabsf(b.pos.x - other.pos.x) < 1.8f &&
                fabsf(b.pos.z - other.pos.z) < 1.8f &&
                other.pos.y < b.pos.y && (b.pos.y - other.pos.y) < 2.35f) {
                supported = true;
                break;
            }
        }
        if (!supported) {
            b.vel.y -= 16.0f * dt;
            b.pos.y += b.vel.y * dt;
            if (b.pos.y <= 1.1f) {
                b.pos.y = 1.1f;
                if (fabsf(b.vel.y) > 7.5f) {
                    b.destroyed = true;
                    score += b.isCore ? 500 : 120;
                    SpawnSparks(b.pos, b.col, 14);
                }
                b.vel.y = 0.0f;
            }
        }
    }

    // Update 3D Sparks
    for (int i = (int)sparks.size() - 1; i >= 0; i--) {
        sparks[i].pos = Vector3Add(sparks[i].pos, Vector3Scale(sparks[i].vel, dt));
        sparks[i].vel.y -= 14.0f * dt;
        sparks[i].life -= dt;
        if (sparks[i].life <= 0.0f) sparks.erase(sparks.begin() + i);
    }

    // Check Stage Win (All Red Cores Destroyed) or Ammo Loss
    if (!stageClear && !outOfAmmo && !shell.active) {
        int coresLeft = 0;
        for (auto &b : blocks) if (!b.destroyed && b.isCore) coresLeft++;
        if (coresLeft == 0) {
            stageClear = true;
            score += shotsLeft * 250;
            PlaySound(sfxWin);
        } else if (shotsLeft <= 0) {
            outOfAmmo = true;
        }
    }

    BeginDrawing();
    ClearBackground((Color){ 5, 6, 18, 255 });
    BeginMode3D(cam);
        DrawPlane((Vector3){ 0, 0, -5 }, (Vector2){ 46, 56 }, (Color){ 10, 14, 28, 255 });
        DrawGrid(24, 2.0f);

        // Plasma Artillery Cannon Base
        Vector3 muzzle = { 0.0f, 1.4f, 10.5f };
        Vector3 v0 = GetLaunchVel();
        Vector3 tip = Vector3Add(muzzle, Vector3Scale(Vector3Normalize(v0), 2.4f));
        DrawCylinder((Vector3){ 0.0f, 0.0f, 10.5f }, 1.2f, 1.4f, 1.2f, 12, SKYBLUE);
        DrawCylinderEx(muzzle, tip, 0.35f, 0.28f, 10, (Color){ 0, 255, 204, 255 });

        // Dotted Aim Trajectory Arc
        if (!shell.active && !stageClear && !outOfAmmo) {
            for (int step = 1; step <= 18; step++) {
                float t = step * 0.08f;
                Vector3 pt = {
                    muzzle.x + v0.x * t,
                    muzzle.y + v0.y * t - 0.5f * 18.0f * t * t,
                    muzzle.z + v0.z * t
                };
                if (pt.y < 0.1f) break;
                DrawSphere(pt, 0.14f, Fade(GOLD, 1.0f - step * 0.04f));
            }
        }

        // Fortress Blocks & Volatile Red Cores
        for (auto &b : blocks) {
            if (b.destroyed) continue;
            DrawCube(b.pos, b.size.x, b.size.y, b.size.z, Fade(b.col, 0.68f));
            DrawCubeWires(b.pos, b.size.x, b.size.y, b.size.z, b.isCore ? YELLOW : WHITE);
            if (b.isCore) {
                float pulse = 0.65f + sinf(timeAcc * 8.0f) * 0.12f;
                DrawSphere(b.pos, pulse, RED);
            }
        }

        if (shell.active) DrawSphere(shell.pos, 0.38f, (Color){ 0, 255, 204, 255 });
        for (auto &s : sparks) DrawCube(s.pos, 0.2f, 0.2f, 0.2f, Fade(s.col, s.life * 2.0f));
    EndMode3D();

    // Top HUD
    DrawRectangle(0, 0, 900, 42, Fade(BLACK, 0.75f));
    DrawText(TextFormat("PLASMASIEGE // STAGE %d   SHELLS: %d   POWER: %.0f   SCORE: %d", stage, shotsLeft, aimPower, score), 16, 12, 17, (Color){ 0, 255, 204, 255 });

    if (stageClear) {
        DrawRectangle(220, 180, 460, 150, Fade(BLACK, 0.88f));
        DrawRectangleLines(220, 180, 460, 150, GOLD);
        DrawText("FORTRESS OBLITERATED!", 295, 205, 22, GOLD);
        DrawText(TextFormat("AMMO BONUS: +%d PTS", shotsLeft * 250), 325, 245, 18, LIME);
        DrawText("PRESS [SPACE] FOR NEXT STAGE", 285, 285, 17, WHITE);
    } else if (outOfAmmo) {
        DrawRectangle(220, 180, 460, 150, Fade(BLACK, 0.88f));
        DrawRectangleLines(220, 180, 460, 150, RED);
        DrawText("OUT OF PLASMA SHELLS!", 300, 205, 22, RED);
        DrawText("DESTROY ALL RED REACTOR CORES!", 275, 245, 16, WHITE);
        DrawText("PRESS [R] TO RETRY STAGE", 315, 285, 17, GOLD);
    } else {
        DrawText("[WASD/Arrows] Aim Cannon  [Q/E] Power  [SPACE] Fire Plasma Shell  [R] Reset", 16, 494, 14, LIGHTGRAY);
    }
    EndDrawing();
}

int main() {
    InitWindow(900, 520, "CLASSIFIED // C++ 3D PLASMASIEGE");
    InitAudioDevice();
    sfxFire = GenTone(520.0f, 160.0f, 0.22f);
    sfxBoom = GenTone(160.0f, 45.0f, 0.35f);
    sfxCore = GenTone(240.0f, 35.0f, 0.55f);
    sfxWin  = GenTone(440.0f, 1180.0f, 0.42f);
    BuildFortress(stage);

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
