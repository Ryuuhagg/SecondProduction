#include"Player.h"
#include"MapLoader.h"
#include"Input.h"
#include"GameObjects.h"
#include"Enemy.h"
#include"EnemyManager.h"

#pragma region === Player ===
Player::Player() :Character(10, 1000), m_normalAttackCoolDown(1000), m_skill1CoolDown(1000),m_skill2CoolDown(1000)
{
    Init();
}
Player::~Player() {
    MV1DeleteModel(m_model);
}

void Player::Init() {
    m_isAttacking = m_hitPending = m_attackTriggered = false;
    m_attackTimer.Stop();
    m_hitStopTimer.Stop();
    m_knockbackFrames = 0;
    m_knockbackStep = 0.0f;
    ChangeModel(warrior);
    MV1SetScale(m_model, VGet(0.5f, 0.5f, 0.5f));
    pos = GetStartPosition();

    angle = { 0.0f, 1.5f };
    ClearLockOn();
    SetJob(m_jobType);
}

void Player::Init(VECTOR startPosition, int layer) {
    Init();
    pos = startPosition;
    m_layer = layer;
}

void Player::Respawn(VECTOR startPosition, int layer) {
    pos = startPosition;
    m_layer = layer;
    m_hp = m_maxHp;
    m_isAttacking = false;
    m_attackTriggered = false;
    m_hitPending = false;
    m_hitStopTimer.Stop();
    m_attackTimer.Stop();
    m_knockbackFrames = 0;
    m_knockbackStep = 0.0f;
}

void Player::ApplyKnockback(VECTOR source, float distance, int frames) {
    VECTOR direction = VSub(pos, source);
    direction.y = 0.0f;
    if (VSize(direction) <= 0.001f)
        direction = VGet(0.0f, 0.0f, 1.0f);
    m_knockbackDirection = VNorm(direction);
    m_knockbackFrames = (std::max)(1, frames);
    m_knockbackStep = (std::max)(0.0f, distance) / m_knockbackFrames;
}

void Player::StartHitStop(int ms) {
    if (ms <= 0 || m_hitStopTimer.IsRunning()) return;
    m_hitStopStart = GetNowCount();
    m_hitStopTimer.Start(ms);
    m_attackTimer.Pause();
}

bool Player::UpdateHitStop() {
    if (!m_hitStopTimer.IsRunning()) return false;
    if (!m_hitStopTimer.IsFinished()) return true;

    const int elapsed = GetNowCount() - m_hitStopStart;
    m_hitStopTimer.Stop();
    m_attackTimer.Resume();
    m_normalAttackCoolDown.Delay(elapsed);
    m_skill1CoolDown.Delay(elapsed);
    m_skill2CoolDown.Delay(elapsed);
    return false;
}

void Player::Update() {
    m_attackTriggered = false;
    m_isMoving = false;
    

    if (!m_isAttacking && Input::IsKeyTrigger(KEY_INPUT_F4))
        SetJob(m_jobType == JobType::Mage ? JobType::Warrior : JobType::Mage);

    if (Input::IsActionTrigger(Action::Attack)) {
        NormalAttack(m_jobType == JobType::Mage ? MageNormalAttack : WarriorSwingAttackArea);
    }

    if (Input::IsActionTrigger(Action::Skill1)) {
        Skill1(m_jobType == JobType::Mage ? MageBlastAttack : WarriorSlamAttackArea);
    }

    if (Input::IsActionTrigger(Action::Skill2)) {
        Skill2(WarriorSpinAttackArea);
    }

    if (!m_isAttacking || m_knockbackFrames > 0)
        Move();

    UpdateState();
    UpdateAnimation();

    MV1SetPosition(m_model, pos);
    MV1SetRotationXYZ(m_model, VGet(0, angle.x + DX_PI_F, 0));

}

void Player::Draw() {
    int oldLighting = GetLightEnable();

    SetUseLighting(FALSE);
    SetLightEnable(FALSE);
    MV1DrawModel(m_model);
    SetLightEnable(oldLighting);
    SetUseLighting(TRUE);
    if (m_attackTriggered && m_attackData.moveType == AttackMoveType::None)
        DrawAttackArea(m_attackData);
}

void Player::Move() {
    float x = m_isAttacking ? 0.0f : Input::GetAxisLX();
    float y = m_isAttacking ? 0.0f : Input::GetAxisLY();

    float moveX = 0;
    float moveZ = 0;

    moveX += sinf(C_angle.x) * y;
    moveZ += cosf(C_angle.x) * y;

    moveX += cosf(C_angle.x) * x;
    moveZ -= sinf(C_angle.x) * x;

    float length = sqrtf(moveX * moveX + moveZ * moveZ);
    if (length > 1.0f) {
        moveX /= length;
        moveZ /= length;
    }

    if (length > 0.1f && !IsLockingOn()) {
        angle.x = atan2f(moveX, moveZ);
    }

    float currentSpeed = m_speed;

    m_isMoving = length > 0.1f;

    if (Input::IsActionPressed(Action::Dash) && length > 0.1f) {
        currentSpeed *= 2.0f;
        m_isDashing = true;
    }
    else {
        m_isDashing = false;
    }

    const float playerRadius = 60.0f;
    VECTOR nextPos = pos;
    nextPos.x += moveX * currentSpeed;
    nextPos.z += moveZ * currentSpeed;
    if (m_knockbackFrames > 0) {
        nextPos.x += m_knockbackDirection.x * m_knockbackStep;
        nextPos.z += m_knockbackDirection.z * m_knockbackStep;
        --m_knockbackFrames;
    }
    pos = ResolvePlayerMapCollisionForPlayer(pos, nextPos, playerRadius, y, m_layer);

}

void Player::BeginAttack(const AttackData& data, Cooldown& cooldown) {
    if (m_isAttacking || !cooldown.IsReady()) return;

    m_attackData = data;
    m_attackData.forward = GetForward();
    m_attackData.power += m_jobData.attackPower;
    m_hitPending = true;
    cooldown.SetInterval(data.coolDown);
    cooldown.Reset();
    StartAttackAnimation(data.animationType);
}

void Player::NormalAttack(const AttackData& data) {
    BeginAttack(data, m_normalAttackCoolDown);
}

void Player::Skill1(const AttackData& data) {
    BeginAttack(data, m_skill1CoolDown);
}

void Player::Skill2(const AttackData& data) {
    BeginAttack(data, m_skill2CoolDown);
}

void Player::UpdateLockOn(const EnemyManager& enemyManager)
{
    if (Input::IsActionTrigger(Action::LockOn))
    {
        if (m_lockOnTarget)
            m_lockOnTarget = nullptr;
        else
            m_lockOnTarget = enemyManager.FindLockOnTarget(
                pos, GetForward(), m_layer, 600.0f);
    }

    if (!m_lockOnTarget)
        return;

    const VECTOR targetPosition = m_lockOnTarget->GetPosition();
    if (!m_lockOnTarget->IsActive() ||
        !m_lockOnTarget->IsAlive() ||
        static_cast<int>(targetPosition.y / BLOCK_SIZE) != m_layer)
    {
        m_lockOnTarget = nullptr;
        return;
    }

    VECTOR direction = VSub(targetPosition, pos);
    direction.y = 0.0f;
    const float distance = VSize(direction);
    if (distance <= 0.001f || distance > 600.0f)
    {
        m_lockOnTarget = nullptr;
        return;
    }

    angle.x = atan2f(direction.x, direction.z);
}

void Player::DrawLockOnIndicator() const
{
    if (!m_lockOnTarget)
        return;

    const VECTOR targetPosition = m_lockOnTarget->GetPosition();
    const VECTOR markerPosition = VGet(
        targetPosition.x, targetPosition.y + 220.0f, targetPosition.z);

    DrawSphere3D(
        markerPosition, 24.0f, 12,
        GetColor(255, 220, 40), GetColor(255, 255, 255), TRUE);
}

void Player::ChangeModel(const ModelData& data) {

    if (m_model != 0) {
        MV1DeleteModel(m_model);
    }

    m_model = MV1LoadModel(data.path);

    m_currentAnimNo = WalkAnimation;
    m_animeIndex = MV1AttachAnim(m_model, m_currentAnimNo);
}

VECTOR Player::RotateXZ(VECTOR v)
{
    float cosAngle = cosf(angle.x);
    float sinAngle = sinf(angle.x);

    return VGet(v.x * cosAngle + v.z * sinAngle, v.y, -v.x * sinAngle + v.z * cosAngle);
}

VECTOR Player::CalculatePartPositionFromJoint(VECTOR partOffset, VECTOR jointOffset, float addAngle, float pitchAngle) {
    VECTOR jointToPart = VSub(partOffset, jointOffset);

    // 上下方向の回転
    float pitch = pitchAngle;

    float cosPitch = cosf(pitch);
    float sinPitch = sinf(pitch);

    VECTOR pitched = VGet(
        jointToPart.x,
        jointToPart.y * cosPitch - jointToPart.z * sinPitch,
        jointToPart.y * sinPitch + jointToPart.z * cosPitch
    );

    // プレイヤーの向き + アニメーションの角度
    float rotateAngle = angle.x + addAngle;

    float cosAngle = cosf(rotateAngle);
    float sinAngle = sinf(rotateAngle);

    VECTOR rotated = VGet(
        pitched.x * cosAngle + pitched.z * sinAngle,
        pitched.y,
        -pitched.x * sinAngle + pitched.z * cosAngle
    );

    // 関節のワールド座標
    VECTOR jointPosition =
        VAdd(pos, RotateXZ(jointOffset));

    return VAdd(jointPosition, rotated);
}

void Player::UpdateState() {
    float x = Input::GetAxisLX();
    float y = Input::GetAxisLY();

    if (m_isAttacking) {
        m_state = CharaState::Attack;
    }
    else if (m_isDashing) {
        m_state = CharaState::Dash;
    }
    else if (m_isMoving) {
        m_state = CharaState::Walk;
    }
    else {
        m_state = CharaState::Idle;
    }
}

void Player::StartAttackAnimation(AttackAnimationType type) {
    switch (type) {
    case AttackAnimationType::Cast:
        m_attackTimer.Start(350);
        m_currentAttackAnimNo = DiagonalAnimation;
        break;

    case AttackAnimationType::Swing:
        m_attackTimer.Start(SwingAttackTime);
        m_currentAttackAnimNo = HorizontalAnimation;
        break;

    case AttackAnimationType::Slam:
        m_attackTimer.Start(SlamAttackTime);
        m_currentAttackAnimNo = VerticalAnimation;
        break;

    case AttackAnimationType::Spin:
        m_attackTimer.Start(SpinAttackTime);
        m_currentAttackAnimNo = SpinAnimation;
        break;
    }

    m_isAttacking = true;
}

void Player::UpdateAnimation() {
    int nextAnim = 0;

    const float animSpeed = m_state == CharaState::Dash ? 1.0f : 0.5f;

    switch (m_state) {
    case CharaState::Idle: nextAnim = IdleAnimation; break;
    case CharaState::Dash: nextAnim = WalkAnimation; break;
    case CharaState::Walk: nextAnim = WalkAnimation; break;
    case CharaState::Attack: nextAnim = m_currentAttackAnimNo; break;
    }

    if (nextAnim != m_currentAnimNo) {

        MV1DetachAnim(m_model, m_animeIndex);

        m_animeIndex = MV1AttachAnim(m_model, nextAnim);
        MV1SetAttachAnimBlendRate(m_model, m_animeIndex, 1.0f);

        m_currentAnimNo = nextAnim;
    }

    const float total = MV1GetAttachAnimTotalTime(m_model, m_animeIndex);
    if (m_isAttacking) {
        const float progress = m_attackTimer.GetProgress();
        MV1SetAttachAnimTime(m_model, m_animeIndex, total * progress);

        // Check before ending so a slow frame cannot skip the hit.
        if (m_hitPending && progress >= m_attackData.hitTiming) {
            m_attackData.position = pos;
            m_attackTriggered = true;
            m_hitPending = false;
        }
        if (progress >= 1.0f) {
            m_isAttacking = false;
            m_attackTimer.Stop();
        }
        return;
    }

    float now = MV1GetAttachAnimTime(m_model, m_animeIndex);
    now += animSpeed;
    now = fmod(now, total);

    MV1SetAttachAnimTime(m_model, m_animeIndex, now);
}

int Player::GetLayer() const {
    return m_layer;
}

VECTOR Player::GetForward() const {
    return VGet(sinf(angle.x), 0.0f, cosf(angle.x));
}

void Player::SetCameraAngle(Angle& a) { C_angle = a; }

void Player::SetJob(JobType job) {
    const bool changed = m_jobType != job;
    m_jobType = job;
    switch (job) {
    case JobType::Warrior:
        m_jobData = Warrior;
        break;
    case JobType::Mage:
        m_jobData = Mage;
        if (changed) {
            ChangeModel(mage);
            MV1SetScale(m_model, VGet(0.5f, 0.5f, 0.5f));
        }
        break;
    }

    if (job == JobType::Warrior && changed) {
        ChangeModel(warrior);
        MV1SetScale(m_model, VGet(0.5f, 0.5f, 0.5f));
    }
    m_speed = m_jobData.speed;
}
#pragma endregion