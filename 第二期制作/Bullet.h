#pragma once

#include "Constant.h"

// 弾の移動・寿命・レイヤーを共通管理する基底クラス。
class Bullet{
public:
	Bullet(VECTOR start, VECTOR target, int bulletLayer, float travelTime);
	virtual ~Bullet() = default;

	void Update(float seconds);
	virtual void Draw() const = 0;

	bool IsActive() const { return active; }
	VECTOR Position() const { return position; }
	int Layer() const { return layer; }

protected:
	// Return true to consume the projectile anywhere along this frame's path.
	virtual bool OnTravel(VECTOR from, VECTOR to) { return false; }
	VECTOR position;
	VECTOR targetPosition;
	float speed = 0.0f;
	int layer = 0;
	bool active = true;
};
