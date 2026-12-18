#pragma once

#include "Build.h"
#include "BulletManager.h"
#include "EnemyManager.h"
#include "Player.h"
#include "WaveData.h"
#include <utility>
#include <vector>

// エディター専用のWave戦闘シミュレーション。敵本体はEnemyManagerが所有し、このクラスがWave固有の処理を行う。
class WavePlayback
{
public:
	void Start(const WaveData& data, int wave, int baseLayer, int baseX, int baseZ, const Build& build);
	void Stop();
	// Returns the requested hit stop in milliseconds.
	int Update(float seconds, Player& player, Build& build);
	void Draw(int visibleLayer) const;
	std::vector<VECTOR> EnemyPositions() const;
	std::vector<std::vector<VECTOR>> PreviewRoutes(const WaveData& data, int wave, int layer, int goalX, int goalZ, const Build& build) const;

	bool Active() const { return active; }
	bool Complete() const { return active && pendingCount == 0 && aliveCount == 0; }
	int RemainingEnemies() const { return pendingCount + aliveCount; }
	int TotalEnemies() const { return totalCount; }
	int RemainingEnemyHP() const;
	int TotalEnemyHP() const { return totalEnemyHP; }
	int DefeatedEnemies() const { return defeatedCount; }
	const EnemyManager& GetEnemyManager() const { return enemyManager; }
	BulletManager& GetBulletManager() { return bulletManager; }
	const BulletManager& GetBulletManager() const { return bulletManager; }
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
		EnemyMelee* combat = nullptr;
		std::vector<std::pair<int, int>> path;
		size_t pathIndex = 0;
		float attackCooldown = 0.0f;
		float objectAttackCooldown = 0.0f;
		float baseAttackCooldown = 0.0f;
		int targetX = -1;
		int targetZ = -1;
		bool targetingTurret = false;
	};

	void SpawnDueEnemies();
	std::vector<std::pair<int, int>> FindPath(int startX, int startZ, int layer, float radius, int goalX, int goalZ, const Build& build) const;
	void MoveEnemies(float seconds, Build& build);
	void CollectPlayerDefeats(Build& build);
	void ApplyEnemyContact(float seconds, Player& player);
	void UpdateTurrets(float seconds, Build& build);
	void DrawEnemy(const RuntimeEnemy& enemy) const;

	const WaveData* settings = nullptr;
	std::vector<SpawnQueue> queues;
	EnemyManager enemyManager;
	std::vector<RuntimeEnemy> enemies;
	std::vector<float> turretCooldowns;
	std::vector<float> turretFacingAngles;
	BulletManager bulletManager;
	int currentWave = 0;
	int baseLayer = 0;
	int baseX = 0;
	int baseZ = 0;
	int totalCount = 0;
	int totalEnemyHP = 0;
	int pendingCount = 0;
	int aliveCount = 0;
	int defeatedCount = 0;
	float elapsed = 0.0f;
	bool active = false;
};
