#include"EnemyManager.h"
#include"MapLoader.h"
#pragma region === EnemyManager ===
EnemyManager::EnemyManager() {
    enemies.reserve(1000);
    pool.reserve(1000);
}

void EnemyManager::Init() {
    Clear();

    VECTOR start = GetStartPosition();

    SpawnMelee(VAdd(start, VGet(200.0f, 0.0f, 0.0f)));
    SpawnMelee(VAdd(start, VGet(-200.0f, 0.0f, 0.0f)));
    SpawnMelee(VAdd(start, VGet(0.0f, 0.0f, 200.0f)));
}

void EnemyManager::Clear() {
    enemies.clear();
    pool.clear();
}

void EnemyManager::Update(VECTOR playerPos, Damageable *player) {
    UpdateCustom([&](Enemy& enemy, std::size_t) {
        enemy.SetTarget(player);
        enemy.SetTargetPosition(playerPos);
        enemy.Update();
    });
    ResolveEnemyCollision();
}

void EnemyManager::UpdateCustom(const std::function<void(Enemy&, std::size_t)>& update) {
    if (!update)
        return;

    for (std::size_t i = 0; i < enemies.size(); ++i) {
        if (enemies[i]->IsActive())
            update(*enemies[i], i);
    }
}

void EnemyManager::Draw() {
    for (auto& enemy : enemies) {
        enemy->Draw();
    }
}

void EnemyManager::ResolveEnemyCollision() {
    for (size_t i = 0; i < enemies.size(); ++i)
        for (size_t j = i + 1; j < enemies.size(); ++j)
            ResolveEnemyRepulsion(*enemies[i], *enemies[j]);
}

void EnemyManager::AttackEnemies(const AttackData& attackArea, int layer)
{
    for (auto& enemy : enemies)
    {
        if (!enemy->IsActive() || !enemy->IsAlive())
            continue;

        if (layer >= 0 && static_cast<int>(enemy->GetPosition().y / BLOCK_SIZE) != layer)
            continue;

        if (enemy->IsHitBy(attackArea))
        {
            enemy->ApplyHit(attackArea);

            printfDx("Enemy Hit\n");
            printfDx("Enemy Hp : %d\n", enemy->GetHp());
        }
    }
}

EnemyMelee* EnemyManager::SpawnMelee(VECTOR pos, float speed, int maxHp, int attackPower)
{
    auto enemy = make_unique<EnemyMelee>(speed, maxHp);
    enemy->Init(pos);
    enemy->SetAttackPower(attackPower);

    EnemyMelee* spawnedEnemy = enemy.get();
    enemies.push_back(move(enemy));
    return spawnedEnemy;
}

int EnemyManager::GetEnemyCount() const
{
    return static_cast<int>(enemies.size());
}

Enemy* EnemyManager::GetEnemy(int index)
{
    if (index < 0 || index >= static_cast<int>(enemies.size()))
        return nullptr;
    return enemies[index].get();
}

const Enemy* EnemyManager::GetEnemy(int index) const
{
    if (index < 0 || index >= static_cast<int>(enemies.size()))
        return nullptr;
    return enemies[index].get();
}

bool EnemyManager::GetEnemyPosition(int index, VECTOR& outPos) const
{
    const Enemy* enemy = GetEnemy(index);
    if (!enemy || !enemy->IsActive())
        return false;

    outPos = enemy->GetPosition();
    return true;
}

#pragma endregion
