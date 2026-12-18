#include "EnemyPreview.h"
#include <cstring>
#include <iterator>
#include <cmath>

// 選択ウェーブ・階層の出現点を描く。1行につきモデル1個とxNの表示であり、N体の敵を生成しない。
void EnemyPreview::Draw(const WaveData& settings, int wave, int layer, int goalX, int goalZ) const
{
	const int lighting = GetLightEnable();
	// マップと同じく照明の偏りを抑えて描く。処理の最後に照明設定を元へ戻す。
	SetUseLighting(FALSE);
	SetLightEnable(FALSE);


	for (const auto& spawn : settings.spawns)
	{
		// 別ウェーブや別階層の設定は描かない。準備中にこの関数を呼ばないのはPlayerEditor側の責任。
		if (spawn.wave != wave || spawn.layer != layer)
			continue;
		const auto* enemy = settings.FindEnemy(spawn.enemyId);
		if (!enemy || enemy->modelId < 0 || enemy->modelId >= MODEL_MAX)
			continue;
		const int handle = Map::modelHandles[enemy->modelId];
		if (handle < 0)
			continue;
		// 同じモデルをマップや別の敵でも使うため、上書き前の倍率を控える。
		// Keep the scale configured in model_config.csv for the preview.
		const VECTOR oldPosition = MV1GetPosition(handle);
		const VECTOR oldScale = MV1GetScale(handle);
		const VECTOR oldRotation = MV1GetRotationXYZ(handle);
		const COLOR_F oldDiffuse = MV1GetDifColorScale(handle);
		const COLOR_F oldAmbient = MV1GetAmbColorScale(handle);
		const VECTOR position =
		    VGet(Map::CellToWorldCenter(spawn.x), layer * BLOCK_SIZE + 8, Map::CellToWorldCenter(spawn.z));
		const float towardBase = atan2f(Map::CellToWorldCenter(goalX) - position.x,
		                                Map::CellToWorldCenter(goalZ) - position.z);
		MV1SetPosition(handle, position);
		MV1SetRotationXYZ(handle, VGet(0, towardBase + DX_PI_F, 0));
		// Enlarge the preview only; keep the configured in-game model size unchanged.
		MV1SetScale(handle, VScale(oldScale, enemy->size));
		// ID0とそれ以外で色を分ける仮表示。色による分類は戦闘の属性や強さの判定ではない。
		const COLOR_F tint = GetColorF(1, 1, 1, 1);
		MV1SetDifColorScale(handle, tint);
		MV1SetAmbColorScale(handle, tint);
		MV1DrawModel(handle);
		// 倍率は元へ戻し、色倍率は白へ戻す。同じモデルの次の描画に強敵サイズや色を持ち越さない。
		MV1SetPosition(handle, oldPosition);
		MV1SetScale(handle, oldScale);
		MV1SetRotationXYZ(handle, oldRotation);
		MV1SetDifColorScale(handle, oldDiffuse);
		MV1SetAmbColorScale(handle, oldAmbient);
		// 複数体設定はモデルを重ねずxNのラベルで示す。モデル上方のワールド位置を画面へ投影して文字を置く。
		if (spawn.count > 1)
		{
			const auto screen = ConvWorldPosToScreenPos(VGet(position.x, position.y + 250, position.z));
			SetFontSize(16);
			DrawFormatString(static_cast<int>(screen.x), static_cast<int>(screen.y), GetColor(255, 235, 130), "x%d",
			                 spawn.count);
			SetFontSize(20);
		}
	}
	SetLightEnable(lighting);
	SetUseLighting(TRUE);
}
