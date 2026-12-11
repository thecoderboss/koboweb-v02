#include "raylib.h"
#include "raymath.h"
#include <vector>
#include <cmath>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

struct Enemy  { Vector3 pos; float hp; float speed; Color col; };
struct Bullet { Vector3 pos; Vector3 vel; float life; };
struct Pickup { Vector3 pos; bool active; };
struct Spark  { Vector3 pos; Vector3 vel; Color col; float life; };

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

Camera3D cam = { { 0.0f, 1.8f, 0.0f }, { 0.0f, 1.8f, -5.0f }, { 0.0f, 1.0f, 0.0f }, 74.0f, CAMERA_PERSPECTIVE };
float yaw = -1.5708f, pitch = 0.0f, timeAcc = 0.0f, gunRecoil = 0.0f, hitFlash = 0.0f;
int wave = 1, score = 0, hp = 100;
bool dead = false;

std::vector<Vector3> pillars = {
    { -9, 2.5f, -9 }, { 9, 2.5f, -9 }, { -9, 2.5f, 9 }, { 9, 2.5f, 9 },
    { 0, 2.5f, -15 }, { 0, 2.5f, 15 }, { -15, 2.5f, 0 }, { 15, 2.5f, 0 }
};
std::vector<Enemy> enemies;
std::vector<Bullet> bullets;
std::vector<Pickup> pickups;
std::vector<Spark> sparks;
Sound sfxShoot, sfxBoom, sfxHeal, sfxHurt;

void SpawnSparks(Vector3 p, Color c, int count) {
    for (int i = 0; i < count; i++) {
        Vector3 v = { (float)GetRandomValue(-60, 60) * 0.1f, (float)GetRandomValue(10, 70) * 0.1f, (float)GetRandomValue(-60, 60) * 0.1f };
        sparks.push_back({ p, v, c, 0.4f });
    }
}

void SpawnWave(int w) {
    enemies.clear(); pickups.clear();
    int count = 4 + w * 2;
    for (int i = 0; i < count; i++) {
        float ang = (6.283185f / count) * i + (float)w;
        float dist = 19.0f + (float)(i % 3) * 3.0f;
        bool tank = (w >= 2 && i % 4 == 3);
        enemies.push_back({
            { cosf(ang) * dist, 1.4f, sinf(ang) * dist },
            tank ? (60.0f + w * 15.0f) : (25.0f + w * 5.0f),
            tank ? (3.2f + w * 0.15f) : (4.8f + w * 0.25f),
            tank ? MAGENTA : RED
        });
    }
    pickups.push_back({ { -12.0f, 1.0f, 0.0f }, true });
    pickups.push_back({ { 12.0f, 1.0f, 0.0f }, true });
}

void ResetGame() {
    wave = 1; score = 0; hp = 100; dead = false;
    cam.position = { 0.0f, 1.8f, 0.0f };
    yaw = -1.5708f; pitch = 0.0f;
    bullets.clear(); sparks.clear();
    SpawnWave(wave);
}

void UpdateFrame() {
    float dt = fminf(GetFrameTime(), 0.05f);
    timeAcc += dt;
    if (gunRecoil > 0.0f) gunRecoil = fmaxf(0.0f, gunRecoil - dt * 4.0f);
    if (hitFlash > 0.0f) hitFlash = fmaxf(0.0f, hitFlash - dt * 2.5f);

    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && !IsCursorHidden()) DisableCursor();

    if (dead) {
        if (IsKeyPressed(KEY_R)) ResetGame();
    } else {
        Vector2 md = GetMouseDelta();
        yaw  += md.x * 0.0028f;
        pitch = fmaxf(-1.1f, fminf(1.1f, pitch - md.y * 0.0028f));

        Vector3 forward = { cosf(yaw), 0.0f, sinf(yaw) };
        Vector3 right   = { -sinf(yaw), 0.0f, cosf(yaw) };
        Vector3 move = { 0, 0, 0 };
        if (IsKeyDown(KEY_W)) move = Vector3Add(move, forward);
        if (IsKeyDown(KEY_S)) move = Vector3Subtract(move, forward);
        if (IsKeyDown(KEY_D)) move = Vector3Add(move, right);
        if (IsKeyDown(KEY_A)) move = Vector3Subtract(move, right);
        if (Vector3Length(move) > 0.01f) move = Vector3Normalize(move);

        cam.position.x = Clamp(cam.position.x + move.x * 9.5f * dt, -22.5f, 22.5f);
        cam.position.z = Clamp(cam.position.z + move.z * 9.5f * dt, -22.5f, 22.5f);

        // Fire Plasma Blaster (Left Click or Space)
        if ((IsMouseButtonPressed(MOUSE_LEFT_BUTTON) || IsKeyPressed(KEY_SPACE)) && gunRecoil <= 0.15f) {
            Vector3 aim = { cosf(yaw) * cosf(pitch), sinf(pitch), sinf(yaw) * cosf(pitch) };
            bullets.push_back({ Vector3Add(cam.position, Vector3Scale(aim, 1.1f)), Vector3Scale(aim, 42.0f), 1.2f });
            gunRecoil = 1.0f;
            PlaySound(sfxShoot);
        }

        // Update Bullets & Check Hits
        for (int i = (int)bullets.size() - 1; i >= 0; i--) {
            bullets[i].pos = Vector3Add(bullets[i].pos, Vector3Scale(bullets[i].vel, dt));
            bullets[i].life -= dt;
            bool hit = (bullets[i].life <= 0.0f);
            for (int j = (int)enemies.size() - 1; j >= 0 && !hit; j--) {
                if (Vector3Distance(bullets[i].pos, enemies[j].pos) < 1.35f) {
                    enemies[j].hp -= 25.0f;
                    hit = true;
                    SpawnSparks(bullets[i].pos, GOLD, 8);
                    if (enemies[j].hp <= 0.0f) {
                        score += 150;
                        PlaySound(sfxBoom);
                        SpawnSparks(enemies[j].pos, enemies[j].col, 20);
                        enemies.erase(enemies.begin() + j);
                    }
                }
            }
            if (hit) bullets.erase(bullets.begin() + i);
        }
        // Enemy AI Chase & Player Damage
        for (auto &e : enemies) {
            Vector3 toPlayer = Vector3Subtract({ cam.position.x, e.pos.y, cam.position.z }, e.pos);
            float dist = Vector3Length(toPlayer);
            if (dist > 0.1f) {
                Vector3 step = Vector3Scale(Vector3Normalize(toPlayer), e.speed * dt);
                e.pos = Vector3Add(e.pos, step);
            }
            if (dist < 1.65f) {
                hp -= (int)(35.0f * dt + 1.0f);
                hitFlash = 0.75f;
                Vector3 push = Vector3Normalize(Vector3Subtract(e.pos, cam.position));
                e.pos = Vector3Add(e.pos, Vector3Scale(push, 2.2f));
                PlaySound(sfxHurt);
                if (hp <= 0) { hp = 0; dead = true; }
            }
        }

        // Health Pickups
        for (auto &p : pickups) {
            if (p.active && Vector3Distance(cam.position, p.pos) < 1.8f && hp < 100) {
                p.active = false;
                hp = (hp + 35 > 100) ? 100 : hp + 35;
                PlaySound(sfxHeal);
                SpawnSparks(p.pos, LIME, 12);
            }
        }

        // Next Wave Check
        if (enemies.empty()) {
            wave++;
            score += 400;
            SpawnWave(wave);
        }
    }

    // Update 3D Sparks
    for (int i = (int)sparks.size() - 1; i >= 0; i--) {
        sparks[i].pos = Vector3Add(sparks[i].pos, Vector3Scale(sparks[i].vel, dt));
        sparks[i].vel.y -= 14.0f * dt;
        sparks[i].life -= dt;
        if (sparks[i].life <= 0.0f) sparks.erase(sparks.begin() + i);
    }

    cam.target = {
        cam.position.x + cosf(yaw) * cosf(pitch),
        cam.position.y + sinf(pitch),
        cam.position.z + sinf(yaw) * cosf(pitch)
    };

    BeginDrawing();
    ClearBackground((Color){ 6, 4, 16, 255 });
    BeginMode3D(cam);
        // Arena Floor & Neon Perimeter Walls
        DrawPlane((Vector3){ 0, 0, 0 }, (Vector2){ 48, 48 }, (Color){ 10, 14, 28, 255 });
        DrawGrid(24, 2.0f);
        DrawCubeWires((Vector3){ 0, 2.5f, 0 }, 48.0f, 5.0f, 48.0f, (Color){ 0, 255, 204, 255 });

        // Cover Pillars
        for (auto &pl : pillars) {
            DrawCube(pl, 2.4f, 5.0f, 2.4f, (Color){ 18, 26, 52, 255 });
            DrawCubeWires(pl, 2.45f, 5.05f, 2.45f, SKYBLUE);
        }

        // Health Pickups
        for (auto &pk : pickups) {
            if (pk.active) {
                Vector3 bob = { pk.pos.x, pk.pos.y + sinf(timeAcc * 4.0f) * 0.2f, pk.pos.z };
                DrawCube(bob, 0.7f, 0.7f, 0.7f, LIME);
                DrawCubeWires(bob, 0.8f, 0.8f, 0.8f, WHITE);
            }
        }

        // Enemy Cyber-Drones
        for (auto &e : enemies) {
            float hover = e.pos.y + sinf(timeAcc * 6.0f + e.pos.x) * 0.15f;
            DrawCube((Vector3){ e.pos.x, hover, e.pos.z }, 1.4f, 1.8f, 1.4f, Fade(e.col, 0.75f));
            DrawCubeWires((Vector3){ e.pos.x, hover, e.pos.z }, 1.45f, 1.85f, 1.45f, WHITE);
            DrawSphere((Vector3){ e.pos.x, hover + 0.35f, e.pos.z }, 0.35f, YELLOW);
        }

        // Plasma Bolts & Sparks
        for (auto &b : bullets) DrawSphere(b.pos, 0.22f, (Color){ 0, 255, 204, 255 });
        for (auto &s : sparks)  DrawCube(s.pos, 0.16f, 0.16f, 0.16f, Fade(s.col, s.life * 2.5f));
    EndMode3D();

    // First-Person Viewmodel Plasma Blaster (2D Retro HUD Style)
    int gx = 630 + (int)(sinf(timeAcc * 8.0f) * 4.0f);
    int gy = 390 + (int)(gunRecoil * 28.0f);
    DrawRectangle(gx, gy, 74, 140, (Color){ 24, 32, 54, 255 });
    DrawRectangleLines(gx, gy, 74, 140, (Color){ 0, 255, 204, 255 });
    DrawRectangle(gx + 26, gy - 18, 22, 40, (Color){ 0, 255, 204, 255 });

    if (hitFlash > 0.0f) DrawRectangle(0, 0, 900, 520, Fade(RED, hitFlash * 0.35f));

    // Top HUD
    DrawRectangle(0, 0, 900, 42, Fade(BLACK, 0.75f));
    DrawText(TextFormat("DOOMARENA // WAVE %d   ENEMIES: %d   SCORE: %d", wave, (int)enemies.size(), score), 16, 12, 18, (Color){ 0, 255, 204, 255 });
    DrawText(TextFormat("HP: %d%%", hp), 780, 12, 18, hp > 35 ? LIME : RED);

    // Crosshair
    DrawCircleLines(450, 260, 8, (Color){ 0, 255, 204, 255 });
    DrawPixel(450, 260, WHITE);

    if (dead) {
        DrawRectangle(220, 180, 460, 150, Fade(BLACK, 0.88f));
        DrawRectangleLines(220, 180, 460, 150, RED);
        DrawText("SYSTEM TERMINATED", 315, 205, 24, RED);
        DrawText(TextFormat("FINAL SCORE: %d  (WAVE %d)", score, wave), 310, 245, 18, WHITE);
        DrawText("PRESS [R] TO REBOOT", 340, 285, 18, GOLD);
    } else {
        DrawText("[CLICK] Lock Mouse & Fire  [WASD] Strafe  [SPACE] Fire", 16, 494, 14, LIGHTGRAY);
    }
    EndDrawing();
}

int main() {
    InitWindow(900, 520, "CLASSIFIED // C++ 3D DOOMARENA");
    InitAudioDevice();
    sfxShoot = GenTone(880.0f, 220.0f, 0.12f);
    sfxBoom  = GenTone(180.0f, 45.0f, 0.32f);
    sfxHeal  = GenTone(440.0f, 980.0f, 0.22f);
    sfxHurt  = GenTone(140.0f, 60.0f, 0.20f);
    DisableCursor();
    ResetGame();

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
