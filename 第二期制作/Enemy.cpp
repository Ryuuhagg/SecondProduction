#include"Enemy.h"
#include"MapLoader.h"
#include <algorithm>
#include <cmath>

#pragma region === Enemy ===
Enemy::Enemy(float speed, int maxHp) : Character(speed, maxHp), m_isActive(false), m_target(nullptr), m_coolDown(1), m_radius(10), m_hurtboxRadius(10), m_targetPos(VGet(0,0,0)) {}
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
        pos = VAdd(pos, VScale(m_knockbackDir, m_knockback));
        --m_knockbackTime;
    }
    else if (m_stanFlame > 0)
    {
        --m_stanFlame;
    }
    else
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
        MV1SetRotationXYZ(handle, VGet(0.0f, m_facingAngle + DX_PI_F, 0.0f));
        MV1SetDifColorScale(handle, GetColorF(1.0f, 1.0f, 1.0f, 1.0f));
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
    // 敵の中心だけでなく半径上も調べ、見た目の端でも攻撃が当たるようにする。
    if (data.Contains(pos))
        return true;

    constexpr float diagonal = 0.70710678f;
    const VECTOR offsets[] = {
        VGet(m_hurtboxRadius, 0.0f, 0.0f), VGet(-m_hurtboxRadius, 0.0f, 0.0f),
        VGet(0.0f, 0.0f, m_hurtboxRadius), VGet(0.0f, 0.0f, -m_hurtboxRadius),
        VGet(m_hurtboxRadius * diagonal, 0.0f, m_hurtboxRadius * diagonal),
        VGet(m_hurtboxRadius * diagonal, 0.0f, -m_hurtboxRadius * diagonal),
        VGet(-m_hurtboxRadius * diagonal, 0.0f, m_hurtboxRadius * diagonal),
        VGet(-m_hurtboxRadius * diagonal, 0.0f, -m_hurtboxRadius * diagonal)
    };
    for (const VECTOR offset : offsets)
        if (data.Contains(VAdd(pos, offset)))
            return true;
    return false;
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
    a.AddPosition(VScale(push, -1.0f));
    b.AddPosition(push);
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
    pos = VAdd(pos, VScale(VScale(direction, 1.0f / distance), step));
}

void Enemy::SetTargetPosition(VECTOR targetPos)
{
    m_targetPos = targetPos;
}

void Enemy::SetTarget(Damageable* target) {
    m_target = target;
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
    m_hurtboxRadius = m_radius * 1.25f;

    m_coolDown.SetInterval(1000);
}

void EnemyMelee::Attack() {
    if (m_target == nullptr)
        return;

    m_target->Damage(m_attack);
    m_attackAnimationRemaining = attackAnimationFrames;
}

void EnemyMelee::Move()
{
    VECTOR direction = VSub(m_targetPos, pos);
    direction.y = 0.0f;
    if (VSize(direction) <= m_moveStopDistance)
    {
        if (m_coolDown.IsReady())
        {
            Attack();
            m_coolDown.Reset();
        }
        return;
    }
    MoveTowardTarget(m_moveStopDistance);
}


#pragma endregion