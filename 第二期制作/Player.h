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

enum class PlayerAttackType {
	None,
	Normal,
	Skill1,
	Skill2
};

class Player : public Character {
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
	// 各攻撃のクールタイム
	Cooldown m_normalAttackCoolDown;
	Cooldown m_skill1CoolDown;
	Cooldown m_skill2CoolDown;

	// 攻撃対象
	Damageable* m_target = nullptr;
	AttackData m_normalAttackData;
	AttackData m_skill1AttackData;
	AttackData m_skill2AttackData;
	VECTOR m_targetPos;

	bool m_attackTriggered = false;
	PlayerAttackType m_triggeredAttackType = PlayerAttackType::None;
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

	void Move();
	void NormalAttack(const AttackData& data);
	void Skill1(const AttackData& data);
	void Skill2(const AttackData& data);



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
	bool IsAttackTriggered() const {
		return m_attackTriggered;
	}
	PlayerAttackType GetTriggeredAttackType() const {
		return m_triggeredAttackType;
	}
	const AttackData& GetNormalAttackData() const {
		return m_normalAttackData;
	}

	const AttackData& GetSkill1Data() const {
		return m_skill1AttackData;
	}

	const AttackData& GetSkill2Data() const {
		return m_skill2AttackData;
	}

	void SetJob(JobType job);
};