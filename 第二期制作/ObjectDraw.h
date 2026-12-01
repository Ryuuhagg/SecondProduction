#pragma once
#include "DxLib.h"

// タレットの仮モデルと選択欄のアイコンを描く。
// 設置状態の管理や射撃処理は行わず、描画だけを担当する。
class ObjectDraw
{
public:
	// Draw the registered turret model and its toolbar icon.
	void DrawTurret(int modelHandle, VECTOR center, float yawRadians, bool preview, bool valid) const;
	static float TurretYawFromDirection(VECTOR direction);
	static VECTOR TurretMuzzlePosition(int modelHandle, VECTOR center, float yawRadians);
	void DrawTurretIcon(int x, int y, int size) const;
};
