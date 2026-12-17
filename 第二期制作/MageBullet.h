#pragma once
#include "Bullet.h"
#include "AttackData.h"

class EnemyManager;

class MageBullet final : public Bullet
{
public:
    MageBullet(const AttackData& shot, int layer, EnemyManager& targets);
    void Draw() const override;

private:
    bool OnTravel(VECTOR from, VECTOR to) override;
    AttackData attack;
    EnemyManager& enemies;
};
