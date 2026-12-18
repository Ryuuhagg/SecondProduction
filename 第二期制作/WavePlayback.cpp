#include "WavePlayback.h"
#include "Map.h"
#include "TurretBullet.h"
#include "ObjectDraw.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <limits>
#include <queue>
#include <utility>
#include <tuple>

extern int GameWallMapA[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameWallRotA[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameWallColorMapA[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameCollisionMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameCollisionBoxOffsetXMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameCollisionBoxOffsetZMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameCollisionBoxSizeXMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameCollisionBoxSizeZMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];

namespace
{
// 移動範囲を1タイル以内に保ち、大きいモデルでも端の出現位置から移動できるようにする。
float EnemyMovementRadius(float size)
{
    return (std::min)(100.0f * size, BLOCK_SIZE * 0.45f);
}
}

void WavePlayback::Start(const WaveData& data, int wave, int layer, int goalX, int goalZ, const Build& build)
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
		queues.push_back({spawn, spawn.count, spawn.startDelay, FindPath(spawn.x, spawn.z, spawn.layer, radius, baseX, baseZ, build)});
		totalCount += spawn.count;
		pendingCount += spawn.count;
	}
	long long initialHP = 0;
	for (const auto& spawn : queues)
	{
		const auto* definition = data.FindEnemy(spawn.definition.enemyId);
		if (definition)
			initialHP += static_cast<long long>((std::max)(0, definition->hp)) * spawn.definition.count;
	}
	totalEnemyHP = static_cast<int>((std::min)(initialHP, static_cast<long long>((std::numeric_limits<int>::max)())));
	enemies.reserve(static_cast<size_t>(totalCount));
}

void WavePlayback::Stop()
{
    settings = nullptr;
    queues.clear();
    bulletManager.Clear();
    enemies.clear();
    enemyManager.Clear();
    turretCooldowns.clear();
    turretFacingAngles.clear();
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

std::vector<std::pair<int, int>> WavePlayback::FindPath(int startX, int startZ, int layer, float radius, int goalX, int goalZ, const Build& build) const
{
    std::vector<std::pair<int, int>> path;
    if (!Map::IsMapPosValid(layer, startZ, startX) || !Map::IsMapPosValid(layer, goalZ, goalX))
        return path;
    const auto canOccupy = [&](int x, int z)
    {
        if (!Map::IsMapPosValid(layer, z, x) || Map::FloorMap[layer][z][x] < 0)
            return false;
        // Player-placed walls stay in the route so enemies can reach and destroy them.
        if (build.HasObjectAt(x, z))
            return true;
        if (Map::CanStand(Map::CellToWorldCenter(x), Map::CellToWorldCenter(z), radius, layer))
            return true;
        // ゴールが拠点イベントのマスなら通行を許可する。ただし、固体障害物がある場合は許可しない。
        return x == goalX && z == goalZ && Map::WallMapA[layer][z][x] < 0 && Map::WallMapB[layer][z][x] < 0 &&
               Map::CornerMap[layer][z][x] < 0 && Map::DecoMap[layer][z][x] < 0 && Map::CollisionMap[layer][z][x] < 0 &&
               Map::CollisionEdgeMap[layer][z][x] <= 0;
    };
    if (!canOccupy(startX, startZ) || !canOccupy(goalX, goalZ))
        return path;

    constexpr int cellCount = BLOCK_NUM_X * BLOCK_NUM_Z;
    std::array<int, cellCount> previous;
    previous.fill(-1);
    std::queue<int> open;
    const auto encode = [](int x, int z) { return z * BLOCK_NUM_X + x; };
    const int start = encode(startX, startZ), goal = encode(goalX, goalZ);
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

std::vector<VECTOR> WavePlayback::EnemyPositions() const
{
    std::vector<VECTOR> positions;
    positions.reserve(enemies.size());
    for (const auto& enemy : enemies)
        if (enemy.combat->IsActive() && enemy.combat->IsAlive())
            positions.push_back(enemy.combat->GetPosition());
    return positions;
}

int WavePlayback::RemainingEnemyHP() const
{
    long long remainingHP = 0;
    for (const auto& enemy : enemies)
        if (enemy.combat->IsActive() && enemy.combat->IsAlive())
            remainingHP += (std::max)(0, enemy.combat->GetHp());
    for (const auto& queue : queues)
    {
        if (queue.remaining <= 0 || !settings)
            continue;
        const auto* definition = settings->FindEnemy(queue.definition.enemyId);
        if (definition)
            remainingHP += static_cast<long long>((std::max)(0, definition->hp)) * queue.remaining;
    }
    return static_cast<int>((std::min)(remainingHP, static_cast<long long>((std::numeric_limits<int>::max)())));
}

std::vector<std::vector<VECTOR>> WavePlayback::PreviewRoutes(const WaveData& data, int wave, int layer,
                                                                int goalX, int goalZ, const Build& build) const
{
    std::vector<std::vector<VECTOR>> routes;
    std::vector<std::tuple<int, int, int>> seenSpawns;
    for (const auto& spawn : data.spawns)
    {
        if (spawn.wave != wave || spawn.layer != layer)
            continue;
        const auto key = std::make_tuple(spawn.layer, spawn.x, spawn.z);
        if (std::find(seenSpawns.begin(), seenSpawns.end(), key) != seenSpawns.end())
            continue;
        seenSpawns.push_back(key);
        const auto* definition = data.FindEnemy(spawn.enemyId);
        const float radius = definition ? EnemyMovementRadius(definition->size) : 80.0f;
        const auto cells = FindPath(spawn.x, spawn.z, layer, radius, goalX, goalZ, build);
        if (cells.empty())
            continue;
        std::vector<VECTOR> route;
        route.reserve(cells.size());
        for (const auto& cell : cells)
            route.push_back(VGet(Map::CellToWorldCenter(cell.first), spawn.layer * BLOCK_SIZE + 28.0f,
                                 Map::CellToWorldCenter(cell.second)));
        routes.push_back(std::move(route));
    }
    return routes;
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
				enemy.combat = enemyManager.SpawnMelee(spawnPosition, 0.0f, definition->hp, (std::max)(1, definition->damage));
				enemy.combat->SetRadius(EnemyMovementRadius(definition->size));
				enemy.path = queue.path;
				enemy.pathIndex = 0;
				enemies.push_back(std::move(enemy));
				++aliveCount;
			}
			--queue.remaining;
			--pendingCount;
			const float interval = queue.definition.interval > 0.0f ? queue.definition.interval : 1.0f;
			queue.nextSpawnTime += interval;
			if (elapsed < queue.nextSpawnTime)
				break;
		}
	}
}

void WavePlayback::CollectPlayerDefeats(Build& build)
{
    for (auto& enemy : enemies)
    {
        if (!enemy.combat->IsActive() || enemy.combat->IsAlive())
            continue;
        enemy.combat->Update();
        --aliveCount;
        ++defeatedCount;
        build.AddReward(enemy.definition.reward);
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
		EnemyMelee* targetCombat = target->combat;
		const int damage = definition->damage;
		const int reward = target->definition.reward;
		bulletManager.Spawn(std::make_unique<TurretBullet>(muzzle, targetPosition, baseLayer),
		                   [this, targetCombat, damage, reward, &build](const Bullet&)
		                   {
			                   if (!targetCombat || !targetCombat->IsActive() || !targetCombat->IsAlive())
				                   return;
			                   targetCombat->Damage(damage);
			                   if (!targetCombat->IsAlive())
			                   {
				                   targetCombat->Deactivate();
				                   --aliveCount;
				                   ++defeatedCount;
				                   build.AddReward(reward);
			                   }
		                   });
		turretCooldowns[i] = 0.8f;
	}
}

void WavePlayback::MoveEnemies(float seconds, Build& build)
{
    for (auto& enemy : enemies)
    {
        if (!enemy.combat->IsActive())
            continue;

        enemy.objectAttackCooldown = (std::max)(0.0f, enemy.objectAttackCooldown - seconds);
        enemy.baseAttackCooldown = (std::max)(0.0f, enemy.baseAttackCooldown - seconds);
        const VECTOR position = enemy.combat->GetPosition();
        const int layer = static_cast<int>(position.y / BLOCK_SIZE);

        // Keep attacking the current turret until it is destroyed; otherwise choose the nearest one.
        int targetX = -1;
        int targetZ = -1;
        if (enemy.targetingTurret && build.HasObjectAt(enemy.targetX, enemy.targetZ))
        {
            const auto existing = std::find_if(build.Objects().begin(), build.Objects().end(), [&](const PlacedObject& object)
            {
                const auto* definition = build.FindDefinition(object.definitionId);
                return object.x == enemy.targetX && object.y == enemy.targetZ &&
                       definition && definition->kind == PlaceableKind::Turret;
            });
            if (existing != build.Objects().end())
            {
                targetX = existing->x;
                targetZ = existing->y;
            }
        }
        if (targetX < 0)
        {
            float nearestDistance = (std::numeric_limits<float>::max)();
            for (const auto& object : build.Objects())
            {
                const auto* definition = build.FindDefinition(object.definitionId);
                if (!definition || definition->kind != PlaceableKind::Turret)
                    continue;
                const float dx = Map::CellToWorldCenter(object.x) - position.x;
                const float dz = Map::CellToWorldCenter(object.y) - position.z;
                const float distance = dx * dx + dz * dz;
                if (distance < nearestDistance)
                {
                    nearestDistance = distance;
                    targetX = object.x;
                    targetZ = object.y;
                }
            }
        }

        const bool wantsTurret = targetX >= 0;
        int goalX = wantsTurret ? targetX : baseX;
        int goalZ = wantsTurret ? targetZ : baseZ;
        if (enemy.targetX != goalX || enemy.targetZ != goalZ ||
            enemy.targetingTurret != wantsTurret || enemy.path.empty())
        {
            const int cellX = Map::WorldToCell(position.x);
            const int cellZ = Map::WorldToCell(position.z);
            auto newPath = FindPath(cellX, cellZ, layer, enemy.combat->GetRadius(), goalX, goalZ, build);
            if (wantsTurret && newPath.empty())
            {
                goalX = baseX;
                goalZ = baseZ;
                newPath = FindPath(cellX, cellZ, layer, enemy.combat->GetRadius(), goalX, goalZ, build);
                enemy.targetingTurret = false;
            }
            else
            {
                enemy.targetingTurret = wantsTurret;
            }
            enemy.targetX = goalX;
            enemy.targetZ = goalZ;
            enemy.path = std::move(newPath);
            enemy.pathIndex = 0;
        }

        if (enemy.path.empty())
            continue;
        const size_t targetIndex = (std::min)(enemy.pathIndex + 1, enemy.path.size() - 1);
        const auto targetCell = enemy.path[targetIndex];
        if (build.HasObjectAt(targetCell.first, targetCell.second) && enemy.objectAttackCooldown <= 0.0f)
        {
            build.DamageObjectAt(targetCell.first, targetCell.second, (std::max)(1, enemy.definition.damage));
            enemy.combat->TriggerAttackAnimation();
            if (!build.HasObjectAt(targetCell.first, targetCell.second))
            {
                Map::WallMapA[layer][targetCell.second][targetCell.first] = -1;
                Map::WallRotA[layer][targetCell.second][targetCell.first] = 0;
                Map::WallColorMapA[layer][targetCell.second][targetCell.first] = 0;
                Map::CollisionMap[layer][targetCell.second][targetCell.first] = -1;
                Map::CollisionBoxOffsetXMap[layer][targetCell.second][targetCell.first] = 0;
                Map::CollisionBoxOffsetZMap[layer][targetCell.second][targetCell.first] = 0;
                Map::CollisionBoxSizeXMap[layer][targetCell.second][targetCell.first] = 0;
                Map::CollisionBoxSizeZMap[layer][targetCell.second][targetCell.first] = 0;
                GameWallMapA[layer][targetCell.second][targetCell.first] = -1;
                GameWallRotA[layer][targetCell.second][targetCell.first] = 0;
                GameWallColorMapA[layer][targetCell.second][targetCell.first] = 0;
                GameCollisionMap[layer][targetCell.second][targetCell.first] = -1;
                GameCollisionBoxOffsetXMap[layer][targetCell.second][targetCell.first] = 0;
                GameCollisionBoxOffsetZMap[layer][targetCell.second][targetCell.first] = 0;
                GameCollisionBoxSizeXMap[layer][targetCell.second][targetCell.first] = 0;
                GameCollisionBoxSizeZMap[layer][targetCell.second][targetCell.first] = 0;
            }
            enemy.objectAttackCooldown = 1.0f;
        }

        Enemy& managedEnemy = *enemy.combat;
        if (enemy.path.empty())
            continue;
        const VECTOR currentPosition = managedEnemy.GetPosition();
        const size_t nextIndex = (std::min)(enemy.pathIndex + 1, enemy.path.size() - 1);
        const auto& nextCell = enemy.path[nextIndex];
        if (build.HasObjectAt(nextCell.first, nextCell.second))
        {
            managedEnemy.SetTargetPosition(VGet(Map::CellToWorldCenter(nextCell.first), currentPosition.y,
                                                Map::CellToWorldCenter(nextCell.second)));
            managedEnemy.SetMoveSpeed(0.0f);
            managedEnemy.SetMoveStopDistance(0.0f);
            managedEnemy.Update();
            continue;
        }
        while (enemy.pathIndex + 1 < enemy.path.size())
        {
            const auto& waypoint = enemy.path[enemy.pathIndex + 1];
            const float dx = currentPosition.x - Map::CellToWorldCenter(waypoint.first);
            const float dz = currentPosition.z - Map::CellToWorldCenter(waypoint.second);
            if (dx * dx + dz * dz > 24.0f * 24.0f)
                break;
            ++enemy.pathIndex;
        }
        VECTOR target = VGet(Map::CellToWorldCenter(enemy.targetX), currentPosition.y,
                             Map::CellToWorldCenter(enemy.targetZ));
        float stopDistance = enemy.targetingTurret ? 0.0f : 360.0f;
        if (enemy.pathIndex + 1 < enemy.path.size())
        {
            const auto& waypoint = enemy.path[enemy.pathIndex + 1];
            target = VGet(Map::CellToWorldCenter(waypoint.first), currentPosition.y,
                          Map::CellToWorldCenter(waypoint.second));
            stopDistance = 0.0f;
        }
        managedEnemy.SetTargetPosition(target);
        managedEnemy.SetMoveStopDistance(stopDistance);
        managedEnemy.SetMoveSpeed((std::max)(0.0f, enemy.definition.speed) * seconds);
        managedEnemy.Update();
    }

    std::vector<VECTOR> positionsBeforeSeparation(enemies.size());
    for (size_t i = 0; i < enemies.size(); ++i)
        positionsBeforeSeparation[i] = enemies[i].combat->GetPosition();
    enemyManager.ResolveEnemyCollision();
    for (size_t i = 0; i < enemies.size(); ++i)
    {
        auto& enemy = enemies[i];
        if (!enemy.combat->IsActive())
            continue;
        const VECTOR position = enemy.combat->GetPosition();
        const int layer = static_cast<int>(position.y / BLOCK_SIZE);
        if (!enemy.targetingTurret && layer == baseLayer)
        {
            VECTOR fromBase = VSub(position, VGet(Map::CellToWorldCenter(baseX), position.y,
                                                  Map::CellToWorldCenter(baseZ)));
            fromBase.y = 0.0f;
            const float distance = VSize(fromBase);
            if (distance < 360.0f && distance > 0.001f)
                enemy.combat->AddPosition(VScale(fromBase, (360.0f - distance) / distance));
        }
        const VECTOR separatedPosition = enemy.combat->GetPosition();
        if (!enemy.combat->CanStandAt(separatedPosition))
            enemy.combat->AddPosition(VSub(positionsBeforeSeparation[i], separatedPosition));
    }

    for (auto& enemy : enemies)
    {
        if (!enemy.combat->IsActive() || enemy.targetingTurret)
            continue;
        const VECTOR position = enemy.combat->GetPosition();
        VECTOR toBase = VSub(VGet(Map::CellToWorldCenter(baseX), position.y, Map::CellToWorldCenter(baseZ)), position);
        toBase.y = 0.0f;
        if (static_cast<int>(position.y / BLOCK_SIZE) == baseLayer && VSize(toBase) <= 400.0f &&
            enemy.baseAttackCooldown <= 0.0f)
        {
            enemy.combat->TriggerAttackAnimation();
            build.DamageBase(enemy.definition.damage);
            enemy.baseAttackCooldown = 1.0f;
        }
    }
}
void WavePlayback::ApplyEnemyContact(float seconds, Player& player)
{
    for (auto& enemy : enemies)
    {
        if (!enemy.combat->IsActive()) continue;
        enemy.combat->UpdateAttack(player, seconds);
    }
}

int WavePlayback::Update(float seconds, Player& player, Build& build)
{
	if (!active || !std::isfinite(seconds))
		return 0;
	seconds = (std::max)(0.0f, (std::min)(seconds, 0.1f));
	bulletManager.Update(seconds);
	elapsed += seconds;
	SpawnDueEnemies();
	const int stopMs = enemyManager.UpdatePlayerAttacks(player, seconds);
	CollectPlayerDefeats(build);
	if (stopMs > 0 || seconds <= 0.0f) return stopMs;
	UpdateTurrets(seconds, build);
	MoveEnemies(seconds, build);
	ApplyEnemyContact(seconds, player);
	return 0;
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
	const COLOR_F tint = enemy.combat->AttackTint();
	MV1SetPosition(handle, enemy.combat->GetPosition());
	MV1SetRotationXYZ(handle, enemy.combat->AttackRotation(enemy.combat->GetFacingAngle() + DX_PI_F));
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
	const float barY = 100.0f;
	const float hpRate = (std::max)(0.0f, (std::min)(1.0f,
		static_cast<float>(enemy.combat->GetHp()) / (std::max)(1, enemy.combat->GetMaxHp())));

	// Face the HP bar toward the camera while keeping it upright on screen.
	VECTOR towardCamera = VSub(GetCameraPosition(), position);
	const float cameraDistance = VSize(towardCamera);
	if (cameraDistance > 0.001f)
		towardCamera = VScale(towardCamera, 1.0f / cameraDistance);
	else
		towardCamera = VGet(0.0f, 0.0f, -1.0f);
	VECTOR barRight = VGet(towardCamera.z, 0.0f, -towardCamera.x);
	const float rightLength = VSize(barRight);
	if (rightLength > 0.001f)
		barRight = VScale(barRight, 1.0f / rightLength);
	else
		barRight = VGet(1.0f, 0.0f, 0.0f);
	VECTOR barUp = VGet(towardCamera.y * barRight.z - towardCamera.z * barRight.y,
	                    towardCamera.z * barRight.x - towardCamera.x * barRight.z,
	                    towardCamera.x * barRight.y - towardCamera.y * barRight.x);
	barUp = VNorm(barUp);
	const VECTOR barCenter = VAdd(position, VGet(0.0f, barY + barHeight * 0.5f, 0.0f));
	const VECTOR leftCenter = VSub(barCenter, VScale(barRight, barWidth * 0.5f));
	const VECTOR rightCenter = VAdd(barCenter, VScale(barRight, barWidth * 0.5f));
	const auto drawBarQuad = [&](VECTOR left, VECTOR right, unsigned int color, float towardOffset)
	{
		const VECTOR cameraOffset = VScale(towardCamera, towardOffset);
		const VECTOR bottomLeft = VAdd(VSub(left, VScale(barUp, barHeight * 0.5f)), cameraOffset);
		const VECTOR bottomRight = VAdd(VSub(right, VScale(barUp, barHeight * 0.5f)), cameraOffset);
		const VECTOR topRight = VAdd(VAdd(right, VScale(barUp, barHeight * 0.5f)), cameraOffset);
		const VECTOR topLeft = VAdd(VAdd(left, VScale(barUp, barHeight * 0.5f)), cameraOffset);
		DrawTriangle3D(bottomLeft, bottomRight, topRight, color, TRUE);
		DrawTriangle3D(bottomLeft, topRight, topLeft, color, TRUE);
	};
	drawBarQuad(leftCenter, rightCenter, GetColor(36, 40, 46), 0.0f);
	if (hpRate > 0.0f)
	{
		const int red = static_cast<int>(255.0f * (1.0f - hpRate));
		const int green = static_cast<int>(210.0f * hpRate);
		const VECTOR fillRight = VAdd(leftCenter, VScale(barRight, barWidth * hpRate));
		drawBarQuad(leftCenter, fillRight, GetColor(red, green, 55), 1.0f);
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
	bulletManager.Draw(visibleLayer);
	enemyManager.DrawPlayerBullets(visibleLayer);
	enemyManager.DrawAttackWarnings(visibleLayer);
	SetLightEnable(lighting);
	SetUseLighting(TRUE);
}
