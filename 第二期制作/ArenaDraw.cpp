#include "ArenaDraw.h"
#include <array>

// 元のマス座標に合わせて拠点と床だけを描く。プレイヤーはPlayerEditorから別に描く。
void ArenaDraw::Draw(int baseX, int baseZ, int layer) const
{
	const float x = Map::CellToWorldCenter(baseX), z = Map::CellToWorldCenter(baseZ);
	// 高さは階層×1マス寸法で求める。baseX/baseZはマス番号なので中心座標へ変換済み。
	const float ground = layer * BLOCK_SIZE;

	const int light = GetLightEnable();

	for (int zCell = 0; zCell < BLOCK_NUM_Z; ++zCell)

	for (int xCell = 0; xCell < BLOCK_NUM_X; ++xCell)
		{
			// 床のあるマスにだけ補助線を描く。床のない場所までアリーナのマスに見せないため。
			if (Map::FloorMap[layer][zCell][xCell] < 0)
				continue;

			const float left = xCell * BLOCK_SIZE, top = zCell * BLOCK_SIZE;
			const auto color = GetColor(105, 140, 91);
			DrawLine3D(VGet(left, ground + 18, top), VGet(left + BLOCK_SIZE, ground + 18, top), color);
			DrawLine3D(VGet(left, ground + 18, top), VGet(left, ground + 18, top + BLOCK_SIZE), color);
		}
	SetUseLighting(TRUE);
	SetLightEnable(TRUE);
	// 拠点の台座は高さ・半径の違う2本の円柱。ここだけ照明を使って立体感を出す。
	DrawCylinder3D(VGet(x, ground + 8, z), VGet(x, ground + 90, z), 180, 8, GetColor(86, 100, 112), GetColor(0, 0, 0),
	               TRUE);
	DrawCylinder3D(VGet(x, ground + 90, z), VGet(x, ground + 135, z), 140, 8, GetColor(147, 165, 180),
	               GetColor(0, 0, 0), TRUE);
	SetUseLighting(FALSE);
	SetLightEnable(FALSE);
	// クリスタルは頂点・底点・中央の4点で構成する。照明を切り、面ごとの色で形を見分けられるようにする。
	const VECTOR tip = VGet(x, ground + 480, z), bottom = VGet(x, ground + 140, z);
	const std::array<VECTOR, 4> ring = {VGet(x - 115, ground + 260, z), VGet(x, ground + 260, z - 115),
	                                    VGet(x + 115, ground + 260, z), VGet(x, ground + 260, z + 115)};
	const std::array<unsigned int, 4> colors = {GetColor(85, 233, 162), GetColor(37, 197, 129), GetColor(19, 155, 109),
	                                            GetColor(62, 212, 145)};
	// 中央の4点を一周し、上側と下側に三角形を1枚ずつ描く。合計8面のクリスタルになる。
	for (size_t face = 0; face < ring.size(); ++face)
	{
		DrawTriangle3D(tip, ring[face], ring[(face + 1) % ring.size()], colors[face], TRUE);
		DrawTriangle3D(bottom, ring[(face + 1) % ring.size()], ring[face], colors[face], TRUE);
	}
	SetLightEnable(light);
	SetUseLighting(TRUE);
}
