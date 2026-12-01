#pragma once

#include "Build.h"
#include "Bullet.h"
#include "Enemy.h"
#include "Player.h"
#include "WaveData.h"
#include <memory>
#include <utility>
#include <vector>

// Editor-only wave simulation. It owns scheduled spawns and live enemies for one battle.
class WavePlayback
{
public:
	void Start(const WaveData& data, int wave, int baseLayer, int baseX, int baseZ);
	void Stop();
	void Update(float seconds, Player& player, Build& build);
	void Draw(int visibleLayer) const;

	bool Active() const { return active; }
	bool Complete() const { return active && pendingCount == 0 && aliveCount == 0; }
	int RemainingEnemies() const { return pendingCount + aliveCount; }
	int TotalEnemies() const { return totalCount; }
	int DefeatedEnemies() const { return defeatedCount; }
	float TurretFacingAngle(size_t objectIndex, int fallbackRotation) const
	{
		return objectIndex < turretFacingAngles.size() ? turretFacingAngles[objectIndex]
		                                             : (fallbackRotation & 3) * DX_PI_F * 0.5f;
	}

private:
	struct SpawnQueue
	{
		EnemySpawn definition;
		int remaining = 0;
		float nextSpawnTime = 0.0f;
		std::vector<std::pair<int, int>> path;
	};

	struct RuntimeEnemy
	{
		EnemyDefinition definition;
		std::unique_ptr<EnemyMelee> combat;
		std::vector<std::pair<int, int>> path;
		size_t pathIndex = 0;
		float attackCooldown = 0.0f;
	};

	void SpawnDueEnemies();
	std::vector<std::pair<int, int>> FindPath(int startX, int startZ, int layer, float radius) const;
	void MoveEnemies(float seconds, Build& build);
	void ApplyPlayerAttack(const Player& player, Build& build);
	void ApplyEnemyContact(float seconds, Player& player);
	void UpdateTurrets(float seconds, Build& build);
	void DrawEnemy(const RuntimeEnemy& enemy) const;

	const WaveData* settings = nullptr;
	std::vector<SpawnQueue> queues;
	std::vector<RuntimeEnemy> enemies;
	std::vector<float> turretCooldowns;
	std::vector<float> turretFacingAngles;
	std::vector<std::unique_ptr<Bullet>> bullets;
	int currentWave = 0;
	int baseLayer = 0;
	int baseX = 0;
	int baseZ = 0;
	int totalCount = 0;
	int pendingCount = 0;
	int aliveCount = 0;
	int defeatedCount = 0;
	float elapsed = 0.0f;
	bool active = false;
};
