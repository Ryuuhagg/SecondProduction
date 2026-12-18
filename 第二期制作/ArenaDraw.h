#pragma once
#include "Map.h"

// 拠点のクリスタルと床の補助線を描く。プレイヤーはコピーしたPlayerが描画する。
class ArenaDraw
{
public:
	void Draw(int baseX, int baseZ, int layer) const;
	void DrawBase(int baseX, int baseZ, int layer) const;
	int PlayerX(int baseX) const
	{
		return baseX;
	}
	// プレイヤーの初期候補は拠点のZ方向へ3マス離す。このマスはPlayerEditorの初期化で購入禁止にする。
	int PlayerZ(int baseZ) const
	{
		return baseZ + 3;
	}

};
