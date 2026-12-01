#include "ObjectDraw.h"
#include <cmath>
#include <unordered_map>

// 台座・砲塔・砲身をDxLibの図形で組み立てる。仮置き表示では設置可否が分かる色を使う。
struct TurretModelRig
{
	int yawFrame = -1;
	int muzzleFrame = -1;
	int parentFrame = -1;
	VECTOR modelOrigin = VGet(0.0f, 0.0f, 0.0f);
	VECTOR pivot = VGet(0.0f, 0.0f, 0.0f);
	MATRIX restWorld{};
	float restAngle = 0.0f;
	bool canPivot = false;
};

static TurretModelRig& GetTurretModelRig(int modelHandle)
{
	static std::unordered_map<int, TurretModelRig> rigs;
	auto found = rigs.find(modelHandle);
	if (found != rigs.end())
		return found->second;

	TurretModelRig rig;
	const VECTOR oldPosition = MV1GetPosition(modelHandle);
	const VECTOR oldRotation = MV1GetRotationXYZ(modelHandle);
	MV1SetPosition(modelHandle, VGet(0.0f, 0.0f, 0.0f));
	MV1SetRotationXYZ(modelHandle, VGet(0.0f, 0.0f, 0.0f));
	rig.modelOrigin = VGet(0.0f, 0.0f, 0.0f);
	rig.yawFrame = MV1SearchFrame(modelHandle, "TurretYaw");
	rig.muzzleFrame = MV1SearchFrame(modelHandle, "Muzzle");
	if (rig.muzzleFrame >= 0)
	{
		const VECTOR muzzle = MV1GetFramePosition(modelHandle, rig.muzzleFrame);
		const VECTOR pivot = rig.yawFrame >= 0 ? MV1GetFramePosition(modelHandle, rig.yawFrame) : rig.modelOrigin;
		const VECTOR restDirection = VSub(muzzle, pivot);
		rig.restAngle = std::atan2(restDirection.x, restDirection.z);
	}
	if (rig.yawFrame >= 0)
	{
		rig.parentFrame = MV1GetFrameParent(modelHandle, rig.yawFrame);
		if (rig.parentFrame >= 0)
		{
			rig.restWorld = MV1GetFrameLocalWorldMatrix(modelHandle, rig.yawFrame);
			rig.pivot = MV1GetFramePosition(modelHandle, rig.yawFrame);
			rig.canPivot = true;
		}
	}
	MV1SetPosition(modelHandle, oldPosition);
	MV1SetRotationXYZ(modelHandle, oldRotation);
	return rigs.emplace(modelHandle, rig).first->second;
}

static void AimTurretModel(int modelHandle, VECTOR center, float yawRadians)
{
	const TurretModelRig& rig = GetTurretModelRig(modelHandle);
	MV1SetPosition(modelHandle, center);
	MV1SetRotationXYZ(modelHandle, VGet(0.0f, 0.0f, 0.0f));
	if (!rig.canPivot)
	{
		MV1SetRotationXYZ(modelHandle, VGet(0.0f, yawRadians - rig.restAngle, 0.0f));
		return;
	}

	// Rotate the turret head around its authored yaw pivot while leaving the base fixed.
	const MATRIX parentWorld = MV1GetFrameLocalWorldMatrix(modelHandle, rig.parentFrame);
	const MATRIX parentInverse = MInverse(parentWorld);
	VECTOR pivot = VAdd(rig.pivot, VSub(center, rig.modelOrigin));
	MATRIX world = rig.restWorld;
	world.m[3][0] = world.m[3][1] = world.m[3][2] = 0.0f;
	world = MMult(world, MGetRotY(yawRadians - rig.restAngle));
	world.m[3][0] = pivot.x;
	world.m[3][1] = pivot.y;
	world.m[3][2] = pivot.z;
	MV1SetFrameUserLocalMatrix(modelHandle, rig.yawFrame, MMult(world, parentInverse));
}

float ObjectDraw::TurretYawFromDirection(VECTOR direction)
{
	direction.y = 0.0f;
	return std::atan2(direction.x, direction.z);
}

VECTOR ObjectDraw::TurretMuzzlePosition(int modelHandle, VECTOR center, float yawRadians)
{
	const VECTOR direction = VGet(std::sin(yawRadians), 0.0f, std::cos(yawRadians));
	if (modelHandle < 0)
		return VAdd(center, VGet(direction.x * 145.0f, 245.0f, direction.z * 145.0f));
	const TurretModelRig& rig = GetTurretModelRig(modelHandle);
	const VECTOR oldPosition = MV1GetPosition(modelHandle);
	const VECTOR oldRotation = MV1GetRotationXYZ(modelHandle);
	AimTurretModel(modelHandle, center, yawRadians);
	const VECTOR muzzle = rig.muzzleFrame >= 0
		? MV1GetFramePosition(modelHandle, rig.muzzleFrame)
		: VAdd(center, VGet(direction.x * 145.0f, 245.0f, direction.z * 145.0f));
	MV1SetPosition(modelHandle, oldPosition);
	MV1SetRotationXYZ(modelHandle, oldRotation);
	return muzzle;
}

void ObjectDraw::DrawTurret(int modelHandle, VECTOR center, float yawRadians, bool preview, bool valid) const
{
	if (modelHandle < 0)
		return;
	const int light = GetLightEnable();
	const VECTOR oldPosition = MV1GetPosition(modelHandle);
	const VECTOR oldRotation = MV1GetRotationXYZ(modelHandle);
	const COLOR_F oldDiffuse = MV1GetDifColorScale(modelHandle);
	const COLOR_F oldAmbient = MV1GetAmbColorScale(modelHandle);
	const COLOR_F tint = preview
		? (valid ? GetColorF(0.45f, 1.0f, 0.6f, 0.72f) : GetColorF(1.0f, 0.35f, 0.35f, 0.72f))
		: GetColorF(1.0f, 1.0f, 1.0f, 1.0f);
	SetUseLighting(TRUE);
	SetLightEnable(TRUE);
	AimTurretModel(modelHandle, center, yawRadians);
	MV1SetDifColorScale(modelHandle, tint);
	MV1SetAmbColorScale(modelHandle, tint);
	MV1SetOpacityRate(modelHandle, preview ? 0.72f : 1.0f);
	MV1DrawModel(modelHandle);
	MV1SetPosition(modelHandle, oldPosition);
	MV1SetRotationXYZ(modelHandle, oldRotation);
	MV1SetDifColorScale(modelHandle, oldDiffuse);
	MV1SetAmbColorScale(modelHandle, oldAmbient);
	MV1SetOpacityRate(modelHandle, 1.0f);
	SetLightEnable(light);
	SetUseLighting(TRUE);
}

// 3Dのタレットとは別に、購入欄に表示する小さなアイコンを描く。
void ObjectDraw::DrawTurretIcon(int x, int y, int size) const
{
	// 2Dアイコンは指定サイズを基準に部品の比率を決める。3Dモデルのカメラや倍率とは独立している。
	const int cx = x + size / 2, cy = y + size / 2;
	DrawBox(x, y, x + size, y + size, GetColor(43, 51, 60), TRUE);
	DrawBox(x + size / 5, y + size / 5, x + size * 4 / 5, y + size * 4 / 5, GetColor(104, 118, 132), TRUE);
	DrawCircle(cx, cy, size / 4, GetColor(231, 184, 66), TRUE);
	DrawBox(cx - size / 16, y + size / 12, cx + size / 16, cy, GetColor(211, 220, 226), TRUE);
}
