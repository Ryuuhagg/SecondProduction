#pragma once

#include "Constant.h"

// Bullet base class for shared movement, lifetime, and layer.
class Bullet
{
public:
	Bullet(VECTOR start, VECTOR target, int layer, float travelTime);
	virtual ~Bullet() = default;

	void Update(float seconds);
	virtual void Draw() const = 0;

	bool IsActive() const { return active; }
	int Layer() const { return layer; }

protected:
	VECTOR position;
	VECTOR targetPosition;
	float speed = 0.0f;
	int layer = 0;
	bool active = true;
};
