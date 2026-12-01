#define NOMINMAX
#include "DxLib.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

struct Bullet {
    VECTOR pos;
    VECTOR velocity;
    float life;
};

struct Turret {
    int model;
    int yawFrame;
    int muzzleFrame;
    MATRIX restWorld;      // 砲塔の初期姿勢（ワールド座標）
    MATRIX parentInverse;
    VECTOR pivot;
    float restAngle;
};

float HorizontalAngle(VECTOR direction) {
    return std::atan2(direction.x, direction.z);
}

bool InitTurret(Turret& t) {
    t.model = MV1LoadModel(TEXT("Data/CrystalTurret.fbx"));
    if (t.model < 0) return false;

    t.yawFrame = MV1SearchFrame(t.model, TEXT("TurretYaw"));
    t.muzzleFrame = MV1SearchFrame(t.model, TEXT("Muzzle"));
    if (t.yawFrame < 0 || t.muzzleFrame < 0) return false;
    int parent = MV1GetFrameParent(t.model, t.yawFrame);
    if (parent < 0) return false;

    // FBX読み込み時の単位差を吸収し、旋回軸から先端までの水平距離を60にする。
    VECTOR tip = MV1GetFramePosition(t.model, t.muzzleFrame);
    VECTOR offset = VSub(tip, MV1GetFramePosition(t.model, t.yawFrame));
    float reach = std::hypot(offset.x, offset.z);
    if (reach < 0.0001f) return false;
    float scale = 60.0f / reach;
    MV1SetScale(t.model, VGet(scale, scale, scale));

    t.restWorld = MV1GetFrameLocalWorldMatrix(t.model, t.yawFrame);
    t.parentInverse = MInverse(MV1GetFrameLocalWorldMatrix(t.model, parent));
    t.pivot = MV1GetFramePosition(t.model, t.yawFrame);
    t.restAngle = HorizontalAngle(offset);
    return true;
}

void AimAt(const Turret& t, VECTOR target) {
    VECTOR toTarget = VSub(target, t.pivot);
    if (std::hypot(toTarget.x, toTarget.z) < 0.001f) return;
    float angle = HorizontalAngle(toTarget) - t.restAngle;

    // 台座を固定し、砲塔の原点を中心にワールドのY軸まわりで旋回する。
    MATRIX world = t.restWorld;
    world.m[3][0] = world.m[3][1] = world.m[3][2] = 0.0f;
    world = MMult(world, MGetRotY(angle));
    world.m[3][0] = t.pivot.x;
    world.m[3][1] = t.pivot.y;
    world.m[3][2] = t.pivot.z;
    MV1SetFrameUserLocalMatrix(t.model, t.yawFrame, MMult(world, t.parentInverse));
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    ChangeWindowMode(TRUE);
    SetGraphMode(960, 540, 32);
    if (DxLib_Init() < 0) return -1;
    SetDrawScreen(DX_SCREEN_BACK);
    Turret turret{};
    if (!InitTurret(turret)) {
        MessageBox(nullptr, TEXT("Data/CrystalTurret.fbx とフレーム名 TurretYaw, Muzzle を確認してください。"),
                   TEXT("モデルを初期化できません"), MB_OK);
        if (turret.model >= 0) MV1DeleteModel(turret.model);
        DxLib_End();
        return -1;
    }

    SetCameraNearFar(1.0f, 1500.0f);
    SetCameraPositionAndTarget_UpVecY(VGet(240, 310, -390), VGet(0, 30, 0));
    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(TRUE);
    const float height = MV1GetFramePosition(turret.model, turret.muzzleFrame).y;
    VECTOR enemy = VGet(150, height, 0);
    std::vector<Bullet> bullets;
    float cooldown = 0, hitFlash = 0;
    auto previous = std::chrono::steady_clock::now();

    while (ProcessMessage() == 0 && !CheckHitKey(KEY_INPUT_ESCAPE)) {
        auto now = std::chrono::steady_clock::now();
        float dt = (std::min)(0.05f, std::chrono::duration<float>(now - previous).count());
        previous = now;

        // 赤い球を仮の敵として、矢印キーで動かす。
        VECTOR input = VGet(float(CheckHitKey(KEY_INPUT_RIGHT) - CheckHitKey(KEY_INPUT_LEFT)), 0,
                            float(CheckHitKey(KEY_INPUT_UP) - CheckHitKey(KEY_INPUT_DOWN)));
        if (VSize(input) > 0) enemy = VAdd(enemy, VScale(VNorm(input), 110.0f * dt));
        enemy.x = (std::clamp)(enemy.x, -190.0f, 190.0f);
        enemy.z = (std::clamp)(enemy.z, -140.0f, 140.0f);

        AimAt(turret, enemy);
        cooldown -= dt;
        hitFlash -= dt;
        // 旋回後の先端位置を取得。砲身より内側にいる敵には発射しない。
        VECTOR muzzle = MV1GetFramePosition(turret.model, turret.muzzleFrame);
        VECTOR forward = VSub(muzzle, turret.pivot);
        forward.y = 0;
        forward = VNorm(forward);
        VECTOR toEnemy = VSub(enemy, muzzle);
        if (cooldown <= 0 && VDot(toEnemy, forward) > 0 && VSize(toEnemy) <= 220.0f) {
            bullets.push_back({muzzle, VScale(forward, 210.0f), 1.2f});
            cooldown = 0.65f;
        }

        for (Bullet& b : bullets) {
            b.pos = VAdd(b.pos, VScale(b.velocity, dt));
            b.life -= dt;
            if (VSize(VSub(b.pos, enemy)) <= 15.0f) {
                b.life = 0;
                hitFlash = 0.15f;
            }
        }
        bullets.erase(std::remove_if(bullets.begin(), bullets.end(),
            [](const Bullet& b) { return b.life <= 0; }), bullets.end());

        ClearDrawScreen();
        for (int i = -200; i <= 200; i += 40) {
            DrawLine3D(VGet(float(i), 0, -200), VGet(float(i), 0, 200), GetColor(55, 68, 72));
            DrawLine3D(VGet(-200, 0, float(i)), VGet(200, 0, float(i)), GetColor(55, 68, 72));
        }
        MV1DrawModel(turret.model);
        unsigned int color = hitFlash > 0 ? GetColor(255, 240, 130) : GetColor(240, 85, 80);
        DrawSphere3D(enemy, 12, 12, color, color, TRUE);
        for (const Bullet& b : bullets)
            DrawSphere3D(b.pos, 3, 8, GetColor(55, 255, 235), GetColor(220, 255, 255), TRUE);
        DrawString(16, 16, TEXT("矢印キー：敵を移動    Esc：終了"), GetColor(255, 255, 255));
        ScreenFlip();
    }
    MV1DeleteModel(turret.model);
    DxLib_End();
    return 0;
}
