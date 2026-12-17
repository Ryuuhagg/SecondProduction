#include"EnemyManager.h"
#include"Player.h"
#include "MageBullet.h"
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
    playerBullets.Clear();
    blastFlashes.clear();
    enemies.clear();
    pool.clear();
}

void EnemyManager::Update(Player& player, float seconds) {
    UpdateCustom([&](Enemy& enemy, std::size_t) {
        enemy.SetTargetPosition(player.GetPosition());
        enemy.Update();
    });
    ResolveEnemyCollision();
    for (auto& enemy : enemies)
        enemy->UpdateAttack(player, seconds);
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

void EnemyManager::DrawAttackWarnings(int layer) const
{
    for (const auto& enemy : enemies)
        if (static_cast<int>(enemy->GetPosition().y / BLOCK_SIZE) == layer)
            enemy->DrawAttackWarning();
}

void EnemyManager::DrawCollisionDebug(int layer) const
{
    for (const auto& enemy : enemies) {
        if (!enemy->IsActive() || !enemy->IsAlive()) continue;
        if (layer >= 0 && static_cast<int>(enemy->GetPosition().y / BLOCK_SIZE) != layer)
            continue;
        enemy->DrawCollisionDebug();
    }
}

void EnemyManager::ResolveEnemyCollision() {
    for (size_t i = 0; i < enemies.size(); ++i)
        for (size_t j = i + 1; j < enemies.size(); ++j)
            ResolveEnemyRepulsion(*enemies[i], *enemies[j]);
}

int EnemyManager::UpdatePlayerAttacks(const Player& player, float seconds)
{
    // Advance existing shots even on frames without a new attack.
    for (auto& flash : blastFlashes) flash.age += seconds;
    blastFlashes.erase(std::remove_if(blastFlashes.begin(), blastFlashes.end(),
        [](const BlastFlash& flash) { return flash.age >= blastFlashSeconds; }), blastFlashes.end());
    playerBullets.Update(seconds);
    if (!player.IsAlive()) return 0;
    const AttackData* attack = player.GetTriggeredAttack();
    if (!attack || attack->power <= 0) return 0;

    if (attack->moveType == AttackMoveType::Straight) {
        if (attack->range > 0 && attack->moveSpeed > 0)
            SpawnMageBullet(*attack, player.GetLayer());
        return 0;
    }
    return AttackEnemies(*attack, player.GetLayer()) ? attack->hitStopMs : 0;
}

void EnemyManager::SpawnMageBullet(const AttackData& attack, int layer)
{
    auto bullet = std::make_unique<MageBullet>(attack, layer, *this);
    BulletManager::ImpactHandler impact;
    if (attack.blastRadius > 0.0f) {
        impact = [this, attack](const Bullet& shot) {
            AttackData blast = attack;
            blast.shape = AttackShape::Circle;
            blast.position = shot.Position();
            blast.range = attack.blastRadius;
            AttackEnemies(blast, shot.Layer());
            blastFlashes.push_back({blast.position, blast.range, shot.Layer(), 0.0f});
        };
    }
    playerBullets.Spawn(std::move(bullet), std::move(impact));
}

void EnemyManager::DrawPlayerBullets(int layer) const
{
    playerBullets.Draw(layer);
    for (const auto& flash : blastFlashes) {
        if (flash.layer != layer) continue;
        const float progress = flash.age / blastFlashSeconds;
        const float radius = flash.radius * (0.25f + 0.75f * progress);
        DrawSphere3D(flash.center, radius, 16, GetColor(255, 205, 60),
                     GetColor(255, 95, 35), FALSE);
    }
}

bool EnemyManager::AttackEnemies(const AttackData& attackArea, int layer)
{
    bool hit = false;
    for (auto& enemy : enemies)
    {
        if (!enemy->IsActive() || !enemy->IsAlive())
            continue;

        if (layer >= 0 && static_cast<int>(enemy->GetPosition().y / BLOCK_SIZE) != layer)
            continue;

        if (enemy->IsHitBy(attackArea))
        {
            enemy->ApplyHit(attackArea);
            hit = true;

            printfDx("Enemy Hit\n");
            printfDx("Enemy Hp : %d\n", enemy->GetHp());
        }
    }
    return hit;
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

const Enemy* EnemyManager::FindLockOnTarget(VECTOR origin,VECTOR forward,int layer,float maxDistance) const
{
    if (maxDistance <= 0.0f)
        return nullptr;

    forward.y = 0.0f;
    if (VSize(forward) <= 0.001f)
        return nullptr;
    forward = VNorm(forward);

    const Enemy* nearestEnemy = nullptr;
    float nearestDistance = maxDistance;

    for (int i = 0; i < GetEnemyCount(); ++i)
    {
        const Enemy* enemy = GetEnemy(i);
        if (!enemy || !enemy->IsActive() || !enemy->IsAlive())
            continue;

        const VECTOR enemyPosition = enemy->GetPosition();
        if (static_cast<int>(enemyPosition.y / BLOCK_SIZE) != layer)
            continue;

        VECTOR toEnemy = VSub(enemyPosition, origin);
        toEnemy.y = 0.0f;
        const float distance = VSize(toEnemy);
        if (distance <= 0.001f || distance > nearestDistance)
            continue;

        const float facing = VDot(forward, VScale(toEnemy, 1.0f / distance));
        if (facing < 0.5f)
            continue;

        nearestEnemy = enemy;
        nearestDistance = distance;
    }

    return nearestEnemy;
}
#pragma endregion
