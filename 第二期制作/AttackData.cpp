#include"AttackData.h"
#include<cmath>
#include"Constant.h"
#include <algorithm>

bool AttackData::Contains(VECTOR targetPos) const
{
    return IntersectsCircle(targetPos, 0.0f);
}

bool AttackData::IntersectsCircle(VECTOR center, float targetRadius) const
{
    if (targetRadius < 0 || range < 0) return false;
    const float x = center.x - position.x;
    const float z = center.z - position.z;
    const float distanceSq = x * x + z * z;
    const float reach = range + targetRadius;
    if (shape == AttackShape::Circle)
        return distanceSq <= reach * reach;

    // Mirror both sides into the same attack-local half plane.
    const float length = std::sqrt(forward.x * forward.x + forward.z * forward.z);
    if (length == 0.0f) return false;
    const float along = (x * forward.x + z * forward.z) / length;
    const float side = std::abs(x * forward.z - z * forward.x) / length;
    float nearestAlong, nearestSide;

    if (shape == AttackShape::RectAngle) {
        if (radius < 0) return false;
        nearestAlong = std::clamp(along, 0.0f, range);
        nearestSide = (std::min)(side, radius);
    }
    else if (shape == AttackShape::Cone) {
        if (distanceSq > reach * reach) return false;
        const float cosine = std::clamp(dotThreshold, -1.0f, 1.0f);
        // Inside the angular span, only the outer arc limits reach.
        if (along >= cosine * std::sqrt(distanceSq)) return true;

        // Outside the span, the closest point lies on the nearer radial edge.
        // Clamping includes the origin and the endpoint of the arc.
        const float sine = std::sqrt(1.0f - cosine * cosine);
        const float t = std::clamp(along * cosine + side * sine, 0.0f, range);
        nearestAlong = t * cosine;
        nearestSide = t * sine;
    }
    else {
        return false;
    }

    const float dx = along - nearestAlong;
    const float dz = side - nearestSide;
    return dx * dx + dz * dz <= targetRadius * targetRadius;
}

namespace {
bool VisibleDepth(VECTOR screen)
{
    return screen.z >= 0.0f && screen.z <= 1.0f;
}

}

// Project the outlines over the model without changing the depth buffer.
void DrawDebugRing(VECTOR center, float radius, unsigned int color)
{
    constexpr int segments = 48;
    VECTOR prev = ConvWorldPosToScreenPos(VAdd(center, VGet(radius, 0, 0)));
    for (int i = 1; i <= segments; ++i) {
        const float angle = 2.0f * DX_PI_F * i / segments;
        const VECTOR next = ConvWorldPosToScreenPos(VAdd(center,
            VGet(radius * cosf(angle), 0, radius * sinf(angle))));
        if (VisibleDepth(prev) && VisibleDepth(next))
            DrawLine(static_cast<int>(prev.x), static_cast<int>(prev.y),
                     static_cast<int>(next.x), static_cast<int>(next.y), color, 2);
        prev = next;
    }
}

void DrawAttackArea(const AttackData& attack)
{
    const int segments = 32;

    VECTOR pos = attack.position;
    pos.y += 0.1f;
    auto GetPoint = [&](float angle) -> VECTOR {
        return VGet(
            pos.x + cosf(angle) * attack.range,
            pos.y,
            pos.z + sinf(angle) * attack.range
        );
    };

    switch (attack.shape) {
    case AttackShape::Cone:
    {
        // 内積のしきい値から片側の角度を求める
        float halfAngle = acosf(attack.dotThreshold);

        // 正面方向の角度
        float baseAngle = atan2f(
            attack.forward.z,
            attack.forward.x
        );

        // 扇形の開始角度と終了角度
        float startAngle = baseAngle - halfAngle;
        float endAngle = baseAngle + halfAngle;

        // 1回あたりの角度の変化量
        float step = (endAngle - startAngle) / segments;

        // 円弧を描画
        for (int i = 0; i < segments; i++) {
            float angle1 = startAngle + step * i;
            float angle2 = startAngle + step * (i + 1);

            DrawLine3D(
                GetPoint(angle1),
                GetPoint(angle2),
                RED
            );
        }

        // 扇形の左右の直線
        DrawLine3D(pos, GetPoint(startAngle), RED);
        DrawLine3D(pos, GetPoint(endAngle), RED);

        break;
    }

    case AttackShape::Circle: 
    {
        float step = 2.0f * DX_PI_F / segments;

        for (int i = 0; i < segments; i++) {
            float angle1 = step * i;
            float angle2 = step * (i + 1);

            DrawLine3D(
                GetPoint(angle1),
                GetPoint(angle2),
                RED
            );
        }
        break;
    }
        
    case AttackShape::RectAngle: 
    {
        // 横方向のベクトル
        VECTOR right = VGet(
            attack.forward.z,
            0.0f,
            -attack.forward.x
        );

        // 横方向の半幅
        VECTOR side = VScale(right, attack.radius);

        // 正面方向の長さ
        VECTOR front = VScale(
            attack.forward,
            attack.range
        );

        // 四角形の4つの頂点
        VECTOR p1 = VSub(pos, side);
        VECTOR p2 = VAdd(pos, side);
        VECTOR p3 = VAdd(p2, front);
        VECTOR p4 = VAdd(p1, front);

        // 四角形の枠を描画
        DrawLine3D(p1, p2, RED);
        DrawLine3D(p2, p3, RED);
        DrawLine3D(p3, p4, RED);
        DrawLine3D(p4, p1, RED);

        break;
    }

    }
}

#pragma region AttackData

const AttackData MageNormalAttack = [] {
    AttackData attack;
    attack.shape = AttackShape::Circle;
    attack.moveType = AttackMoveType::Straight;
    attack.animationType = AttackAnimationType::Cast;
    attack.range = 900.0f;       // Travel distance
    attack.radius = 20.0f;       // Projectile radius
    attack.moveSpeed = 1200.0f;  // World units per second
    attack.power = 5;
    attack.coolDown = 450;
    attack.hitTiming = 0.40f;
    attack.knockback = 3.0f;
    return attack;
}();
    
const AttackData MageBlastAttack = [] {
    AttackData attack = MageNormalAttack;
    attack.radius = 28.0f;
    attack.blastRadius = 180.0f;
    attack.power = 15;
    attack.coolDown = 1500;
    attack.moveSpeed = 1000.0f;
    attack.knockback = 5.0f;
    return attack;
}();

AttackData WarriorSwingAttackArea = [] {
    AttackData attack;
    attack.shape = AttackShape::Cone;
    attack.moveType = AttackMoveType::None;
    attack.range = 100.0f;
    attack.dotThreshold = 0.5f;
    attack.power = 10;
    attack.coolDown = 300;
    attack.animationType = AttackAnimationType::Swing;
    attack.knockback = 5.0f;
    attack.hitTiming = 0.30f;
    attack.hitStopMs = 40;

    return attack;
    }();

AttackData WarriorSlamAttackArea = [] {
    AttackData attack;
    attack.shape = AttackShape::RectAngle;
    attack.range = 80.0f;
    attack.power = 20;
    attack.coolDown = 300;
    attack.animationType = AttackAnimationType::Slam;
    attack.radius = 30.0f;
    attack.stunFrames = 1000;
    attack.knockback = 5.0f;
    attack.hitTiming = 0.60f;
    attack.hitStopMs = 80;
    return attack;
    }();


AttackData WarriorSpinAttackArea = [] {
    AttackData attack;
    attack.shape = AttackShape::Circle;
    attack.range = 150.0f;
    attack.power = 30;
    attack.coolDown = 3000;
    attack.animationType = AttackAnimationType::Spin;
    attack.knockback = 15.0f;
    attack.hitTiming = 0.25f;
    attack.hitStopMs = 50;
    return attack;
    }();

#pragma endregion