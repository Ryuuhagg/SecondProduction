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

void Player::Update() {
    m_attackTriggered = false;
    m_isMoving = false;
    

    if (Input::IsActionTrigger(Action::Attack)) {
        NormalAttack();
    }

    if(!m_isAttacking)
        Move();

    UpdateState();
    UpdateAnimation();

    MV1SetPosition(m_model, pos);
    MV1SetRotationXYZ(m_model, VGet(0, angle.x + DX_PI_F, 0));

    SetGameLoadedLayer(m_layer);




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

void Player::NormalAttack() {
    if (!m_normalAttackCoolDown.IsReady()) {
        return;
    }
    m_attackTriggered = true;

    m_attackData = WarriorSwingAttackArea;

    m_attackData.position = pos;
    m_attackData.forward = GetForward();
    m_attackData.power += m_jobData.attackPower;
    m_normalAttackCoolDown.SetInterval(m_attackData.coolDown);
    m_normalAttackCoolDown.Reset();

    switch (m_attackData.animationType) {
    case AttackAnimationType::Swing:
        m_attackTimer.Start(SwingAttackTime);
        m_currentAttackAnimNo = HorizontalAnimation;
        break;
    case AttackAnimationType::Slam:
        m_attackTimer.Start(SlamAttackTime);
        m_currentAttackAnimNo = VerticalAnimation;
        break;
    }
    m_isAttacking = true;
}

void Player::Skill1() {
    if (!m_skill1CoolDown.IsReady()) {
        return;
    }
    m_attackTriggered = true;

    m_attackData = WarriorSwingAttackArea;

    m_attackData.position = pos;
    m_attackData.forward = GetForward();
    m_attackData.power += m_jobData.attackPower;
    m_normalAttackCoolDown.SetInterval(m_attackData.coolDown);
    m_normalAttackCoolDown.Reset();

    m_isAttacking = true;
    //m_attackTimer.Start(m_attackData.animationTime);
}

void Player::Skill2() {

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
    else if (m_isMoving) {
        m_state = CharaState::Walk;
    }
    else {
        m_state = CharaState::Idle;
    }
}

void Player::UpdateAnimation() {
    int nextAnim = 0;

    float animSpeed = 0.5f;
    if (m_state == CharaState::Attack) {
        animSpeed = 1.0f;
    }

    switch (m_state) {
    case CharaState::Idle: nextAnim = IdleAnimation; break;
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