#pragma once
#include"Character.h"
#include"Enemy.h"
#include "BulletManager.h"
#include"AttackData.h"
#include <cstddef>
#include <functional>
#include<memory>
class EnemyManager {
    vector<unique_ptr<Enemy>> enemies;
    vector<int> pool;
    BulletManager playerBullets;
    struct BlastFlash { VECTOR center; float radius; int layer; float age; };
    std::vector<BlastFlash> blastFlashes;
    static constexpr float blastFlashSeconds = 0.22f;
    void SpawnMageBullet(const AttackData& attack, int layer);
public:
    EnemyManager();

    void Init();
    void Clear();
    void Update(Player& player, float seconds);
    void DrawAttackWarnings(int layer) const;
    void UpdateCustom(const std::function<void(Enemy&, std::size_t)>& update);
    void Draw();
    int UpdatePlayerAttacks(const Player& player, float seconds);
    void DrawPlayerBullets(int layer) const;
    void DrawCollisionDebug(int layer = -1) const;

    void ResolveEnemyCollision();

    bool AttackEnemies(const AttackData& attackArea, int layer = -1);
    EnemyMelee* SpawnMelee(VECTOR pos, float speed = 1.0f, int maxHp = 100, int attackPower = 10);

    int GetEnemyCount() const;
    Enemy* GetEnemy(int index);
    const Enemy* GetEnemy(int index) const;

    bool GetEnemyPosition(int index, VECTOR& pos) const;

    const Enemy* FindLockOnTarget(VECTOR origin,VECTOR forward,int layer,float maxDistance) const;
};

extern EnemyManager e;