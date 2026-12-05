#include "raylib.h"
#include <vector>
#include <cmath>

struct Hazard { Vector3 pos; Vector3 size; int type; }; // 0=LaserGate, 1=Turret, 2=BoostRing
struct Bolt   { Vector3 pos; Vector3 vel; bool enemy; };
struct Spark  { Vector3 pos; Vector3 vel; Color col; float life; };

int main() {
    InitWindow(900, 520, "C++ STAR-TRENCH 3D");
    SetTargetFPS(60);

    Camera3D cam = { { 0.0f, 3.2f, 10.5f }, { 0.0f, 1.8f, -15.0f }, { 0.0f, 1.0f, 0.0f }, 62.0f, CAMERA_PERSPECTIVE };
    float sx = 0.0f, sy = 1.8f, bank = 0.0f, roll = 0.0f, shake = 0.0f, scroll = 0.0f;
    int hp = 5, score = 0, best = 0, tick = 0;

    std::vector<Hazard> hazards;
    std::vector<Bolt> bolts;
    std::vector<Spark> sparks;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        float spd = 0.65f + (score * 0.0002f);

        if (hp > 0) {
            tick++; score++;
            if (score > best) best = score;
            scroll = fmodf(scroll + spd, 3.0f);

            float tBank = 0.0f;
            if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  { sx = fmaxf(-5.8f, sx - 0.17f); tBank =  0.55f; }
            if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) { sx = fminf( 5.8f, sx + 0.17f); tBank = -0.55f; }
            if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    { sy = fminf( 4.6f, sy + 0.13f); }
            if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  { sy = fmaxf( 0.6f, sy - 0.13f); }
            bank += (tBank - bank) * 10.0f * dt;

            if ((IsKeyPressed(KEY_LEFT_SHIFT) || IsKeyPressed(KEY_E)) && roll <= 0.01f) roll = 6.283f;
            if (roll > 0.0f) roll = fmaxf(0.0f, roll - 18.0f * dt);

            if (IsKeyPressed(KEY_SPACE)) {
                bolts.push_back({ { sx - 0.55f, sy, 3.2f }, { 0, 0, -1.6f }, false });
                bolts.push_back({ { sx + 0.55f, sy, 3.2f }, { 0, 0, -1.6f }, false });
            }

            if (tick % 26 == 0) {
                int kind = GetRandomValue(0, 4); // 0-1: LaserGate, 2-3: Turret, 4: BoostRing
                if (kind <= 1) {
                    float hy = (GetRandomValue(0, 1) == 0) ? 1.1f : 3.6f;
                    hazards.push_back({ { 0.0f, hy, -60.0f }, { 13.0f, 0.45f, 0.5f }, 0 });
                } else if (kind <= 3) {
                    float tx = (float)GetRandomValue(-5, 5), ty = (float)GetRandomValue(1, 4);
                    hazards.push_back({ { tx, ty, -60.0f }, { 1.3f, 1.3f, 1.3f }, 1 });
                } else {
                    hazards.push_back({ { (float)GetRandomValue(-4, 4), (float)GetRandomValue(1, 4), -60.0f }, { 2.4f, 2.4f, 0.4f }, 2 });
                }
            }
        } else if (IsKeyPressed(KEY_R)) {
            sx = 0.0f; sy = 1.8f; hp = 5; score = 0; tick = 0; hazards.clear(); bolts.clear(); sparks.clear();
        }

        // Update Bolts
        for (int b = (int)bolts.size() - 1; b >= 0; b--) {
            bolts[b].pos.x += bolts[b].vel.x; bolts[b].pos.y += bolts[b].vel.y; bolts[b].pos.z += bolts[b].vel.z;
            if (bolts[b].enemy && hp > 0 && fabsf(bolts[b].pos.z - 4.0f) < 0.9f && fabsf(bolts[b].pos.x - sx) < 0.9f && fabsf(bolts[b].pos.y - sy) < 0.8f) {
                if (roll > 0.1f) { score += 100; } // Barrel roll deflects!
                else { hp--; shake = 0.45f; }
                bolts.erase(bolts.begin() + b); continue;
            }
            if (bolts[b].pos.z < -65.0f || bolts[b].pos.z > 12.0f) bolts.erase(bolts.begin() + b);
        }

        // Update Trench Hazards
        for (int i = (int)hazards.size() - 1; i >= 0; i--) {
            Hazard &h = hazards[i];
            h.pos.z += spd;
            if (h.type == 1 && tick % 45 == 0 && h.pos.z < -10.0f && hp > 0) {
                bolts.push_back({ h.pos, { (sx - h.pos.x) * 0.025f, (sy - h.pos.y) * 0.025f, 0.85f }, true });
            }

            bool hitByPlayer = false;
            if (h.type == 1) {
                for (int b = (int)bolts.size() - 1; b >= 0; b--) {
                    if (!bolts[b].enemy && fabsf(bolts[b].pos.z - h.pos.z) < 1.3f && fabsf(bolts[b].pos.x - h.pos.x) < 1.2f && fabsf(bolts[b].pos.y - h.pos.y) < 1.2f) {
                        for (int p = 0; p < 16; p++) sparks.push_back({ h.pos, { (float)GetRandomValue(-8,8)*0.05f, (float)GetRandomValue(-8,8)*0.05f, (float)GetRandomValue(-8,8)*0.05f }, ORANGE, 1.0f });
                        bolts.erase(bolts.begin() + b); hazards.erase(hazards.begin() + i);
                        score += 120; shake = 0.25f; hitByPlayer = true; break;
                    }
                }
            }
            if (hitByPlayer) continue;

            if (hp > 0 && fabsf(h.pos.z - 4.0f) < 0.85f && fabsf(h.pos.x - sx) < (h.size.x * 0.5f + 0.5f) && fabsf(h.pos.y - sy) < (h.size.y * 0.5f + 0.4f)) {
                if (h.type == 2) { score += 150; hp = (hp < 5) ? hp + 1 : 5; }
                else { hp--; shake = 0.55f; }
                hazards.erase(hazards.begin() + i); continue;
            }
            if (h.pos.z > 12.0f) hazards.erase(hazards.begin() + i);
        }

        for (int k = (int)sparks.size() - 1; k >= 0; k--) {
            sparks[k].pos.x += sparks[k].vel.x; sparks[k].pos.y += sparks[k].vel.y; sparks[k].pos.z += sparks[k].vel.z;
            sparks[k].life -= dt * 2.0f;
            if (sparks[k].life <= 0.0f) sparks.erase(sparks.begin() + k);
        }

        cam.position.x = sx * 0.35f + ((shake > 0) ? GetRandomValue(-10,10)*0.03f*shake : 0);
        cam.position.y = 2.6f + sy * 0.35f + ((shake > 0) ? GetRandomValue(-10,10)*0.03f*shake : 0);
        if (shake > 0) shake = fmaxf(0.0f, shake - dt * 2.0f);

        BeginDrawing();
        ClearBackground((Color){ 5, 4, 15, 255 });
        BeginMode3D(cam);
            // 3D Trench Floor & Canyon Walls
            for (float z = -60.0f + scroll; z <= 12.0f; z += 3.0f) {
                DrawLine3D({ -7.0f, 0.0f, z }, { 7.0f, 0.0f, z }, (Color){ 0, 200, 220, 120 });
                DrawLine3D({ -7.0f, 0.0f, z }, { -7.0f, 5.5f, z }, (Color){ 160, 0, 255, 110 });
                DrawLine3D({  7.0f, 0.0f, z }, {  7.0f, 5.5f, z }, (Color){ 160, 0, 255, 110 });
            }

            // Arwing-Style Banking + Barrel-Rolling Wireframe Fighter
            if (hp > 0) {
                float ang = bank + roll;
                float wx = cosf(ang) * 1.1f, wy = sinf(ang) * 1.1f;
                Vector3 nose = { sx, sy, 2.5f }, tail = { sx, sy + 0.15f, 4.7f };
                Vector3 lw = { sx - wx, sy - wy, 4.5f }, rw = { sx + wx, sy + wy, 4.5f };
                DrawTriangle3D(nose, lw, rw, Fade(SKYBLUE, 0.35f));
                DrawLine3D(nose, lw, WHITE); DrawLine3D(nose, rw, WHITE); DrawLine3D(lw, rw, GOLD); DrawLine3D(nose, tail, SKYBLUE);
                DrawSphere({ sx, sy, 4.7f }, 0.2f, (roll > 0.1f) ? LIME : ORANGE);
            }

            for (auto &bt : bolts) DrawCube(bt.pos, 0.18f, 0.18f, 1.1f, bt.enemy ? RED : LIME);
            for (auto &h : hazards) {
                if (h.type == 0) { DrawCube(h.pos, h.size.x, h.size.y, h.size.z, Fade(RED, 0.45f)); DrawCubeWires(h.pos, h.size.x, h.size.y, h.size.z, GOLD); }
                else if (h.type == 1) { DrawCube(h.pos, 1.3f, 1.3f, 1.3f, Fade(MAGENTA, 0.5f)); DrawCubeWires(h.pos, 1.32f, 1.32f, 1.32f, WHITE); }
                else { DrawCubeWires(h.pos, h.size.x, h.size.y, 0.3f, LIME); DrawCubeWires(h.pos, h.size.x*0.7f, h.size.y*0.7f, 0.3f, GOLD); }
            }
            for (auto &sp : sparks) DrawCube(sp.pos, 0.22f, 0.22f, 0.22f, Fade(sp.col, sp.life));
        EndMode3D();

        DrawText(TextFormat("SHIELD: %d/5   SCORE: %d   BEST: %d", hp, score, best), 16, 12, 20, (hp > 1) ? LIME : RED);
        if (roll > 0.1f) DrawText("BARREL ROLL ACTIVE!", 650, 14, 18, GOLD);
        if (hp <= 0) DrawText("SHIP DESTROYED // PRESS [R] TO RELAUNCH", 190, 240, 22, RED);
        EndDrawing();
    }
    CloseWindow();
    return 0;
}

