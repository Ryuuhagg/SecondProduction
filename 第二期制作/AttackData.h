#pragma once
#include"DxLib.h"
enum class AttackShape
{
    Cone,       // ‘O•ûîŒ`
    Circle,     // üˆÍ
    RectAngle,  // ‘O•û’·•ûŒ`
};

enum class AttackMoveType {
    None,       // ‚»‚Ìê‚ÅUŒ‚”»’è
    Straight    // ‚Ü‚Á‚·‚®”ò‚Ô
};

enum class AttackAnimationType {
    Swing,      // ‰¡U‚è
    Slam,       // ’@‚«‚Â‚¯
    Thrust,     // “Ë‚«
    Spin,       // ‰ñ“]
    Cast        // –‚–@
};

struct AttackData
{
    AttackShape shape = AttackShape::Cone;
    AttackMoveType moveType = AttackMoveType::None;
    VECTOR position = VGet(0, 0, 0);
    VECTOR forward = VGet(0, 0, 0);

    float range = 0.0f;
    float dotThreshold = 0.0f;

    int power = 0;
    int coolDown = 0;

    AttackAnimationType animationType = AttackAnimationType::Swing;

    float moveSpeed = 0.0f;
    float radius = 0.0f;

    float knockback = 0.0f;
    int stunFrames = 0;

    bool Contains(VECTOR targetPos) const;
};

void DrawAttackArea(const AttackData& attack);

extern AttackData WarriorSwingAttackArea;
extern AttackData WarriorSlamAttackArea;
extern AttackData WarriorSpinAttackArea;