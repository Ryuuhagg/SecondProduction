#pragma once
#include "WaveData.h"
#include "Map.h"
#include <array>

// 指定ウェーブの出現設定を見える形で描く。敵のAIや実際の生成処理ではない。
class EnemyPreview
{
public:
	void Draw(const WaveData& settings, int wave, int layer, int goalX, int goalZ) const;
};
