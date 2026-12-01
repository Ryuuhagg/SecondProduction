#pragma once

#include "Bullet.h"

// Turret-specific appearance; movement is handled by Bullet.
class TurretBullet : public Bullet
{
public:
	TurretBullet(VECTOR start, VECTOR target, int layer, float travelTime = 0.16f);
	void Draw() const override;
};
