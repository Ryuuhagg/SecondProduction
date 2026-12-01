#include"EnemyManager.h"
#include"MapLoader.h"
#pragma region === EnemyManager ===
EnemyManager::EnemyManager() {
    enemies.reserve(1000);
    pool.reserve(1000);
}

void EnemyManager::Init() {

    enemies.clear();
    pool.clear();

    VECTOR start = GetStartPosition();

    SpawnMelee(VAdd(start, VGet(200.0f, 0.0f, 0.0f)));
    SpawnMelee(VAdd(start, VGet(-200.0f, 0.0f, 0.0f)));
    SpawnMelee(VAdd(start, VGet(0.0f, 0.0f, 200.0f)));
}

void EnemyManager::Update(VECTOR playerPos, Damageable *player) {

    for (auto& e : enemies) {
        e->SetTarget(player);
        e->SetTargetPosition(playerPos);
        e->Update();
    }
    ResolveEnemyCollision();
}

void EnemyManager::Draw() {
    for (auto& enemy : enemies){
        enemy->Draw();
    }
}
// “G“¯m‚ªd‚È‚Á‚Ä‚¢‚½‚ç—£‚·ŠÖ”
void EnemyManager::ResolveEnemyCollision() {
    for (size_t i = 0; i < enemies.size(); ++i)
        for (size_t j = i + 1; j < enemies.size(); ++j)
            ResolveEnemyRepulsion(*enemies[i], *enemies[j]);
}

void EnemyManager::AttackEnemies(const AttackData& attackArea)
{
    for (auto& e : enemies)
    {
        if (!e->IsActive())
            continue;

        if (e->IsHitBy(attackArea))
        {
            e->ApplyHit(attackArea);

            printfDx("Enemy Hit\n");
            printfDx("Enemy Hp : %d\n", e->GetHp());
        }
    }
}

void EnemyManager::SpawnMelee(VECTOR pos)
{
    auto enemy = make_unique<EnemyMelee>();

    enemy->Init(pos);

    enemies.push_back(move(enemy));
}

int EnemyManager::GetEnemyCount() const
{
    return (int)enemies.size();
}

bool EnemyManager::GetEnemyPosition(int index, VECTOR& outPos) const
{
    if (index < 0 || index >= (int)enemies.size())
        return false;

    const Enemy* enemy = enemies[index].get();

    if (!enemy->IsActive())
        return false;

    outPos = enemy->GetPosition();

    return true;
}

#pragma endregion