#include "raylib.h"
#include "raymath.h"
#include <vector>
#include <cmath>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

struct Gate  { float z; float holeX; float width; bool isBoost; bool passed; };
struct Spark { Vector3 pos; Vector3 vel; Color col; float life; };
struct Racer { float x; float z; float speed; float laneOffset; Color col; };

Sound GenTone(float f1, float f2, float dur) {
    int rate = 22050, samples = (int)(rate * dur);
    short *data = (short *)MemAlloc(samples * sizeof(short));
    float phase = 0.0f;
    for (int i = 0; i < samples; i++) {
        float t = (float)i / samples;
        float freq = f1 + (f2 - f1) * t;
        phase += 6.283185f * freq / rate;
        data[i] = (short)(sinf(phase) * 11000.0f * (1.0f - t) * (1.0f - t));
    }
    Wave w = { (unsigned int)samples, (unsigned int)rate, 16, 1, data };
    Sound s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}

Camera3D cam = { { 0.0f, 3.2f, 6.0f }, { 0.0f, 1.2f, -12.0f }, { 0.0f, 1.0f, 0.0f }, 75.0f, CAMERA_PERSPECTIVE };
float shipX = 0.0f, shipVX = 0.0f, distZ = 0.0f, speed = 32.0f, boostTimer = 0.0f, energy = 100.0f;
float rollAngle = 0.0f, timeAcc = 0.0f, hitFlash = 0.0f;
int score = 0, shield = 5; // Increased starting shields from 3 to 5
bool crashed = false;

std::vector<Gate> gates;
std::vector<Spark> sparks;
std::vector<Racer> rivals;
Sound sfxBoost, sfxCrash, sfxPass;

float TrackCenterX(float z) {
    return sinf(z * 0.018f) * 9.0f + cosf(z * 0.007f) * 5.0f;
}

void SpawnSparks(Vector3 p, Color c, int count) {
    for (int i = 0; i < count; i++) {
        Vector3 v = { (float)GetRandomValue(-60, 60) * 0.1f, (float)GetRandomValue(10, 60) * 0.1f, (float)GetRandomValue(-20, 60) * 0.1f };
        sparks.push_back({ p, v, c, 0.4f });
    }
}

void ResetRace() {
    shipX = 0.0f; shipVX = 0.0f; distZ = 0.0f; speed = 32.0f;
    boostTimer = 0.0f; energy = 100.0f; shield = 5; score = 0; crashed = false;
    gates.clear(); sparks.clear(); rivals.clear();

    Color rCols[4] = { RED, GOLD, LIME, PURPLE };
    for (int i = 0; i < 4; i++) {
        // Slightly slower rival base speeds
        rivals.push_back({ (i - 1.5f) * 3.5f, -12.0f - i * 14.0f, 34.0f + i * 1.8f, (i - 1.5f) * 3.8f, rCols[i] });
    }

    for (int i = 1; i <= 18; i++) {
        float gz = -i * 26.0f;
        float cx = TrackCenterX(gz);
        bool boost = (i % 3 == 0);
        // Wider gates (4.4f for boost, 5.4f for normal) and slightly tighter center variance (-4 to 4)
        gates.push_back({ gz, cx + (float)GetRandomValue(-4, 4), boost ? 4.4f : 5.4f, boost, false });
    }
}

void UpdateFrame() {
    float dt = fminf(GetFrameTime(), 0.05f);
    timeAcc += dt;
    if (hitFlash > 0.0f) hitFlash = fmaxf(0.0f, hitFlash - dt * 2.5f);

    if (crashed) {
        if (IsKeyPressed(KEY_R)) ResetRace();
    } else {
        float steer = 0.0f;
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  steer -= 1.0f;
        if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) steer += 1.0f;

        shipVX = Lerp(shipVX, steer * 24.0f, 12.0f * dt);
        shipX += shipVX * dt;
        rollAngle = Lerp(rollAngle, -steer * 26.0f, 10.0f * dt);

        if ((IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_LEFT_SHIFT)) && energy > 5.0f) {
            boostTimer = 0.15f;
            energy = fmaxf(0.0f, energy - 30.0f * dt); // Slower energy drain
        } else {
            energy = fminf(100.0f, energy + 20.0f * dt); // Faster energy recharge
        }

        if (boostTimer > 0.0f) boostTimer -= dt;
        // Slightly lower base speed and gentler acceleration over distance
        float baseSpd = 32.0f + fminf(35.0f, -distZ * 0.010f);
        float targetSpd = (boostTimer > 0.0f) ? baseSpd * 1.42f : baseSpd;
        speed = Lerp(speed, targetSpd, 8.0f * dt);
        cam.fovy = Lerp(cam.fovy, (boostTimer > 0.0f) ? 92.0f : 75.0f, 10.0f * dt);

        distZ -= speed * dt;
        score = (int)(-distZ * 0.5f);

        float center = TrackCenterX(distZ);
        if (fabsf(shipX - center) > 10.5f) {
            shipX = center + ((shipX > center) ? 10.5f : -10.5f);
            shipVX *= -0.4f;
        }

        for (auto &g : gates) {
            if (!g.passed && g.z >= distZ - 1.2f) {
                g.passed = true;
                float diff = fabsf(shipX - g.holeX);
                if (g.isBoost) {
                    if (diff < g.width * 0.70f) { // Slightly more forgiving boost hit radius
                        boostTimer = 1.1f;
                        energy = fminf(100.0f, energy + 30.0f);
                        score += 250;
                        PlaySound(sfxBoost);
                        SpawnSparks({ shipX, 0.8f, distZ }, (Color){ 0, 255, 204, 255 }, 16);
                    }
                } else {
                    if (diff < g.width * 0.62f) { // More forgiving normal gate hit radius
                        score += 100;
                        PlaySound(sfxPass);
                    } else {
                        shield--;
                        hitFlash = 0.85f;
                        speed *= 0.75f; // Less punishing speed penalty on hit
                        PlaySound(sfxCrash);
                        SpawnSparks({ shipX, 1.0f, distZ }, RED, 20);
                        if (shield <= 0) crashed = true;
                    }
                }
            }
            if (g.z > distZ + 14.0f) {
                g.z -= 18.0f * 26.0f;
                g.holeX = TrackCenterX(g.z) + (float)GetRandomValue(-5, 5);
                g.passed = false;
            }
        }
    }
    // Update AI Rival Hovercrafts
    int rank = 1;
    if (!crashed) {
        for (int i = 0; i < (int)rivals.size(); i++) {
            auto &rv = rivals[i];
            float targetX = TrackCenterX(rv.z) + rv.laneOffset + sinf(timeAcc * 1.8f + i) * 2.2f;
            rv.x = Lerp(rv.x, targetX, 4.5f * dt);

            float gap = distZ - rv.z;
            // Gentler rubber-banding so rivals don't slingshot past too aggressively
            float rubber = (gap > 45.0f) ? -5.0f : ((gap < -25.0f) ? 5.0f : 0.0f);
            rv.z -= (rv.speed + rubber) * dt;

            if (rv.z < distZ) rank++;

            if (fabsf(rv.z - distZ) < 2.6f && fabsf(rv.x - shipX) < 1.8f) {
                float pushDir = (shipX >= rv.x) ? 1.0f : -1.0f;
                shipVX += pushDir * 12.0f; // Reduced knockback force from 18.0f
                rv.x -= pushDir * 0.8f;
                PlaySound(sfxCrash);
                SpawnSparks({ (shipX + rv.x) * 0.5f, 0.9f, distZ }, GOLD, 10);
            }
        }
    }
// Update 3D Sparks
    for (int i = (int)sparks.size() - 1; i >= 0; i--) {
        sparks[i].pos = Vector3Add(sparks[i].pos, Vector3Scale(sparks[i].vel, dt));
        sparks[i].vel.y -= 12.0f * dt;
        sparks[i].life -= dt;
        if (sparks[i].life <= 0.0f) sparks.erase(sparks.begin() + i);
    }

    cam.position = { shipX * 0.85f, 3.3f, distZ + 6.5f };
    cam.target   = { shipX, 1.3f, distZ - 14.0f };

    BeginDrawing();
    ClearBackground((Color){ 4, 3, 14, 255 });
    BeginMode3D(cam);
        // Curved Neon Highway Ribbon Segments
        float startSeg = floorf(distZ / 4.0f) * 4.0f + 8.0f;
        for (int i = 0; i < 65; i++) {
            float z1 = startSeg - i * 4.0f;
            float z2 = z1 - 4.0f;
            float x1 = TrackCenterX(z1);
            float x2 = TrackCenterX(z2);
            Color edgeCol = (i % 2 == 0) ? (Color){ 0, 255, 204, 255 } : MAGENTA;
            DrawLine3D((Vector3){ x1 - 11.0f, 0.0f, z1 }, (Vector3){ x2 - 11.0f, 0.0f, z2 }, edgeCol);
            DrawLine3D((Vector3){ x1 + 11.0f, 0.0f, z1 }, (Vector3){ x2 + 11.0f, 0.0f, z2 }, edgeCol);
            DrawLine3D((Vector3){ x1 - 11.0f, 0.0f, z1 }, (Vector3){ x1 + 11.0f, 0.0f, z1 }, Fade(SKYBLUE, 0.25f));
        }

        // Boost Strips & Laser Gates (Automatically uses the wider g.width from Chunk 1)
        for (auto &g : gates) {
            if (g.isBoost) {
                DrawCube((Vector3){ g.holeX, 0.08f, g.z }, g.width, 0.12f, 4.5f, Fade((Color){ 0, 255, 204, 255 }, 0.75f));
                DrawCubeWires((Vector3){ g.holeX, 0.08f, g.z }, g.width, 0.14f, 4.5f, WHITE);
            } else {
                float cx = TrackCenterX(g.z);
                float leftW = (g.holeX - g.width * 0.5f) - (cx - 11.0f);
                float rightW = (cx + 11.0f) - (g.holeX + g.width * 0.5f);
                if (leftW > 0.2f) {
                    DrawCube((Vector3){ (cx - 11.0f) + leftW * 0.5f, 1.4f, g.z }, leftW, 2.8f, 0.8f, Fade(RED, 0.65f));
                    DrawCubeWires((Vector3){ (cx - 11.0f) + leftW * 0.5f, 1.4f, g.z }, leftW, 2.8f, 0.8f, GOLD);
                }
                if (rightW > 0.2f) {
                    DrawCube((Vector3){ (cx + 11.0f) - rightW * 0.5f, 1.4f, g.z }, rightW, 2.8f, 0.8f, Fade(RED, 0.65f));
                    DrawCubeWires((Vector3){ (cx + 11.0f) - rightW * 0.5f, 1.4f, g.z }, rightW, 2.8f, 0.8f, GOLD);
                }
            }
        }

        // Player Banking Hovercraft
        float hoverY = 0.75f + sinf(timeAcc * 10.0f) * 0.08f;
        Vector3 shipPos = { shipX, hoverY, distZ };
        DrawCube(shipPos, 1.5f, 0.45f, 2.8f, SKYBLUE);
        DrawCubeWires(shipPos, 1.55f, 0.5f, 2.85f, WHITE);
        DrawCube((Vector3){ shipX - 1.1f, hoverY - 0.05f, distZ + 0.4f }, 0.8f, 0.2f, 1.4f, MAGENTA);
        DrawCube((Vector3){ shipX + 1.1f, hoverY - 0.05f, distZ + 0.4f }, 0.8f, 0.2f, 1.4f, MAGENTA);
        float flameLen = (boostTimer > 0.0f) ? 2.2f : 0.9f;
        DrawCylinderEx((Vector3){ shipX, hoverY, distZ + 1.4f }, (Vector3){ shipX, hoverY, distZ + 1.4f + flameLen }, 0.35f, 0.0f, 8, (boostTimer > 0.0f) ? (Color){ 0, 255, 204, 255 } : ORANGE);

        // AI Rival Hovercrafts
        for (int i = 0; i < (int)rivals.size(); i++) {
            auto &rv = rivals[i];
            float ry = 0.75f + sinf(timeAcc * 10.0f + i) * 0.08f;
            DrawCube((Vector3){ rv.x, ry, rv.z }, 1.5f, 0.45f, 2.8f, rv.col);
            DrawCubeWires((Vector3){ rv.x, ry, rv.z }, 1.55f, 0.5f, 2.85f, WHITE);
            DrawCylinderEx((Vector3){ rv.x, ry, rv.z + 1.4f }, (Vector3){ rv.x, ry, rv.z + 2.5f }, 0.32f, 0.0f, 8, YELLOW);
        }

        for (auto &s : sparks) DrawCube(s.pos, 0.18f, 0.18f, 0.18f, Fade(s.col, s.life * 2.5f));
    EndMode3D();

    if (hitFlash > 0.0f) DrawRectangle(0, 0, 900, 520, Fade(RED, hitFlash * 0.4f));

    // Top HUD (Updated shield display from /3 to /5)
    DrawRectangle(0, 0, 900, 42, Fade(BLACK, 0.75f));
    DrawText(TextFormat("POS: %d/5  |  SPEED: %d KM/H  |  SHIELDS: %d/5  |  SCORE: %d", rank, (int)(speed * 8.5f), shield, score), 16, 12, 16, SKYBLUE);

    DrawRectangle(710, 12, 170, 18, (Color){ 25, 30, 45, 255 });
    DrawRectangle(710, 12, (int)(170 * (energy / 100.0f)), 18, (Color){ 0, 255, 204, 255 });
    DrawRectangleLines(710, 12, 170, 18, WHITE);
    DrawText("TURBO FUEL", 752, 14, 12, BLACK);

    if (crashed) {
        DrawRectangle(220, 180, 460, 150, Fade(BLACK, 0.88f));
        DrawRectangleLines(220, 180, 460, 150, RED);
        DrawText("HULL DESTROYED", 335, 205, 24, RED);
        DrawText(TextFormat("FINAL POS: %d/5  |  SCORE: %d", rank, score), 300, 245, 18, WHITE);
        DrawText("PRESS [R] TO RACE AGAIN", 315, 285, 18, GOLD);
    } else {
        DrawText("[A/D or Left/Right] Steer  [SPACE / SHIFT] Turbo Boost  [BUMP RIVALS] Knock Sideways", 16, 494, 14, LIGHTGRAY);
    }
    EndDrawing();
}

int main() {
    InitWindow(900, 520, "CLASSIFIED // C++ 3D HOVERRACE");
    InitAudioDevice();
    sfxBoost = GenTone(320.0f, 1100.0f, 0.25f);
    sfxCrash = GenTone(150.0f, 45.0f, 0.35f);
    sfxPass  = GenTone(520.0f, 780.0f, 0.12f);
    ResetRace();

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
