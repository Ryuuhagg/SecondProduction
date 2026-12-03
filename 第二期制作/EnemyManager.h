#pragma once
#include"Character.h"
#include"Enemy.h"
#include"AttackData.h"
#include <cstddef>
#include <functional>
#include<memory>
class EnemyManager {
    vector<unique_ptr<Enemy>> enemies;
    vector<int> pool;
public:
    EnemyManager();

    void Init();
    void Clear();
    void Update(VECTOR playerPos, Damageable *player);
    void UpdateCustom(const std::function<void(Enemy&, std::size_t)>& update);
    void Draw();

    void ResolveEnemyCollision();

    void AttackEnemies(const AttackData& attackArea, int layer = -1);
    EnemyMelee* SpawnMelee(VECTOR pos, float speed = 1.0f, int maxHp = 100, int attackPower = 10);

    int GetEnemyCount() const;
    Enemy* GetEnemy(int index);
    const Enemy* GetEnemy(int index) const;

    bool GetEnemyPosition(int index, VECTOR& pos) const;
};

extern EnemyManager e;