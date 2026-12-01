#include "WavePlayback.h"
#include "Map.h"
#include "TurretBullet.h"
#include "ObjectDraw.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <queue>
#include <utility>

namespace
{
// Keep the movement footprint inside one tile so large visual models can still leave edge spawns.
float EnemyMovementRadius(float size)
{
    return (std::min)(80.0f * size, BLOCK_SIZE * 0.45f);
}
}

void WavePlayback::Start(const WaveData& data, int wave, int layer, int goalX, int goalZ)
{
	Stop();
	settings = &data;
	currentWave = wave;
	baseLayer = layer;
	baseX = goalX;
	baseZ = goalZ;
	active = true;
	for (const auto& spawn : data.spawns)
	{
		if (spawn.wave != wave)
			continue;
		const auto* definition = data.FindEnemy(spawn.enemyId);
		const float radius = definition ? EnemyMovementRadius(definition->size) : 80.0f;
		queues.push_back({spawn, spawn.count, 0.0f, FindPath(spawn.x, spawn.z, spawn.layer, radius)});
		totalCount += spawn.count;
		pendingCount += spawn.count;
	}
	enemies.reserve(static_cast<size_t>(totalCount));
}

void WavePlayback::Stop()
{
	settings = nullptr;
	queues.clear();
	enemies.clear();
	turretCooldowns.clear();
	turretFacingAngles.clear();
	bullets.clear();
	currentWave = 0;
	baseLayer = 0;
	baseX = 0;
	baseZ = 0;
	totalCount = 0;
	pendingCount = 0;
	aliveCount = 0;
	defeatedCount = 0;
	elapsed = 0.0f;
	active = false;
}

std::vector<std::pair<int, int>> WavePlayback::FindPath(int startX, int startZ, int layer, float radius) const
{
    std::vector<std::pair<int, int>> path;
    if (!Map::IsMapPosValid(layer, startZ, startX) || !Map::IsMapPosValid(layer, baseZ, baseX))
        return path;
    const auto canOccupy = [&](int x, int z)
    {
        if (!Map::IsMapPosValid(layer, z, x) || Map::FloorMap[layer][z][x] < 0)
            return false;
        if (Map::CanStand(Map::CellToWorldCenter(x), Map::CellToWorldCenter(z), radius, layer))
            return true;
        // The goal may be the base event tile; allow that marker while still rejecting solid obstacles.
        return x == baseX && z == baseZ && Map::WallMapA[layer][z][x] < 0 && Map::WallMapB[layer][z][x] < 0 &&
               Map::CornerMap[layer][z][x] < 0 && Map::DecoMap[layer][z][x] < 0 && Map::CollisionMap[layer][z][x] < 0 &&
               Map::CollisionEdgeMap[layer][z][x] <= 0;
    };
    if (!canOccupy(startX, startZ) || !canOccupy(baseX, baseZ))
        return path;

    constexpr int cellCount = BLOCK_NUM_X * BLOCK_NUM_Z;
    std::array<int, cellCount> previous;
    previous.fill(-1);
    std::queue<int> open;
    const auto encode = [](int x, int z) { return z * BLOCK_NUM_X + x; };
    const int start = encode(startX, startZ), goal = encode(baseX, baseZ);
    previous[start] = start;
    open.push(start);
    const int dx[4] = {1, -1, 0, 0};
    const int dz[4] = {0, 0, 1, -1};
    while (!open.empty() && previous[goal] < 0)
    {
        const int current = open.front();
        open.pop();
        const int x = current % BLOCK_NUM_X, z = current / BLOCK_NUM_X;
        for (int direction = 0; direction < 4; ++direction)
        {
            const int nx = x + dx[direction], nz = z + dz[direction];
            if (!canOccupy(nx, nz))
                continue;
            const int next = encode(nx, nz);
            if (previous[next] >= 0)
                continue;
            previous[next] = current;
            open.push(next);
        }
    }
    if (previous[goal] < 0)
        return path;
    for (int cell = goal;; cell = previous[cell])
    {
        path.emplace_back(cell % BLOCK_NUM_X, cell / BLOCK_NUM_X);
        if (cell == start)
            break;
    }
    std::reverse(path.begin(), path.end());
    return path;
}

void WavePlayback::SpawnDueEnemies()
{
	if (!settings)
		return;
	for (auto& queue : queues)
	{
		while (queue.remaining > 0 && elapsed >= queue.nextSpawnTime)
		{
			const auto* definition = settings->FindEnemy(queue.definition.enemyId);
			if (definition)
			{
				RuntimeEnemy enemy;
				enemy.definition = *definition;
				const VECTOR spawnPosition = VGet(Map::CellToWorldCenter(queue.definition.x),
				                                  queue.definition.layer * BLOCK_SIZE + 8,
				                                  Map::CellToWorldCenter(queue.definition.z));
				enemy.combat = std::make_unique<EnemyMelee>(0.0f, definition->hp);
				enemy.combat->Init(spawnPosition);
				enemy.combat->SetRadius(EnemyMovementRadius(definition->size));
				enemy.path = queue.path;
				enemy.pathIndex = 0;
				enemies.push_back(std::move(enemy));
				++aliveCount;
			}
			--queue.remaining;
			--pendingCount;
			queue.nextSpawnTime += queue.definition.interval;
			if (queue.definition.interval > 0.0f && elapsed < queue.nextSpawnTime)
				break;
		}
	}
}

void WavePlayback::ApplyPlayerAttack(const Player& player, Build& build)
{
	if (!player.IsAlive() || !player.IsAttackTriggered())
		return;
	const auto& attack = player.GetAttackArea();
	if (attack.power <= 0)
		return;
	for (auto& enemy : enemies)
	{
		if (!enemy.combat->IsActive() || static_cast<int>(enemy.combat->GetPosition().y / BLOCK_SIZE) != player.GetLayer())
			continue;
		if (!enemy.combat->IsHitBy(attack))
			continue;
		// Reuse the normal Enemy::ApplyHit damage and hit-reaction behavior.
		enemy.combat->ApplyHit(attack);
		if (!enemy.combat->IsAlive())
		{
			enemy.combat->Update();
			--aliveCount;
			++defeatedCount;
			build.AddReward(enemy.definition.reward);
		}
	}
}

void WavePlayback::UpdateTurrets(float seconds, Build& build)
{
	const auto& objects = build.Objects();
	if (turretCooldowns.size() < objects.size())
		turretCooldowns.resize(objects.size(), 0.0f);
	const size_t previousTurretCount = turretFacingAngles.size();
	if (turretFacingAngles.size() < objects.size())
	{
		turretFacingAngles.resize(objects.size(), 0.0f);
		for (size_t i = previousTurretCount; i < objects.size(); ++i)
			turretFacingAngles[i] = (objects[i].rotation & 3) * DX_PI_F * 0.5f;
	}
	for (size_t i = 0; i < objects.size(); ++i)
	{
		turretCooldowns[i] = (std::max)(0.0f, turretCooldowns[i] - seconds);
		const auto* definition = build.FindDefinition(objects[i].definitionId);
		if (!definition || definition->kind != PlaceableKind::Turret || definition->damage <= 0 ||
	    turretCooldowns[i] > 0.0f)
			continue;
		const VECTOR center = VGet(Map::CellToWorldCenter(objects[i].x), baseLayer * BLOCK_SIZE + 8,
		                           Map::CellToWorldCenter(objects[i].y));
		RuntimeEnemy* target = nullptr;
		float nearest = BLOCK_SIZE * 4.0f;
		for (auto& enemy : enemies)
		{
			if (!enemy.combat->IsActive() || enemy.definition.modelId < 0 ||
			    static_cast<int>(enemy.combat->GetPosition().y / BLOCK_SIZE) != baseLayer)
				continue;
			const float distance = VSize(VSub(enemy.combat->GetPosition(), center));
			if (distance < nearest)
			{
				nearest = distance;
				target = &enemy;
			}
		}
		if (!target)
			continue;
		const VECTOR toTarget = VSub(target->combat->GetPosition(), center);
		turretFacingAngles[i] = ObjectDraw::TurretYawFromDirection(toTarget);
		const int modelHandle = definition->modelId >= 0 && definition->modelId < MODEL_MAX
			? Map::modelHandles[definition->modelId] : -1;
		const VECTOR muzzle = ObjectDraw::TurretMuzzlePosition(modelHandle, center, turretFacingAngles[i]);
		const VECTOR targetPosition = VAdd(target->combat->GetPosition(), VGet(0.0f, 100.0f * target->definition.size, 0.0f));
		bullets.push_back(std::make_unique<TurretBullet>(muzzle, targetPosition, baseLayer));
		target->combat->Damage(definition->damage);
		turretCooldowns[i] = 0.8f;
		if (!target->combat->IsAlive())
		{
			target->combat->Deactivate();
			--aliveCount;
			++defeatedCount;
			build.AddReward(target->definition.reward);
		}
	}
}

void WavePlayback::MoveEnemies(float seconds, Build& build)
{
    for (auto& enemy : enemies)
    {
        if (!enemy.combat->IsActive() || enemy.path.empty())
            continue;
        const VECTOR position = enemy.combat->GetPosition();
        while (enemy.pathIndex + 1 < enemy.path.size())
        {
            const auto& nextWaypoint = enemy.path[enemy.pathIndex + 1];
            const float dx = position.x - Map::CellToWorldCenter(nextWaypoint.first);
            const float dz = position.z - Map::CellToWorldCenter(nextWaypoint.second);
            if (dx * dx + dz * dz > 24.0f * 24.0f)
                break;
            ++enemy.pathIndex;
        }
        VECTOR target = VGet(Map::CellToWorldCenter(baseX), position.y, Map::CellToWorldCenter(baseZ));
        float stopDistance = 80.0f;
        if (enemy.pathIndex + 1 < enemy.path.size())
        {
            const auto& waypoint = enemy.path[enemy.pathIndex + 1];
            target = VGet(Map::CellToWorldCenter(waypoint.first), position.y, Map::CellToWorldCenter(waypoint.second));
            stopDistance = 0.0f;
        }
        enemy.combat->SetTargetPosition(target);
        enemy.combat->SetMoveStopDistance(stopDistance);
        enemy.combat->SetMoveSpeed((std::max)(0.0f, enemy.definition.speed) * seconds);
        // Follow a grid route through standable cells instead of steering through walls.
        enemy.combat->Update();
    }

    std::vector<VECTOR> positionsBeforeSeparation(enemies.size());
    for (size_t i = 0; i < enemies.size(); ++i)
        positionsBeforeSeparation[i] = enemies[i].combat->GetPosition();
    for (size_t i = 0; i < enemies.size(); ++i)
        for (size_t j = i + 1; j < enemies.size(); ++j)
            ResolveEnemyRepulsion(*enemies[i].combat, *enemies[j].combat);
    for (size_t i = 0; i < enemies.size(); ++i)
    {
        auto& enemy = enemies[i];
        if (!enemy.combat->IsActive())
            continue;
        const VECTOR position = enemy.combat->GetPosition();
        const int layer = static_cast<int>(position.y / BLOCK_SIZE);
        if (!Map::CanStand(position.x, position.z, enemy.combat->GetRadius(), layer))
            enemy.combat->AddPosition(VSub(positionsBeforeSeparation[i], position));
    }

    for (auto& enemy : enemies)
    {
        if (!enemy.combat->IsActive())
            continue;
        const VECTOR position = enemy.combat->GetPosition();
        VECTOR toBase = VSub(VGet(Map::CellToWorldCenter(baseX), position.y, Map::CellToWorldCenter(baseZ)), position);
        toBase.y = 0.0f;
        if (static_cast<int>(position.y / BLOCK_SIZE) == baseLayer && VSize(toBase) <= 80.0f)
        {
            enemy.combat->Deactivate();
            --aliveCount;
            build.DamageBase(enemy.definition.damage);
        }
    }
}

void WavePlayback::ApplyEnemyContact(float seconds, Player& player)
{
    const VECTOR playerPosition = player.GetPosition();
    for (auto& enemy : enemies)
    {
        if (!enemy.combat->IsActive() || static_cast<int>(enemy.combat->GetPosition().y / BLOCK_SIZE) != player.GetLayer())
            continue;
        enemy.attackCooldown = (std::max)(0.0f, enemy.attackCooldown - seconds);
        if (!player.IsAlive() || enemy.attackCooldown > 0.0f)
            continue;
        const VECTOR delta = VSub(enemy.combat->GetPosition(), playerPosition);
        if (VSize(delta) <= 180.0f)
        {
            player.Damage((std::max)(1, enemy.definition.damage));
            enemy.attackCooldown = 1.0f;
        }
    }
}

void WavePlayback::Update(float seconds, Player& player, Build& build)
{
	if (!active || !std::isfinite(seconds))
		return;
	seconds = (std::max)(0.0f, (std::min)(seconds, 0.1f));
	for (auto& bullet : bullets)
		bullet->Update(seconds);
	bullets.erase(std::remove_if(bullets.begin(), bullets.end(),
	                             [](const std::unique_ptr<Bullet>& bullet) { return !bullet->IsActive(); }),
	              bullets.end());
	elapsed += seconds;
	SpawnDueEnemies();
	ApplyPlayerAttack(player, build);
	if (seconds <= 0.0f)
		return;
	UpdateTurrets(seconds, build);
	MoveEnemies(seconds, build);
}

void WavePlayback::DrawEnemy(const RuntimeEnemy& enemy) const
{
	const int modelId = enemy.definition.modelId;
	if (modelId < 0 || modelId >= MODEL_MAX)
		return;
	const int handle = Map::modelHandles[modelId];
	if (handle < 0)
		return;
	const auto oldPosition = MV1GetPosition(handle);
	const auto oldRotation = MV1GetRotationXYZ(handle);
	const auto oldScale = MV1GetScale(handle);
	const auto oldDiffuse = MV1GetDifColorScale(handle);
	const auto oldAmbient = MV1GetAmbColorScale(handle);
	const COLOR_F tint = GetColorF(1, 1, 1, 1);
	MV1SetPosition(handle, enemy.combat->GetPosition());
	MV1SetRotationXYZ(handle, VGet(0, enemy.combat->GetFacingAngle() + DX_PI_F, 0));
	MV1SetScale(handle, VScale(oldScale, enemy.definition.size));
	MV1SetDifColorScale(handle, tint);
	MV1SetAmbColorScale(handle, tint);
	MV1DrawModel(handle);
	MV1SetPosition(handle, oldPosition);
	MV1SetRotationXYZ(handle, oldRotation);
	MV1SetScale(handle, oldScale);
	MV1SetDifColorScale(handle, oldDiffuse);
	MV1SetAmbColorScale(handle, oldAmbient);

	// 敵のサイズに合わせた小さなHPバーを、モデルの頭上に表示する。
	const VECTOR position = enemy.combat->GetPosition();
	const float scale = (std::max)(0.75f, enemy.definition.size);
	const float barWidth = (std::min)(360.0f, 150.0f * scale);
	const float barHeight = 18.0f;
	const float barDepth = 24.0f;
	const float barY = position.y + 300.0f * scale;
	const float hpRate = (std::max)(0.0f, (std::min)(1.0f,
		static_cast<float>(enemy.combat->GetHp()) / (std::max)(1, enemy.combat->GetMaxHp())));
	const float left = position.x - barWidth * 0.5f;
	const float front = position.z - barDepth * 0.5f;
	DrawCube3D(VGet(left, barY, front), VGet(left + barWidth, barY + barHeight, front + barDepth),
	           GetColor(36, 40, 46), GetColor(15, 17, 20), TRUE);
	if (hpRate > 0.0f)
	{
		const int red = static_cast<int>(255.0f * (1.0f - hpRate));
		const int green = static_cast<int>(210.0f * hpRate);
		DrawCube3D(VGet(left, barY, front), VGet(left + barWidth * hpRate, barY + barHeight, front + barDepth),
		           GetColor(red, green, 55), GetColor(red / 2, green / 2, 25), TRUE);
	}

}

void WavePlayback::Draw(int visibleLayer) const
{
	if (!active)
		return;
	const int lighting = GetLightEnable();
	SetUseLighting(FALSE);
	SetLightEnable(FALSE);
	for (const auto& enemy : enemies)
		if (enemy.combat->IsActive() && static_cast<int>(enemy.combat->GetPosition().y / BLOCK_SIZE) == visibleLayer)
			DrawEnemy(enemy);
	for (const auto& bullet : bullets)
		if (bullet->Layer() == visibleLayer)
			bullet->Draw();
	SetLightEnable(lighting);
	SetUseLighting(TRUE);
}
