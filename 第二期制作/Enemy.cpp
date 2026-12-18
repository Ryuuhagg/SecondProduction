#include"Enemy.h"
#include"Player.h"
#include"MapLoader.h"
#include <algorithm>
#include <cmath>


#pragma region === Enemy ===
Enemy::Enemy(float speed, int maxHp) : Character(speed, maxHp), m_isActive(false), m_radius(10), m_targetPos(VGet(0,0,0)) {}
using namespace EnemyTuning;
void Enemy::Init(VECTOR pos) {
    m_isActive = true;
}

void Enemy::Update() {
    if (!m_isActive)
        return;

    if (!IsAlive()) {
        m_isActive = false;
        printfDx("Enemy Die\n");
        return;
    }

    if (m_attackAnimationRemaining > 0) {
        --m_attackAnimationRemaining;
    }
    if (m_knockbackTime > 0)
    {
        MoveWithCollision(VAdd(pos, VScale(m_knockbackDir, m_knockback)));
        --m_knockbackTime;
    }
    else if (m_stanFlame > 0)
    {
        --m_stanFlame;
    }
    else if (!IsWindingUp())
    {
        Move();
    }
}

void Enemy::Draw() {
    if (!m_isActive)
        return;
    // モデル設定CSVのスケールをそのまま使い、描画後に共有モデルの状態を戻す。
    constexpr int meleeModelId = 8;
    if (meleeModelId >= 0 && meleeModelId < MODEL_MAX && gameModelHandles[meleeModelId] >= 0)
    {
        const int handle = gameModelHandles[meleeModelId];
        const VECTOR oldPosition = MV1GetPosition(handle);
        const VECTOR oldRotation = MV1GetRotationXYZ(handle);
        const VECTOR oldScale = MV1GetScale(handle);
        const COLOR_F oldDiffuse = MV1GetDifColorScale(handle);
        const COLOR_F oldAmbient = MV1GetAmbColorScale(handle);

        MV1SetPosition(handle, pos);
        MV1SetRotationXYZ(handle, AttackRotation(m_facingAngle + DX_PI_F));
        MV1SetDifColorScale(handle, AttackTint());
        MV1SetAmbColorScale(handle, GetColorF(1.0f, 1.0f, 1.0f, 1.0f));
        MV1DrawModel(handle);

        MV1SetPosition(handle, oldPosition);
        MV1SetRotationXYZ(handle, oldRotation);
        MV1SetScale(handle, oldScale);
        MV1SetDifColorScale(handle, oldDiffuse);
        MV1SetAmbColorScale(handle, oldAmbient);
        return;
    }

    const float attackAmount =
        static_cast<float>(m_attackAnimationRemaining) / attackAnimationFrames;

    const float drawRadius = m_radius * (1.0f + 0.25f * attackAmount);
    const int green = static_cast<int>(255.0f * attackAmount);

    DrawSphere3D(
        pos,
        drawRadius,
        16,
        GetColor(255, green, 0),
        GetColor(255, 255, 255),
        TRUE
    );
}

void Enemy::ApplyHit(const AttackData& data) {
    Damage(data.power);
    m_windupRemaining = 0.0f;

    m_stanFlame = data.stunFrames;
    m_knockback = data.knockback;
    m_knockbackTime = knockbackTime;

    m_knockbackDir = VSub(pos, data.position);
    m_knockbackDir.y = 0.0f;

    if (VSize(m_knockbackDir) > 0.001f)
        m_knockbackDir = VNorm(m_knockbackDir);
}

bool Enemy::IsHitBy(const AttackData& data) const
{
    return data.IntersectsCircle(pos, m_radius);
}

void Enemy::DrawCollisionDebug() const
{
    DrawDebugRing(pos, attackRadius, GetColor(255, 55, 100));
    DrawDebugRing(pos, m_radius, GetColor(255, 110, 60));
}

void ResolveEnemyRepulsion(Enemy& a, Enemy& b)
{
    if (!a.IsActive() || !b.IsActive())
        return;

    VECTOR diff = VSub(b.GetPosition(), a.GetPosition());
    diff.y = 0.0f;
    const float distance = VSize(diff);
    const float minDistance = a.GetRadius() + b.GetRadius();
    if (distance >= minDistance)
        return;

    const VECTOR direction = distance <= 0.001f ? VGet(1.0f, 0.0f, 0.0f) : VNorm(diff);
    const VECTOR push = VScale(direction, (minDistance - distance) * 0.5f);
    // Keep the warning centered on the actual strike until it resolves.
    if (!a.IsWindingUp()) a.AddPosition(VScale(push, b.IsWindingUp() ? -2.0f : -1.0f));
    if (!b.IsWindingUp()) b.AddPosition(VScale(push, a.IsWindingUp() ? 2.0f : 1.0f));
}

bool Enemy::CanStandAt(VECTOR position) const
{
    const int layer = static_cast<int>(position.y / BLOCK_SIZE);
    return CanEnemyMoveWorldPosition(layer, position.x, position.z, m_radius, position.y);
}

void Enemy::MoveWithCollision(VECTOR nextPosition)
{
    const int layer = static_cast<int>(pos.y / BLOCK_SIZE);
    VECTOR resolved = pos;
    if (CanEnemyMoveWorldPosition(layer, nextPosition.x, resolved.z, m_radius, pos.y))
        resolved.x = nextPosition.x;
    if (CanEnemyMoveWorldPosition(layer, resolved.x, nextPosition.z, m_radius, pos.y))
        resolved.z = nextPosition.z;
    pos.x = resolved.x;
    pos.z = resolved.z;
}

void Enemy::MoveTowardTarget(float stopDistance)
{
    VECTOR direction = VSub(m_targetPos, pos);
    direction.y = 0.0f;
    const float distance = VSize(direction);
    if (distance <= stopDistance || distance <= 0.001f)
        return;

    m_facingAngle = atan2f(direction.x, direction.z);
    const float step = (std::min)(m_speed, distance - stopDistance);
    MoveWithCollision(VAdd(pos, VScale(VScale(direction, 1.0f / distance), step)));
}

void Enemy::SetTargetPosition(VECTOR targetPos)
{
    m_targetPos = targetPos;
}

#pragma endregion

#pragma region MeleeEnemy
EnemyMelee::EnemyMelee() : EnemyMelee(1.0f, 100) {}
EnemyMelee::EnemyMelee(float speed, int maxHp) : Enemy(speed, maxHp) {}

void EnemyMelee::Init(VECTOR startPos){
    pos = startPos;

    m_hp = m_maxHp;
    m_attack = 10;
    m_isActive = true;
    m_radius = 20;

    m_windupRemaining = m_cooldownRemaining = 0.0f;
    m_attackAnimationRemaining = 0;
}

void Enemy::UpdateAttack(Player& player, float seconds)
{
    m_cooldownRemaining = (std::max)(0.0f, m_cooldownRemaining - seconds);
    if (!IsActive() || !IsAlive() || !player.IsAlive() ||
        m_stanFlame > 0 || m_knockbackTime > 0 ||
        static_cast<int>(pos.y / BLOCK_SIZE) != player.GetLayer()) {
        m_windupRemaining = 0.0f;
        return;
    }

    AttackData attack;
    attack.shape = AttackShape::Circle;
    attack.position = pos;
    attack.range = attackRadius;

    if (!IsWindingUp()) {
        if (m_cooldownRemaining > 0.0f || !player.IsHitBy(attack)) return;
        const VECTOR direction = VSub(player.GetPosition(), pos);
        m_facingAngle = atan2f(direction.x, direction.z);
        m_attackAnimationRemaining = 0;
        m_windupRemaining = windupSeconds;
        return;
    }

    // Leaving the circle dodges the strike, but does not cancel the swing.
    m_windupRemaining = (std::max)(0.0f, m_windupRemaining - seconds);
    if (IsWindingUp()) return;
    m_cooldownRemaining = cooldownSeconds;
    m_attackAnimationRemaining = attackAnimationFrames;
    if (player.IsHitBy(attack)) {
        player.Damage(m_attack);
        player.ApplyKnockback(pos);
    }
}

VECTOR Enemy::AttackRotation(float yaw) const
{
    const float swing = static_cast<float>(m_attackAnimationRemaining) / attackAnimationFrames;
    return VGet(0.22f * WindupProgress() - 0.30f * swing, yaw, 0.0f);
}

COLOR_F Enemy::AttackTint() const
{
    const float shade = IsWindingUp() ? 0.75f - 0.5f * WindupProgress() : 1.0f;
    return GetColorF(1.0f, shade, shade, 1.0f);
}

void Enemy::DrawAttackWarning() const
{
    if (!IsActive() || !IsAlive() || !IsWindingUp()) return;
    const VECTOR center = ConvWorldPosToScreenPos(pos);
    if (center.z < 0.0f || center.z > 1.0f) return;
    const float progress = WindupProgress();
    int mode, alpha;
    GetDrawBlendMode(&mode, &alpha);
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 38 + static_cast<int>(65 * progress));
    VECTOR prev = ConvWorldPosToScreenPos(VAdd(pos, VGet(attackRadius, 0, 0)));
    for (int i = 1; i <= 48; ++i) {
        const float angle = 2.0f * DX_PI_F * i / 48;
        const VECTOR next = ConvWorldPosToScreenPos(VAdd(pos,
            VGet(attackRadius * cosf(angle), 0, attackRadius * sinf(angle))));
        if (prev.z >= 0 && prev.z <= 1 && next.z >= 0 && next.z <= 1)
            DrawTriangle(static_cast<int>(center.x), static_cast<int>(center.y),
                static_cast<int>(prev.x), static_cast<int>(prev.y),
                static_cast<int>(next.x), static_cast<int>(next.y), GetColor(255, 20, 25), TRUE);
        prev = next;
    }
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    DrawDebugRing(pos, attackRadius, GetColor(255, 35, 40));
    DrawDebugRing(pos, attackRadius * progress, GetColor(255, 210, 120));
    SetDrawBlendMode(mode, alpha);
}

void EnemyMelee::Move()
{
    MoveTowardTarget(m_moveStopDistance);
}

#pragma endregion