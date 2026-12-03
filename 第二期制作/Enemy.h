#pragma once
#include"Character.h"
#include"Constant.h"
#include"Timer.h"
#include"AttackData.h"
#include <algorithm>
enum class EnemyState {
	Move,	// 移動
    Attack, // 攻撃
};

class Enemy : public Character {
protected:
	//生存フラグ
	bool m_isActive;
	//ステータス
	int m_attack = 0;

    Damageable* m_target = nullptr;
    Cooldown m_coolDown;

    float m_radius;
    float m_hurtboxRadius;
    float m_moveStopDistance = 80.0f;
    int m_stanFlame = 0;
    float m_knockback = 0;
    VECTOR m_knockbackDir = {0,0,0};
    int m_knockbackTime = 0;

    VECTOR m_targetPos;
    float m_facingAngle = 0.0f;

    static constexpr int attackAnimationFrames = 12;
    int m_attackAnimationRemaining = 0;
    void MoveTowardTarget(float stopDistance);
public:
    Enemy(float speed, int maxHp);
    virtual ~Enemy() = default;

    virtual void Init(VECTOR pos) = 0;

    void Update() override;
    void Draw() override;

    void ApplyHit(const AttackData& data);
    bool IsHitBy(const AttackData& data) const;

    virtual void Move() = 0;
    virtual void Attack() = 0;

    void SetTargetPosition(VECTOR targetPos);

    void SetTarget(Damageable *target);
    void SetAttackPower(int power) { m_attack = (std::max)(0, power); }

    VECTOR GetPosition() const { return pos; }
    float GetFacingAngle() const { return m_facingAngle; }
    float GetRadius() const { return m_radius; }
    void SetRadius(float radius) { m_radius = radius; }
    void SetHurtboxRadius(float radius) { m_hurtboxRadius = (std::max)(0.0f, radius); }
    bool IsActive() const { return m_isActive; }
    void Deactivate() { m_isActive = false; }
    void SetMoveSpeed(float speed) { m_speed = speed; }
    void SetMoveStopDistance(float distance) { m_moveStopDistance = (std::max)(0.0f, distance); }
};

// 重なった敵同士を、共通の水平半径ルールで押し離す。
void ResolveEnemyRepulsion(Enemy& a, Enemy& b);

class EnemyMelee : public Enemy
{
public:
    EnemyMelee();
    EnemyMelee(float speed, int maxHp);

    void Init(VECTOR staerPos) override;

    void Move() override;
    void Attack() override;
};
