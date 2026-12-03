#pragma once

#include "Bullet.h"

// タレット専用の見た目を描画する。移動処理はBulletに任せる。
class TurretBullet : public Bullet
{
public:
	TurretBullet(VECTOR start, VECTOR target, int layer, float travelTime = 0.16f);
	void Draw() const override;
};
