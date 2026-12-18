#include "ArenaDraw.h"
#include <array>

// 元のマス座標に合わせて拠点と床だけを描く。プレイヤーはPlayerEditorから別に描く。
void ArenaDraw::Draw(int baseX, int baseZ, int layer) const
{
	const float ground = layer * BLOCK_SIZE;
	for (int zCell = 0; zCell < BLOCK_NUM_Z; ++zCell)
	{
		for (int xCell = 0; xCell < BLOCK_NUM_X; ++xCell)
		{
			if (Map::FloorMap[layer][zCell][xCell] < 0)
				continue;
			const float left = xCell * BLOCK_SIZE, top = zCell * BLOCK_SIZE;
			const auto color = GetColor(105, 140, 91);
			DrawLine3D(VGet(left, ground + 18, top), VGet(left + BLOCK_SIZE, ground + 18, top), color);
			DrawLine3D(VGet(left, ground + 18, top), VGet(left, ground + 18, top + BLOCK_SIZE), color);
		}
	}
	DrawBase(baseX, baseZ, layer);
}

// Temporary glowing marker for the base; replace this with the supplied model later.
void ArenaDraw::DrawBase(int baseX, int baseZ, int layer) const
{
	const float x = Map::CellToWorldCenter(baseX), z = Map::CellToWorldCenter(baseZ);
	const float ground = layer * BLOCK_SIZE;
	const int previousLight = GetLightEnable();
	int previousBlend = DX_BLENDMODE_NOBLEND;
	int previousParam = 0;
	GetDrawBlendMode(&previousBlend, &previousParam);
	SetUseLighting(FALSE);
	SetLightEnable(FALSE);

	// Additive halos keep the temporary base marker visibly lit without building a castle.
	SetDrawBlendMode(DX_BLENDMODE_ADD, 70);
	DrawSphere3D(VGet(x, ground + 135, z), 105.0f, 12, GetColor(42, 255, 205), GetColor(42, 255, 205), TRUE);
	SetDrawBlendMode(DX_BLENDMODE_ADD, 150);
	DrawSphere3D(VGet(x, ground + 135, z), 52.0f, 12, GetColor(125, 255, 238), GetColor(125, 255, 238), TRUE);
	SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
	DrawSphere3D(VGet(x, ground + 135, z), 22.0f, 12, GetColor(255, 255, 255), GetColor(255, 255, 255), TRUE);

	SetDrawBlendMode(previousBlend, previousParam);
	SetLightEnable(previousLight);
	SetUseLighting(TRUE);
}
