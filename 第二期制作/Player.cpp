#include"Player.h"
#include"MapLoader.h"
#include"Input.h"
#include"GameObjects.h"
#pragma region === Player ===
Player::Player() :Character(10, 10000), m_normalAttackCoolDown(1000), m_skill1CoolDown(1000),m_skill2CoolDown(1000)
{
    Init();
}
Player::~Player() {
    MV1DeleteModel(m_model);
}

void Player::Init() {
    ChangeModel(warrior);
    MV1SetScale(m_model, VGet(0.5f, 0.5f, 0.5f));
    pos = GetStartPosition();

    angle = { 0.0f, 1.5f };
    SetJob(JobType::Warrior);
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
    m_triggeredAttackType = PlayerAttackType::None;
    m_attackTimer.Stop();
}

void Player::Update() {
    m_attackTriggered = false;
    m_triggeredAttackType = PlayerAttackType::None;
    m_isMoving = false;
    

    if (Input::IsActionTrigger(Action::Attack)) {
        NormalAttack(WarriorSwingAttackArea);
    }

    if (Input::IsActionTrigger(Action::Skill1)) {
        Skill1(WarriorSlamAttackArea);
    }

    if (Input::IsActionTrigger(Action::Skill2)) {
        Skill2(WarriorSpinAttackArea);
    }

    if(!m_isAttacking)
        Move();

    UpdateState();
    UpdateAnimation();

    MV1SetPosition(m_model, pos);
    MV1SetRotationXYZ(m_model, VGet(0, angle.x + DX_PI_F, 0));


    if (m_isAttacking && m_attackTimer.IsFinished()) {
        m_isAttacking = false;
        m_attackTimer.Stop();
    }

}

void Player::Draw() {
    int oldLighting = GetLightEnable();

    SetUseLighting(FALSE);
    SetLightEnable(FALSE);
    MV1DrawModel(m_model);
    SetLightEnable(oldLighting);
    SetUseLighting(TRUE);
    switch (m_triggeredAttackType) {
    case PlayerAttackType::Normal:
        DrawAttackArea(m_normalAttackData);
        break;
    case PlayerAttackType::Skill1:
        DrawAttackArea(m_skill1AttackData);
        break;
    case PlayerAttackType::Skill2:
        DrawAttackArea(m_skill2AttackData);
        break;
    }
}

void Player::Move() {
    float x = Input::GetAxisLX();
    float y = Input::GetAxisLY();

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

    if (length > 0.1f) {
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
    pos = ResolvePlayerMapCollisionForPlayer(pos, nextPos, playerRadius, y, m_layer);

}

void Player::NormalAttack(const AttackData& data) {
    if (!m_normalAttackCoolDown.IsReady()) {
        return;
    }
    m_attackTriggered = true;
    m_triggeredAttackType = PlayerAttackType::Normal;

    m_normalAttackData = data;

    m_normalAttackData.position = pos;
    m_normalAttackData.forward = GetForward();
    m_normalAttackData.power += m_jobData.attackPower;

    m_normalAttackCoolDown.SetInterval(m_normalAttackData.coolDown);
    m_normalAttackCoolDown.Reset();

    StartAttackAnimation(data.animationType);
}

void Player::Skill1(const AttackData& data) {
    if (!m_skill1CoolDown.IsReady()) {
        return;
    }
    m_attackTriggered = true;
    m_triggeredAttackType = PlayerAttackType::Skill1;

    m_skill1AttackData = data;

    m_skill1AttackData.position = pos;
    m_skill1AttackData.forward = GetForward();
    m_skill1AttackData.power += m_jobData.attackPower;

    m_skill1CoolDown.SetInterval(m_skill1AttackData.coolDown);
    m_skill1CoolDown.Reset();

    StartAttackAnimation(data.animationType);
}

void Player::Skill2(const AttackData& data) {
    if (!m_skill2CoolDown.IsReady()) {
        return;
    }
    m_attackTriggered = true;
    m_triggeredAttackType = PlayerAttackType::Skill2;

    m_skill2AttackData = data;

    m_skill2AttackData.position = pos;
    m_skill2AttackData.forward = GetForward();
    m_skill2AttackData.power += m_jobData.attackPower;

    m_skill2CoolDown.SetInterval(m_skill2AttackData.coolDown);
    m_skill2CoolDown.Reset();

    StartAttackAnimation(data.animationType);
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

    float animSpeed = 0.5f;
    if (m_state == CharaState::Attack||m_state == CharaState::Dash) {
        animSpeed = 1.0f;
    }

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

    float now = MV1GetAttachAnimTime(m_model, m_animeIndex);
    float total = MV1GetAttachAnimTotalTime(m_model, m_animeIndex);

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
    switch (job) {
    case JobType::Warrior:
        m_jobData = Warrior;
        break;
    case JobType::Mage:
        m_jobData = Mage;
        break;
    }

    m_speed = m_jobData.speed;
}
#pragma endregion