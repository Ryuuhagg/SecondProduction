#include "TurretBullet.h"

TurretBullet::TurretBullet(VECTOR start, VECTOR target, int layer, float travelTime)
	: Bullet(start, target, layer, travelTime)
{
}

void TurretBullet::Draw() const
{
	if (!active)
		return;
	DrawSphere3D(position, 28.0f, 10, GetColor(255, 150, 35), GetColor(255, 240, 150), TRUE);
}
