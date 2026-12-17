#include "Bullet.h"
#include <algorithm>

Bullet::Bullet(VECTOR start, VECTOR target, int bulletLayer, float travelTime)
	: position(start), targetPosition(target), layer(bulletLayer)
{
	const float distance = VSize(VSub(targetPosition, position));
	if (distance <= 0.001f || travelTime <= 0.0f)
	{
		position = targetPosition;
		active = false;
		return;
	}
	speed = distance / travelTime;
}

void Bullet::Update(float seconds)
{
	if (!active || seconds <= 0.0f)
		return;

	const VECTOR difference = VSub(targetPosition, position);
	const float distance = VSize(difference);
	const float step = speed * seconds;
	const VECTOR previous = position;
	const bool arrived = distance <= step || distance <= 0.001f;
	position = arrived ? targetPosition : VAdd(position, VScale(difference, step / distance));
	if (OnTravel(previous, position) || arrived)
		active = false;
}
