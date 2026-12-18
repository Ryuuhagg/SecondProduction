#pragma once
#include"Character.h"
#include"AttackData.h"
#include"Job.h"
#include"Weapon.h"
#include"Constant.h"
#include"Model.h"
#include <deque>
using namespace PlayerTuning;
using namespace WeaponData;

class Enemy;
class EnemyManager;

class Player : public Character {
	static constexpr float hurtboxRadius = 20.0f;
	//モデル管理
	int m_model = 0;
	int m_animeIndex = 0;
	int m_currentAnimNo = 0;
	int m_currentAttackAnimNo = 0;
	// 状態を管理する変数
	bool m_isMoving = false;
	bool m_isDashing = false;
	bool m_isAttacking = false;
	// 攻撃用のタイマー
	Timer m_attackTimer;
	Timer m_hitStopTimer;
	int m_hitStopStart = 0;
	// 各攻撃のクールタイム
	Cooldown m_normalAttackCoolDown;
	Cooldown m_skill1CoolDown;
	Cooldown m_skill2CoolDown;

	// 攻撃対象
	Damageable* m_target = nullptr;
	AttackData m_attackData;
	bool m_hitPending = false;
	VECTOR m_targetPos;
	//ロックオン対象
	const Enemy* m_lockOnTarget = nullptr;
	bool m_attackTriggered = false;
	VECTOR m_knockbackDirection = VGet(0.0f, 0.0f, 0.0f);
	int m_knockbackFrames = 0;
	float m_knockbackStep = 0.0f;
	void BeginAttack(const AttackData& data, Cooldown& cooldown);
	// キャラクターの職業
	JobType m_jobType = JobType::Warrior;
	JobData m_jobData;
	///ヒロシが追加　レイヤー
	int m_layer = 0;
	
	CharaState m_state = CharaState::Idle;
	Angle angle = { 0.0f, 0.3f };
	Angle C_angle = { 0.0f, 0.3f };

	void StartAttackAnimation(AttackAnimationType type);
public:
	Player();
	~Player();

	void Init();
	void Init(VECTOR startPosition, int layer);
	void Respawn(VECTOR startPosition, int layer);
	void Update()override;
	void Draw() override;

	void StartHitStop(int ms);
	void ApplyKnockback(VECTOR source, float distance = 120.0f, int frames = 12);
	bool UpdateHitStop();
	void Move();
	void NormalAttack(const AttackData& data);
	void Skill1(const AttackData& data);
	void Skill2(const AttackData& data);
	//ロックオン用の関数
	void UpdateLockOn(const EnemyManager& enemyManager);
	void ClearLockOn() { m_lockOnTarget = nullptr; }
	bool IsLockingOn() const { return m_lockOnTarget != nullptr; }
	void DrawLockOnIndicator() const;
	bool IsHitBy(const AttackData& attack) const {
		return attack.IntersectsCircle(pos, hurtboxRadius);
	}
	void DrawCollisionDebug() const {
		if (IsAlive()) DrawDebugRing(pos, hurtboxRadius, GetColor(70, 255, 110));
	}

	void ChangeModel(const ModelData& data);
	// 角度のやつ
	VECTOR RotateXZ(VECTOR v);

	VECTOR CalculatePartPositionFromJoint(VECTOR partOffset,VECTOR jointOffset,float addAngle,float pitchAngle);
	// 2026-06-02: 罠や投げ弾からPlayerへダメージを渡し、HUDで残りライフを見せるため追加。
	int GetLayer()const;
	void UpdateState();
	void UpdateAnimation();

	Angle getAngle() { return angle; }
	VECTOR GetForward() const;
	void SetCameraAngle(Angle& a);
	const AttackData* GetTriggeredAttack() const {
		return m_attackTriggered ? &m_attackData : nullptr;
	}

	JobType GetJob() const { return m_jobType; }
	bool IsSkill1Ready() const { return m_skill1CoolDown.IsReady(); }
	bool IsSkill2Ready() const { return m_skill2CoolDown.IsReady(); }
	void SetJob(JobType job);
};