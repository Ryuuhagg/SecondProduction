#include "PlayerEditor.h"
#include "EnemyPreview.h"
#include "Input.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <cstring>
extern int GameWallMapA[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameWallRotA[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameWallColorMapA[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameCollisionMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameCollisionBoxOffsetXMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameCollisionBoxOffsetZMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameCollisionBoxSizeXMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
extern int GameCollisionBoxSizeZMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];


// 必要なCSVとモデルを読み、固定マップに購入で上書きしてはいけない位置を登録する。
bool PlayerEditor::Initialize(const std::string& catalog, const std::string& mapName, std::string& error, bool placementOnlyMode)
{
	placementOnly = placementOnlyMode;
	wavePlayback.Stop();
	exitRequested = false;
	if (!build.LoadDefinitions(catalog, error))
		return false;
	const auto dataRoot = std::filesystem::path(catalog).parent_path();
    waveDataDirectory = dataRoot;
    playerMaxHp = 1000;
    {
        std::ifstream settings(dataRoot / "player_settings.csv");
        std::string header;
        int loadedMaxHp = 0;
        if (settings && std::getline(settings, header) && header == "max_hp" && settings >> loadedMaxHp && loadedMaxHp >= 1 && loadedMaxHp <= 1000000)
            playerMaxHp = loadedMaxHp;
        player.SetMaxHp(playerMaxHp);
    }
	if (!waveData.Load(dataRoot, error))
		return false;
	// WaveManagerに渡すwaveDataはこの画面のメンバー。初期化後も寿命が続くので参照切れにならない。
	waveManager.Initialize(waveData);
	currentMapName = mapName;
	SetUseCharCodeFormat(DX_CHARCODEFORMAT_SHIFTJIS);
	if (!Map::Init(error)) return false;
	// DevEditor.exeと同じdata/maps配下のマップCSVを使う。
	auto mapPath = dataRoot / "maps" / mapName / "map.csv";
	if (!std::filesystem::is_regular_file(mapPath))
		mapPath = dataRoot.parent_path() / "maps" / mapName / "map.csv";
	if (!Map::Load(mapPath, error)) return false;
	for (const auto& enemy : waveData.enemies)
		if (Map::modelHandles[enemy.modelId] < 0)
		{
			error = "Enemy model is not registered";
			return false;
		}
	// Check that every placeable model loaded, and that wall models remain in the wall palette.
	for (const auto& definition : build.Definitions())
	{
		const int model = definition.modelId;
		bool inWallPalette = definition.kind != PlaceableKind::Wall;
		for (int index = 0; definition.kind == PlaceableKind::Wall && index < Map::tabModelCount[WALL]; ++index)
			if (Map::tabModelList[WALL][index] == model)
				inWallPalette = true;
		if (model < 0 || model >= MODEL_MAX || Map::modelHandles[model] < 0 || !inWallPalette)
		{
			error = "Placeable model not available: " + definition.name;
			return false;
		}
	}
	if (!Map::IsMapPosValid(Map::startY, Map::startZ, Map::startX) ||
	    Map::FloorMap[Map::startY][Map::startZ][Map::startX] < 0)
	{
		error = "The arena requires a START/base marker on a floor";
		return false;
	}
	Map::currentLayer = Map::startY;
	// CSVのSTARTを拠点へ反映する。Buildのy引数には、3DマップのZを渡す点に注意する。
	build.ConfigureBaseCell(Map::startX, Map::startZ);
	Map::showCurrentLayerOnly = true;
	Map::currentRot = 0;
	Map::showGrid = false;
	Map::camRotY = 0.0f;
	Map::camRotX = 1.15f;
	Map::camDist = 7400.0f;
	Map::camTargetX = Map::CellToWorldCenter(build.BaseX()) - BLOCK_SIZE * 0.5f;
	Map::camTargetZ = Map::CellToWorldCenter(build.BaseY()) - BLOCK_SIZE * 0.5f;
	SetCameraScreenCenter(600.0f, 325.0f);
	for (int z = 0; z < BLOCK_NUM_Z; ++z)
	{
		for (int x = 0; x < BLOCK_NUM_X; ++x)
		{
			// 床がない場所、既存の壁・角・装飾・拠点、手動の占有設定がある場所は購入設置を禁止する。
			const bool occupied =
			    Map::FloorMap[Map::currentLayer][z][x] < 0 || Map::WallMapA[Map::currentLayer][z][x] >= 0 ||
			    Map::WallMapB[Map::currentLayer][z][x] >= 0 || Map::CornerMap[Map::currentLayer][z][x] >= 0 ||
			    Map::DecoMap[Map::currentLayer][z][x] >= 0 || Map::EventMap[Map::currentLayer][z][x] >= 0 ||
			    Map::CollisionMap[Map::currentLayer][z][x] >= 0 || Map::CollisionEdgeMap[Map::currentLayer][z][x] > 0;
			build.SetBlocked(x, z, occupied);
			// まず最初に見つかった空きマスを初期候補にする。後で拠点近くに置けるマスがあれば選び直す。
			if (!occupied && cursorX < 0)
			{
				cursorX = x;
				cursorZ = z;
			}
		}
	}
	if (cursorX < 0)
	{
		error = "The map has no empty floor cell";
		return false;
	}

    // 最初は拠点の3マス下を候補にする。床や壁に重なる場合は空きマスへずらす。
    int playerX = arenaDraw.PlayerX(build.BaseX()), playerZ = arenaDraw.PlayerZ(build.BaseY());
    const auto freeCell = [&](int x, int z)
    {
        return !build.Blocked(x, z) &&
            Map::CanStand(Map::CellToWorldCenter(x), Map::CellToWorldCenter(z), 60, Map::currentLayer);
    };
    if (!freeCell(playerX, playerZ))
    {
        playerX = playerZ = -1;
        for (int z = 0; z < BLOCK_NUM_Z && playerX < 0; z++) for (int x = 0; x < BLOCK_NUM_X; x++)
            if (freeCell(x, z)) { playerX = x; playerZ = z; break; }
    }
    if (playerX < 0) { error = "No player start cell"; return false; }
    respawnX = playerX;
    respawnZ = playerZ;
    respawnTimer = 0.0f;
    player.Init(VGet(Map::CellToWorldCenter(playerX), Map::currentLayer * BLOCK_SIZE,
                     Map::CellToWorldCenter(playerZ)), Map::currentLayer);
    // 初期位置は再出発用に予約する。現在位置への購入禁止はCheckPlacementでも確認する。
    build.SetBlocked(playerX, playerZ, true);
	// 拠点のX方向に2マス離れた場所が空いていれば、そこを最初のカーソル位置にする。
	if (CheckPlacement(build.BaseX() + 2, build.BaseY()) == BuildResult::Success)
	{
		cursorX = build.BaseX() + 2;
		cursorZ = build.BaseY();
	}
	SyncSelection();
	// 初期地形のハッシュを保存する。購入で床・装飾・拠点を変えていないか、後の動作テストで比較する。
	mapHash = TerrainFingerprint();
	GetMousePoint(&previousMouseX, &previousMouseY);
	return true;
}

// マップ操作ができる画面領域。HP表示やボタン・選択欄へのクリックを設置操作にしない。
bool PlayerEditor::OnWorkspace(int x, int y) const
{
	return x >= 16 && x < SCREEN_W - 16 && y >= 132 && y < ToolbarTop &&
	       !(x < 360 && y < 142) && !(x >= SCREEN_W - 320 && y < 420);
}

// Buildの状態を先に確認し、さらに現在のプレイヤーのマスへの設置を止める。
BuildResult PlayerEditor::CheckPlacement(int x, int z) const
{
    const auto result = build.CheckPlacement(x, z);
    if (result != BuildResult::Success) return result;
    const VECTOR position = player.GetPosition();
    if (Map::WorldToCell(position.x) == x && Map::WorldToCell(position.z) == z)
        return BuildResult::Blocked;
    return BuildResult::Success;
}

// 購入欄の選択をモデルのプレビューへ反映する。タレットは別描画なので壁のプレビューを消す。
void PlayerEditor::SyncSelection()
{
	Map::currentTab = WALL;
	// 前フレームの壁プレビューを一度解除する。タレット選択時にも古い壁が表示され続けないようにする。
	Map::selectedModel = -1;
	const auto* definition = build.Selected();
	if (definition && definition->kind == PlaceableKind::Wall)
	{
		for (int index = 0; index < Map::tabModelCount[WALL]; ++index)
		{
			if (Map::tabModelList[WALL][index] == definition->modelId)
				Map::selectedModel = index;
		}
	}
	// 戦闘中はマス番号を-1にして、壁の配置プレビューを表示しない。
	Map::hoverX = build.Preparing() ? cursorX : -1;
	Map::hoverZ = build.Preparing() ? cursorZ : -1;
}

// 未接続のPADを参照しない。押し続ける入力はマス移動に使う。
bool PlayerEditor::PadPressed(int button) const
{
	return GetJoypadNum() > 0 && Input::IsPadPressed(button);
}

// PADの押した瞬間だけを使う。選択・設置の連続発火を防ぐ。
bool PlayerEditor::PadTrigger(int button) const
{
	return GetJoypadNum() > 0 && Input::IsPadTrigger(button);
}

// カメラを回転させてもマップが大きく見切れないよう、角度に応じて最短距離を広げる。
float PlayerEditor::MinimumCameraDistance() const
{
	return 5200.0f * (std::fabs(std::cos(Map::camRotY)) + std::fabs(std::sin(Map::camRotY)));
}

// 右ドラッグで回転、ホイールで距離を変更する。UI領域での操作はカメラへ流さない。
void PlayerEditor::UpdateCamera()
{
	const int mx = Input::GetMouseX(), my = Input::GetMouseY();
	if (OnWorkspace(mx, my) && Input::IsMousePressed(MOUSE_INPUT_RIGHT))
	{
		Map::camRotY += (mx - previousMouseX) * 0.01f;
		// 俯角を0.85～1.35ラジアンに制限し、真横や地面の下から見る角度にならないようにする。
		Map::camRotX = (std::max)(0.85f, (std::min)(1.35f, Map::camRotX + (my - previousMouseY) * 0.01f));
	}
	const int wheel = GetMouseWheelRotVol();
	if (OnWorkspace(mx, my))
	{
		// 遠いカメラほどホイール1段の移動量を増やす。最短距離は角度依存、最遠は12000。
		Map::camDist -= wheel * (std::max)(300.0f, Map::camDist * 0.08f);
		Map::camDist = (std::max)(MinimumCameraDistance(), (std::min)(12000.0f, Map::camDist));
	}
	// マップ描画と同じカメラ・階層平面を使い、表示位置とマウスの選択位置を揃える。
	const VECTOR target = VGet(Map::camTargetX, Map::currentLayer * BLOCK_SIZE, Map::camTargetZ);
	SetCameraPositionAndTarget_UpVecY(VGet(target.x + std::sin(Map::camRotY) * std::cos(Map::camRotX) * Map::camDist,
	                                       target.y + std::sin(Map::camRotX) * Map::camDist + BLOCK_SIZE * 2.0f,
	                                       target.z + std::cos(Map::camRotY) * std::cos(Map::camRotX) * Map::camDist),
	                                  target);
}

// マウスをマップのマスへ変換する。交点がない場合や範囲外の場合はカーソルを未選択にする。
void PlayerEditor::PickCell(int mx, int my)
{
	cursorX = cursorZ = -1;
	if (!OnWorkspace(mx, my))
		return;
	if (!Map::PickCell(mx, my, cursorX, cursorZ))
		cursorX = cursorZ = -1;
}

// WASD・十字キー・左スティックを同じ移動量へまとめ、押し続けたときだけ一定間隔で進める。
void PlayerEditor::MoveCursor(float seconds)
{
	int ax = 0, az = 0;
	if (GetJoypadNum() > 0)
		GetJoypadAnalogInput(&ax, &az, DX_INPUT_PAD1);
	// 正方向が押されていれば1、負方向が押されていれば1を引く。両方なら0になる。
	// スティックは±500を超えて初めて入力とみなし、小さい揺れではカーソルを動かさない。
	const int dx = (Input::IsKeyPressed(KEY_INPUT_A) || PadPressed(PAD_INPUT_LEFT) || ax < -500) -
	               (Input::IsKeyPressed(KEY_INPUT_D) || PadPressed(PAD_INPUT_RIGHT) || ax > 500);
	const int dz = (Input::IsKeyPressed(KEY_INPUT_S) || PadPressed(PAD_INPUT_DOWN) || az > 500) -
	               (Input::IsKeyPressed(KEY_INPUT_W) || PadPressed(PAD_INPUT_UP) || az < -500);
	// 離したフレームでリピート状態を解除する。次に押したときは待ち時間なしで1マス動ける。
	if (!dx && !dz)
	{
		lastDX = lastDZ = 0;
		repeatTime = 0;
		return;
	}
	repeatTime -= seconds;
	// 入力方向が変わった場合か、押し続け用の待ち時間が尽きた場合だけ1マス進める。
	if (dx != lastDX || dz != lastDZ || repeatTime <= 0)
	{
		if (cursorX < 0)
		{
			cursorX = build.BaseX();
			cursorZ = build.BaseY();
		}
		// 移動先を0～最終マスへ収める。マウス操作とは異なり、キー移動では端で止まる。
		cursorX = (std::max)(0, (std::min)(BLOCK_NUM_X - 1, cursorX + dx));
		cursorZ = (std::max)(0, (std::min)(BLOCK_NUM_Z - 1, cursorZ + dz));
		// 方向を切り替えた直後は0.28秒待ち、継続入力は0.10秒間隔。押し始めの行き過ぎを抑える。
		repeatTime = (dx != lastDX || dz != lastDZ) ? 0.28f : 0.10f;
	}
	lastDX = dx;
	lastDZ = dz;
}

// Buildで購入を確定してから描画用配列へ反映する。壁はA枠、タレットは占有情報へ登録する。
BuildResult PlayerEditor::Place()
{
	const auto result = CheckPlacement(cursorX, cursorZ);
	if (result != BuildResult::Success)
		return result;
	const auto& definition = *build.Selected();
	const int model = definition.modelId;
	// 通貨を払う前にモデルの有効性も確認する。モデルが読めない壁を購入して表示だけ欠けるのを防ぐ。
	if (definition.kind == PlaceableKind::Wall &&
	    (Map::selectedModel < 0 || model < 0 || model >= MODEL_MAX || Map::modelHandles[model] < 0))
		return BuildResult::NoDefinition;
	// ここが購入の確定点。これより上の処理は判定のみで、残高やMapの配列を変更しない。
	const auto placed = build.Place(cursorX, cursorZ, Map::currentRot);
	if (placed != BuildResult::Success)
		return placed;
	if (definition.kind == PlaceableKind::Wall)
	{
		// 壁のモデルID・回転・色を同じマスへ記録する。元からあるB枠の壁を上書きする操作は用意しない。
		Map::WallMapA[Map::currentLayer][cursorZ][cursorX] = model;
		Map::WallRotA[Map::currentLayer][cursorZ][cursorX] = Map::currentRot;
		Map::WallColorMapA[Map::currentLayer][cursorZ][cursorX] = Map::editorColorIndex;
	}
	else
	{
		// タレットは地形として保存せず、占有マスとして当たり判定配列へ登録する。
		Map::CollisionMap[Map::currentLayer][cursorZ][cursorX] = 1;
		Map::CollisionBoxOffsetXMap[Map::currentLayer][cursorZ][cursorX] = 0;
		Map::CollisionBoxOffsetZMap[Map::currentLayer][cursorZ][cursorX] = 0;
		// 占有BOXはマス中央、幅・奥行き240の仮寸法。攻撃や敵の移動エンジンへの接続は別途必要。
		Map::CollisionBoxSizeXMap[Map::currentLayer][cursorZ][cursorX] = 240;
		Map::CollisionBoxSizeZMap[Map::currentLayer][cursorZ][cursorX] = 240;
	}
	return BuildResult::Success;
}

// 判定結果を日本語の警告に変換する。警告は短時間だけ表示し、成功時は消す。
void PlayerEditor::ShowResult(BuildResult result)
{
	switch (result)
	{
	case BuildResult::Success:
		warningText.clear();
		break;
	// 以下のu8文字列は日本語の警告。Unicodeエスケープを使い、Shift-JISソースでも実行時はUTF-8にする。
	case BuildResult::NoMoney:
		warningText = "\u901a\u8ca8\u304c\u8db3\u308a\u307e\u305b\u3093";
		break;
	case BuildResult::NotPreparing:
		warningText = "\u6e96\u5099\u4e2d\u306e\u307f\u8a2d\u7f6e\u3067\u304d\u307e\u3059";
		break;
	case BuildResult::BaseFull:
		warningText = "\u62e0\u70b9\u306eHP\u306f\u6e80\u30bf\u30f3\u3067\u3059";
		break;
	case BuildResult::NoDefinition:
		warningText = "\u30e2\u30c7\u30eb\u3092\u8aad\u307f\u8fbc\u3081\u307e\u305b\u3093";
		break;
	default:
		warningText = "\u3053\u3053\u306b\u306f\u8a2d\u7f6e\u3067\u304d\u307e\u305b\u3093";
		break;
	}
	// 成功で警告文が空なら即座に消す。失敗時の警告は2.5秒間だけ表示する。
	warningTime = warningText.empty() ? 0.0f : 2.5f;
}

// 入力を1回更新し、フェーズ・カメラ・選択・購入を処理する。secondsは前フレームからの経過秒数。
void PlayerEditor::Update(float seconds, bool updateInput)
{
    if (!externalBattle && player.UpdateHitStop()) return;
	// 入力はこの画面内で1回だけ更新する。main側でも更新すると「押した瞬間」の情報が失われるので重複させない。
	if (updateInput) Input::Update();
    if (enemySpawnPlacementMode)
    {
        const int mx = Input::GetMouseX(), my = Input::GetMouseY();
        const bool click = Input::IsMouseTrigger(MOUSE_INPUT_LEFT);
        if (Input::IsKeyTrigger(KEY_INPUT_ESCAPE) || Input::IsKeyTrigger(KEY_INPUT_RETURN))
        {
            enemySpawnPlacementMode = false;
            enemySpawnPlacementIndex = -1;
            enemyDataEditorOpen = true;
            enemyDataEditorMessage = "\\u914d\\u7f6e\\u3092\\u7d42\\u4e86\\u3057\\u307e\\u3057\\u305f\\u3002F5\\u3067CSV\\u4fdd\\u5b58";
        }
        else
        {
            UpdateCamera();
            std::vector<int> waveRows;
            for (int i = 0; i < static_cast<int>(waveData.spawns.size()); ++i)
                if (waveData.spawns[i].wave == enemySpawnWaveFilter) waveRows.push_back(i);
            if (!waveRows.empty())
            {
                if (Input::IsKeyTrigger(KEY_INPUT_UP)) enemyDataRow = (enemyDataRow + static_cast<int>(waveRows.size()) - 1) % static_cast<int>(waveRows.size());
                if (Input::IsKeyTrigger(KEY_INPUT_DOWN)) enemyDataRow = (enemyDataRow + 1) % static_cast<int>(waveRows.size());
                enemyDataRow = (std::min)(enemyDataRow, static_cast<int>(waveRows.size()) - 1);
                enemySpawnPlacementIndex = waveRows[enemyDataRow];
            }
            const bool pickedCell = Map::PickCell(mx, my, cursorX, cursorZ);
            if (pickedCell && click && OnWorkspace(mx, my) && enemySpawnPlacementIndex >= 0 &&
                enemySpawnPlacementIndex < static_cast<int>(waveData.spawns.size()))
            {
                int clickedSpawnIndex = -1;
                for (int index : waveRows)
                {
                    const auto& spawn = waveData.spawns[index];
                    if (spawn.layer == Map::currentLayer && spawn.x == cursorX && spawn.z == cursorZ)
                    {
                        clickedSpawnIndex = index;
                        break;
                    }
                }
                if (clickedSpawnIndex >= 0)
                {
                    enemySpawnPlacementIndex = clickedSpawnIndex;
                    const auto row = std::find(waveRows.begin(), waveRows.end(), clickedSpawnIndex);
                    enemyDataRow = static_cast<int>(row - waveRows.begin());
                    enemyDataEditorMessage = "\\u6575\\u306e\\u4f4d\\u7f6e\\u3092\\u9078\\u629e\\u4e2d\\u3002\\u5e8a\\u3092\\u30af\\u30ea\\u30c3\\u30af\\u3059\\u308b\\u3068\\u79fb\\u52d5";
                }
                else
                {
                    auto& spawn = waveData.spawns[enemySpawnPlacementIndex];
                    spawn.layer = Map::currentLayer;
                    spawn.x = cursorX;
                    spawn.z = cursorZ;
                    enemyDataEditorMessage = "\\u79fb\\u52d5\\u3057\\u307e\\u3057\\u305f\\u3002\\u7d9a\\u3051\\u3066\\u4ed6\\u306e\\u6575\\u3082\\u914d\\u7f6e\\u3067\\u304d\\u307e\\u3059";
                }
            }
        }
        previousMouseX = mx;
        previousMouseY = my;
        return;
    }
    if (enemyDataEditorOpen)
    {
        UpdateEnemyDataEditor();
        previousMouseX = Input::GetMouseX();
        previousMouseY = Input::GetMouseY();
        return;
    }
    if (build.Preparing() && Input::IsKeyTrigger(KEY_INPUT_F2))
    {
        enemyDataEditorOpen = true;
        enemyDataEditorMessage.clear();
        return;
    }
	const WavePhase phaseBeforeTimer = waveManager.Phase();
	if (!placementOnly) waveManager.Update(seconds);
	// Timed preparation also needs to launch the external battle scene when its timer expires.
	if (externalBattle && phaseBeforeTimer == WavePhase::Preparation && waveManager.Phase() == WavePhase::Battle)
		battleRequested = true;
	// 時間切れで自動開始した直後から購入を止めるため、WaveManagerの状態を最初にBuildへ渡す。
	// ウェーブCSVが空でも、配置専用画面として編集できるようにする。
build.SetPreparing(placementOnly || waveData.phases.empty() || waveManager.Phase() == WavePhase::Preparation);
	warningTime = (std::max)(0.0f, warningTime - seconds);
	const int mx = Input::GetMouseX(), my = Input::GetMouseY();
	UpdateCamera();
	const bool click = Input::IsMouseTrigger(MOUSE_INPUT_LEFT);
	// マウスを動かしたか、マップをクリックしたときだけマスを拾い直す。静止したマウスでWASDの移動を戻さない。
	if (mx != previousMouseX || my != previousMouseY || (click && OnWorkspace(mx, my)))
		PickCell(mx, my);
	if (build.Preparing())
	{
		// 左右キーとPADのL/Rを同じ選択操作へまとめる。Triggerなので押し続けても種類は連続で切り替わらない。
		if (Input::IsKeyTrigger(KEY_INPUT_LEFT) || PadTrigger(PAD_INPUT_5))
			build.Select(-1);
		if (Input::IsKeyTrigger(KEY_INPUT_RIGHT) || PadTrigger(PAD_INPUT_6))
			build.Select(1);
		// 回転は0→1→2→3→0の4方向。1回のR入力で90度分だけ進める。
		if (Input::IsKeyTrigger(KEY_INPUT_R))
			Map::currentRot = (Map::currentRot + 1) % 4;
		MoveCursor(seconds);
	}
	SyncSelection();
	// マップ内クリック・Enter・PADボタン1のどれでも同じPlaceを使う。禁止中なら結果を警告として表示する。
	if ((click && OnWorkspace(mx, my)) || Input::IsKeyTrigger(KEY_INPUT_RETURN) || PadTrigger(PAD_INPUT_1))
		ShowResult(Place());
	if (click && mx >= SlotLeft && mx < SlotLeft + SlotWidth * static_cast<int>(build.Definitions().size()) &&
	    my >= ToolbarTop + 22 && my < SCREEN_H - 8 && build.Preparing())
	{
		// 購入欄の左端からの距離÷1枠の幅で、クリックした枠の番号を求める。選択APIを使ってそのIDへ揃える。
		const size_t index = static_cast<size_t>((mx - SlotLeft) / SlotWidth);
		const int id = build.Definitions()[index].id;
		while (build.Selected()->id != id)
			build.Select(1);
	}
	// Hと回復ボタンを共通処理へ渡す。戦闘中や満タン時の拒否はBuild側のHealBaseが担当する。
	if (Input::IsKeyTrigger(KEY_INPUT_H) || (click && mx >= 970 && mx < 1262 && my >= 418 && my < 458))
		ShowResult(build.HealBase());
	// 準備完了ボタン・Space・PADボタン7で手動開始する。すでに戦闘中なら開始処理は呼ばない。
	const bool readyClick = click && mx >= 970 && mx < 1262 && my >= 468 && my < 526;
	if ((placementOnly || waveData.phases.empty()) && (Input::IsKeyTrigger(KEY_INPUT_ESCAPE) || readyClick ||
	                      Input::IsKeyTrigger(KEY_INPUT_SPACE) || PadTrigger(PAD_INPUT_7)))
		exitRequested = true;
	else if (build.Preparing() && (readyClick || Input::IsKeyTrigger(KEY_INPUT_SPACE) || PadTrigger(PAD_INPUT_7)))
	{
		if (waveManager.BeginBattle() && externalBattle)
			battleRequested = true;
	}
	build.SetPreparing(placementOnly || waveData.phases.empty() || waveManager.Phase() == WavePhase::Preparation);
	// 次フレームのドラッグ量・マウス移動判定に使う位置を保存する。最後にプレビューも新しい状態へ合わせる。

    // 移動するのは戦闘中だけ。準備中のWASD/PADは設置カーソルに使う。
    if (!placementOnly && waveManager.Phase() == WavePhase::Battle && !externalBattle)
    {
        if (!wavePlayback.Active())
            wavePlayback.Start(waveData, waveManager.Wave(), Map::currentLayer, build.BaseX(), build.BaseY(), build);
        Angle cameraAngle = {Map::camRotY, Map::camRotX};
        player.SetCameraAngle(cameraAngle);
		if (player.IsAlive()) {
			player.UpdateLockOn(wavePlayback.GetEnemyManager());
			player.Update();
		}
        else if (build.BaseHP() > 0)
        {
            respawnTimer = (std::max)(0.0f, respawnTimer - seconds);
            if (respawnTimer == 0.0f && respawnX >= 0 && respawnZ >= 0)
                player.Respawn(VGet(Map::CellToWorldCenter(respawnX), Map::currentLayer * BLOCK_SIZE,
                                    Map::CellToWorldCenter(respawnZ)), Map::currentLayer);
        }
        const bool playerWasAlive = player.IsAlive();
        const int stopMs = wavePlayback.Complete() ? 0 : wavePlayback.Update(seconds, player, build);
        if (stopMs > 0) { player.StartHitStop(stopMs); return; }
        if (playerWasAlive && !player.IsAlive())
            respawnTimer = PlayerRespawnDelay;
        if (build.BaseHP() == 0)
        {
			player.ClearLockOn();
            wavePlayback.Stop();
            waveManager.EndGame();
        }
        else if (wavePlayback.Complete())
        {
			player.ClearLockOn();
            wavePlayback.Stop();
            waveManager.FinishBattle();
        }
    }
    previousMouseX = mx;
    previousMouseY = my;
    SyncSelection();
}

// HP・所持通貨・フェーズ・購入欄を描く。プレイヤーHPは未実装のため仮の100/100表示。
void PlayerEditor::InitializeBattlePlayer(Player& battlePlayer) const
{
    battlePlayer.SetMaxHp(playerMaxHp);
    battlePlayer.Init(VGet(Map::CellToWorldCenter(respawnX), Map::currentLayer * BLOCK_SIZE,
                           Map::CellToWorldCenter(respawnZ)), Map::currentLayer);
}

void PlayerEditor::RespawnBattlePlayer(Player& battlePlayer) const
{
    battlePlayer.Respawn(VGet(Map::CellToWorldCenter(respawnX), Map::currentLayer * BLOCK_SIZE,
                              Map::CellToWorldCenter(respawnZ)), Map::currentLayer);
}

int PlayerEditor::UpdateBattle(float seconds, Player& battlePlayer)
{
    if (waveManager.Phase() != WavePhase::Battle)
        return 0;
    if (!wavePlayback.Active())
        wavePlayback.Start(waveData, waveManager.Wave(), Map::currentLayer, build.BaseX(), build.BaseY(), build);
    const int stopMs = wavePlayback.Complete() ? 0 : wavePlayback.Update(seconds, battlePlayer, build);
    if (stopMs > 0) return stopMs;
    if (build.BaseHP() == 0)
    {
		battlePlayer.ClearLockOn();
        wavePlayback.Stop();
        waveManager.EndGame();
    }
    else if (wavePlayback.Complete())
    {
		battlePlayer.ClearLockOn();
        wavePlayback.Stop();
        waveManager.FinishBattle();
    }
    build.SetPreparing(waveManager.Phase() == WavePhase::Preparation);
    return 0;
}

void PlayerEditor::SyncPlacedObjectsToGameMap() const
{
	const int layer = Map::currentLayer;
	for (const auto& object : build.Objects())
	{
		const auto* definition = build.FindDefinition(object.definitionId);
		if (!definition || !Map::IsMapPosValid(layer, object.y, object.x))
			continue;
		if (definition->kind == PlaceableKind::Wall)
		{
			GameWallMapA[layer][object.y][object.x] = definition->modelId;
			GameWallRotA[layer][object.y][object.x] = object.rotation;
			GameWallColorMapA[layer][object.y][object.x] = Map::WallColorMapA[layer][object.y][object.x];
		}
		else
		{
			GameCollisionMap[layer][object.y][object.x] = 1;
			GameCollisionBoxOffsetXMap[layer][object.y][object.x] = 0;
			GameCollisionBoxOffsetZMap[layer][object.y][object.x] = 0;
			GameCollisionBoxSizeXMap[layer][object.y][object.x] = 240;
			GameCollisionBoxSizeZMap[layer][object.y][object.x] = 240;
		}
	}
}

std::vector<VECTOR> PlayerEditor::MiniMapObjectPositions() const
{
    std::vector<VECTOR> positions;
    positions.reserve(build.Objects().size());
    for (const auto& object : build.Objects())
        positions.push_back(VGet(Map::CellToWorldCenter(object.x), Map::currentLayer * BLOCK_SIZE,
                                 Map::CellToWorldCenter(object.y)));
    return positions;
}

void PlayerEditor::DrawPreparationPreview() const
{
    if (!build.Preparing() || placementOnly || waveData.phases.empty())
        return;
    const int wave = waveManager.Wave();
    EnemyPreview().Draw(waveData, wave, Map::currentLayer, build.BaseX(), build.BaseY());
    const auto routes = wavePlayback.PreviewRoutes(waveData, wave, Map::currentLayer,
                                                    build.BaseX(), build.BaseY(), build);
    const int oldLighting = GetLightEnable();
    SetUseLighting(FALSE);
    SetLightEnable(FALSE);
    for (const auto& route : routes)
    {
        for (size_t i = 1; i < route.size(); ++i)
            DrawLine3D(route[i - 1], route[i], GetColor(255, 136, 65));
    }
    SetLightEnable(oldLighting);
    SetUseLighting(TRUE);
}

void PlayerEditor::DrawBattleObjects() const
{
	arenaDraw.DrawBase(build.BaseX(), build.BaseY(), Map::currentLayer);
    wavePlayback.Draw(Map::currentLayer);
    DrawTurrets();
    DrawPlacedObjectHPBars();
}

void PlayerEditor::DrawOverlay() const
{
	const int panel = GetColor(24, 33, 44);
	const int text = GetColor(237, 242, 246);
	const int muted = GetColor(157, 174, 190);
	const int gold = GetColor(255, 213, 80);
	const int border = GetColor(94, 117, 137);
	const int left = 24;
	const int right = SCREEN_W - 24;

	// Keep the map visible and group status into small floating panels.
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 225);
	DrawBox(left, 24, 340, 126, panel, TRUE);
	DrawBox(left, 24, 340, 126, border, FALSE);
	DrawBox(SCREEN_W - 310, 24, right, 176, panel, TRUE);
	DrawBox(SCREEN_W - 310, 24, right, 176, border, FALSE);
	DrawBox(SCREEN_W - 310, 190, right, 398, panel, TRUE);
	DrawBox(SCREEN_W - 310, 190, right, 398, border, FALSE);
	DrawBox(0, ToolbarTop, SCREEN_W, SCREEN_H, GetColor(16, 23, 31), TRUE);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

	SetFontSize(16);
	DrawString(40, 34, "\u30d7\u30ec\u30a4\u30e4\u30fc", muted);
	DrawString(40, 58, "HP", text);
	DrawBox(92, 59, 310, 75, GetColor(49, 60, 72), TRUE);
	DrawBox(94, 61, 94 + 214 * player.GetHp() / (std::max)(1, player.GetMaxHp()), 73,
	        GetColor(66, 166, 222), TRUE);
	DrawFormatString(238, 40, text, "%s", player.GetJob() == JobType::Mage ? "MAGE" : "WARRIOR");
	DrawString(40, 88, "\u62e0\u70b9", text);
	DrawBox(92, 89, 310, 105, GetColor(49, 60, 72), TRUE);
	DrawBox(94, 91, 94 + 214 * build.BaseHP() / (std::max)(1, build.BaseMaxHP()), 103,
	        GetColor(83, 202, 126), TRUE);
	DrawFormatString(222, 84, text, "%d / %d", build.BaseHP(), build.BaseMaxHP());

	const int wave = waveManager.Wave();
	DrawString(SCREEN_W - 292, 34, "\u6b21\u306e\u30a6\u30a7\u30fc\u30d6", gold);
	DrawFormatString(SCREEN_W - 292, 58, text, "WAVE %d", wave);
	int uniqueKinds = 0;
	std::array<int, 3> shownEnemyIds = {-1, -1, -1};
	for (const auto& spawn : waveData.spawns)
	{
		if (spawn.wave != wave)
			continue;
		bool alreadyShown = false;
		for (int id : shownEnemyIds)
			if (id == spawn.enemyId) alreadyShown = true;
		if (!alreadyShown && uniqueKinds < static_cast<int>(shownEnemyIds.size()))
			shownEnemyIds[uniqueKinds++] = spawn.enemyId;
	}
	int enemyTextY = 84;
	for (int i = 0; i < uniqueKinds; ++i)
	{
		const auto* enemy = waveData.FindEnemy(shownEnemyIds[i]);
		if (enemy)
		{
			DrawString(SCREEN_W - 292, enemyTextY, enemy->name.c_str(), text);
			enemyTextY += 20;
		}
	}
	if (build.Preparing() && waveManager.Timed())
	{
		const int seconds = static_cast<int>(std::ceil(waveManager.Remaining()));
		DrawFormatString(SCREEN_W - 150, 146, gold, "%02d:%02d", seconds / 60, seconds % 60);
	}
	DrawFormatString(SCREEN_W - 292, 146, muted, "\u6240\u6301\u901a\u8ca8 %d", build.Money());

	const auto* selected = build.Selected();
	DrawString(SCREEN_W - 292, 204, "\u9078\u629e\u4e2d", muted);
	if (selected)
	{
		DrawString(SCREEN_W - 292, 230, selected->name.c_str(), gold);
		DrawFormatString(SCREEN_W - 292, 260, text, "\u4fa1\u683c  %d", selected->cost);
		DrawFormatString(SCREEN_W - 292, 284, text, "\u8010\u4e45  %d", selected->hp);
		if (selected->kind == PlaceableKind::Turret)
			DrawFormatString(SCREEN_W - 292, 308, text, "\u653b\u6483\u529b  %d", selected->damage);
		else
			DrawString(SCREEN_W - 292, 308, "\u9632\u885b\u58c1", text);
		DrawString(SCREEN_W - 292, 348, "\u30de\u30c3\u30d7\u3092\u30af\u30ea\u30c3\u30af\u3057\u3066\u914d\u7f6e", muted);
		DrawString(SCREEN_W - 292, 370, "WASD: \u79fb\u52d5  R: \u56de\u8ee2", muted);
	}

	const auto drawButton = [&](int y1, int y2, const char* label, int fill)
	{
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 235);
		DrawBox(SCREEN_W - 310, y1, right, y2, fill, TRUE);
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
		DrawBox(SCREEN_W - 310, y1, right, y2, border, FALSE);
		DrawString(SCREEN_W - 292, y1 + 10, label, text);
	};
	drawButton(418, 458, "H  \u62e0\u70b9\u3092\u56de\u5fa9", GetColor(49, 88, 67));
	drawButton(468, 526, placementOnly ? "\u914d\u7f6e\u3092\u7d42\u4e86" : "\u6e96\u5099\u5b8c\u4e86  [SPACE]",
	           build.Preparing() ? GetColor(37, 115, 165) : GetColor(73, 82, 94));

	SetFontSize(14);
	DrawString(SlotLeft, ToolbarTop + 4, "\u8a2d\u7f6e\u7269  /  \u9078\u629e", muted);
	DrawString(24, ToolbarTop + 38, "WASD  \u30de\u30b9\u79fb\u52d5", muted);
	DrawString(24, ToolbarTop + 66, "Enter  \u914d\u7f6e", muted);
	DrawString(24, ToolbarTop + 94, "R  \u56de\u8ee2", muted);
	for (size_t index = 0; index < build.Definitions().size(); ++index)
	{
		const auto& definition = build.Definitions()[index];
		const int x = SlotLeft + static_cast<int>(index) * SlotWidth;
		const int cardRight = x + SlotWidth - 8;
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 235);
		DrawBox(x, ToolbarTop + 22, cardRight, SCREEN_H - 8, panel, TRUE);
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
		DrawBox(x, ToolbarTop + 22, cardRight, SCREEN_H - 8,
		        selected && selected->id == definition.id ? gold : border, FALSE);
		if (definition.kind == PlaceableKind::Turret)
			objectDraw.DrawTurretIcon(x + 45, ToolbarTop + 28, 38);
		else if (definition.modelId >= 0 && definition.modelId < MODEL_MAX && Map::paletteTex[definition.modelId] >= 0)
			DrawExtendGraph(x + 45, ToolbarTop + 28, x + 83, ToolbarTop + 66, Map::paletteTex[definition.modelId], TRUE);
		DrawString(x + 10, ToolbarTop + 70, definition.name.c_str(), text);
		DrawFormatString(x + 10, ToolbarTop + 94, gold, "%d G", definition.cost);
	}
	if (warningTime > 0)
	{
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 235);
		DrawBox(410, ToolbarTop - 40, 790, ToolbarTop - 8, panel, TRUE);
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
		DrawString(424, ToolbarTop - 34, warningText.c_str(), GetColor(255, 145, 145));
	}
	SetFontSize(20);
}

void PlayerEditor::DrawPlacedObjectHPBars() const
{
	const VECTOR cameraPosition = GetCameraPosition();
	for (const auto& object : build.Objects())
	{
		const auto* definition = build.FindDefinition(object.definitionId);
		if (!definition || definition->hp <= 0 || object.hp >= definition->hp)
			continue;
		const VECTOR wallPosition = VGet(Map::CellToWorldCenter(object.x), Map::currentLayer * BLOCK_SIZE,
		                                 Map::CellToWorldCenter(object.y));
		VECTOR towardCamera = VSub(cameraPosition, wallPosition);
		const float cameraDistance = VSize(towardCamera);
		if (cameraDistance > 0.001f)
			towardCamera = VScale(towardCamera, 1.0f / cameraDistance);
		else
			towardCamera = VGet(0.0f, 0.0f, -1.0f);
		VECTOR right = VGet(towardCamera.z, 0.0f, -towardCamera.x);
		const float rightLength = VSize(right);
		if (rightLength > 0.001f)
			right = VScale(right, 1.0f / rightLength);
		else
			right = VGet(1.0f, 0.0f, 0.0f);
		VECTOR up = VGet(towardCamera.y * right.z - towardCamera.z * right.y,
		                 towardCamera.z * right.x - towardCamera.x * right.z,
		                 towardCamera.x * right.y - towardCamera.y * right.x);
		up = VNorm(up);
		const float width = 150.0f;
		const float height = 16.0f;
		const float ratio = (std::max)(0.0f, (std::min)(1.0f, static_cast<float>(object.hp) / definition->hp));
		const float barOffset = definition->kind == PlaceableKind::Wall ? BLOCK_SIZE * 0.82f : BLOCK_SIZE * 0.5f;
		const VECTOR center = VAdd(wallPosition, VGet(0.0f, barOffset, 0.0f));
		const VECTOR left = VSub(center, VScale(right, width * 0.5f));
		const VECTOR fullRight = VAdd(center, VScale(right, width * 0.5f));
		const auto drawQuad = [&](VECTOR edgeLeft, VECTOR edgeRight, unsigned int color, float depth)
		{
			const VECTOR offset = VScale(towardCamera, depth);
			const VECTOR bottomLeft = VAdd(VSub(edgeLeft, VScale(up, height * 0.5f)), offset);
			const VECTOR bottomRight = VAdd(VSub(edgeRight, VScale(up, height * 0.5f)), offset);
			const VECTOR topRight = VAdd(VAdd(edgeRight, VScale(up, height * 0.5f)), offset);
			const VECTOR topLeft = VAdd(VAdd(edgeLeft, VScale(up, height * 0.5f)), offset);
			DrawTriangle3D(bottomLeft, bottomRight, topRight, color, TRUE);
			DrawTriangle3D(bottomLeft, topRight, topLeft, color, TRUE);
		};
		drawQuad(left, fullRight, GetColor(36, 40, 46), 0.0f);
		const int red = static_cast<int>(255.0f * (1.0f - ratio));
		const int green = static_cast<int>(210.0f * ratio);
		drawQuad(left, VAdd(left, VScale(right, width * ratio)), GetColor(red, green, 55), 1.0f);
	}
}

void PlayerEditor::DrawTurrets() const
{
	for (size_t index = 0; index < build.Objects().size(); ++index)
	{
		const auto& object = build.Objects()[index];
		// 記録のdefinitionIdから種類を引き直す。購入済みの壁はMap側で描くので、このループではタレットだけ描く。
		const auto* definition = build.FindDefinition(object.definitionId);
		if (definition && definition->kind == PlaceableKind::Turret && definition->modelId >= 0 &&
		    definition->modelId < MODEL_MAX)
			objectDraw.DrawTurret(Map::modelHandles[definition->modelId],
			                      VGet(Map::CellToWorldCenter(object.x), Map::currentLayer * BLOCK_SIZE,
			                           Map::CellToWorldCenter(object.y)),
			                      wavePlayback.TurretFacingAngle(index, object.rotation), false, true);
	}
	const auto* selected = build.Selected();
	if (build.Preparing() && selected && selected->kind == PlaceableKind::Turret &&
	    Map::IsMapPosValid(Map::currentLayer, cursorZ, cursorX))
	{
		// A just-placed turret occupies the cursor cell; don't draw its invalid wireframe preview over the real turret.
		const auto placement = CheckPlacement(cursorX, cursorZ);
		if (placement != BuildResult::Occupied)
			if (selected->modelId >= 0 && selected->modelId < MODEL_MAX)
				objectDraw.DrawTurret(
				    Map::modelHandles[selected->modelId],
				    VGet(Map::CellToWorldCenter(cursorX), Map::currentLayer * BLOCK_SIZE,
				         Map::CellToWorldCenter(cursorZ)),
				    Map::currentRot * DX_PI_F * 0.5f, true, placement == BuildResult::Success);
	}
}

// 固定マップ→拠点／プレイヤー→戦闘中の敵プレビュー→設置物→UIの順に描く。
void PlayerEditor::Draw()
{
	Map::camDist = (std::max)(Map::camDist, MinimumCameraDistance());
	SyncSelection();
	SetUseCharCodeFormat(DX_CHARCODEFORMAT_SHIFTJIS);
	const int previousMapSelection = Map::selectedModel;
	if (enemySpawnPlacementMode) Map::selectedModel = -1;
	Map::Draw();
	Map::selectedModel = previousMapSelection;
	arenaDraw.Draw(build.BaseX(), build.BaseY(), Map::currentLayer);
	DrawPreparationPreview();
	// 仮の固定モデルを外し、コピーした元Playerの描画に一本化する。
	player.Draw();
	if (!placementOnly && waveManager.Phase() == WavePhase::Battle)
		wavePlayback.Draw(Map::currentLayer);
	player.DrawLockOnIndicator();
	DrawTurrets();
	DrawPlacedObjectHPBars();

	// 素材読込のShift-JISからUI用UTF-8へ戻してから、日本語のHUDを描く。
	SetUseCharCodeFormat(DX_CHARCODEFORMAT_SHIFTJIS);
	if (!enemySpawnPlacementMode) DrawOverlay();
    if (enemySpawnPlacementMode)
    {
        DrawEnemySpawnPlacementPreview();
        if (cursorX >= 0 && cursorZ >= 0)
            DrawSphere3D(VGet(Map::CellToWorldCenter(cursorX), Map::currentLayer * BLOCK_SIZE + 20,
                              Map::CellToWorldCenter(cursorZ)),
                         70.0f, 12, GetColor(255, 216, 92), GetColor(255, 255, 255), TRUE);
        SetFontSize(18);
        DrawString(240, 66, "\u660e\u308b\u3044\u30e2\u30c7\u30eb\uff1d\u9078\u629e\u30a6\u30a7\u30fc\u30d6 / \u9752\u70b9\uff1d\u4ed6\u30a6\u30a7\u30fc\u30d6", GetColor(255, 216, 92));
        DrawString(240, 90, "\u5e8a\u3092\u30af\u30ea\u30c3\u30af\uff1d\u914d\u7f6e / \u6575\u3092\u30af\u30ea\u30c3\u30af\uff1d\u9078\u629e / \u4e0a\u4e0b\u30ad\u30fc\uff1d\u5207\u66ff / Esc\u30fbEnter\uff1d\u7de8\u96c6\u753b\u9762\u306b\u623b\u308b", GetColor(255, 216, 92));
        SetFontSize(20);
    }
    if (enemyDataEditorOpen) DrawEnemyDataEditor();
}

// 床・装飾・拠点の内容をハッシュ化する。購入操作が固定マップを壊していないかテストで確認する。
// Show every configured enemy spawn and the selected enemy's cursor preview during placement.
void PlayerEditor::DrawEnemySpawnPlacementPreview() const
{
    const int lighting = GetLightEnable();
    SetUseLighting(FALSE);
    SetLightEnable(FALSE);
    int selectedSpawnIndex = -1;
    int visibleRow = 0;
    for (int i = 0; i < static_cast<int>(waveData.spawns.size()); ++i)
        if (waveData.spawns[i].wave == enemySpawnWaveFilter)
        {
            if (visibleRow == enemyDataRow) selectedSpawnIndex = i;
            ++visibleRow;
        }
    for (size_t i = 0; i < waveData.spawns.size(); ++i)
    {
        const auto& spawn = waveData.spawns[i];
        const VECTOR markerPosition = VGet(Map::CellToWorldCenter(spawn.x), spawn.layer * BLOCK_SIZE + 25,
                                           Map::CellToWorldCenter(spawn.z));
        if (spawn.wave != enemySpawnWaveFilter)
        {
            DrawSphere3D(markerPosition, 42.0f, 10, GetColor(100, 135, 155), GetColor(150, 180, 195), TRUE);
            const VECTOR otherLabel = ConvWorldPosToScreenPos(VGet(markerPosition.x, markerPosition.y + 55.0f, markerPosition.z));
            SetFontSize(14);
            DrawFormatString(static_cast<int>(otherLabel.x), static_cast<int>(otherLabel.y), GetColor(150, 180, 195), "W%d", spawn.wave);
            continue;
        }
        const auto* definition = waveData.FindEnemy(spawn.enemyId);
        if (!definition || definition->modelId < 0 || definition->modelId >= MODEL_MAX)
            continue;
        const int handle = Map::modelHandles[definition->modelId];
        if (handle < 0)
            continue;
        const VECTOR oldPosition = MV1GetPosition(handle);
        const VECTOR oldRotation = MV1GetRotationXYZ(handle);
        const VECTOR oldScale = MV1GetScale(handle);
        const VECTOR position = VGet(Map::CellToWorldCenter(spawn.x), spawn.layer * BLOCK_SIZE + 8,
                                     Map::CellToWorldCenter(spawn.z));
        MV1SetPosition(handle, position);
        MV1SetRotationXYZ(handle, VGet(0, DX_PI_F, 0));
        MV1SetScale(handle, VScale(oldScale, definition->size));
        const bool selected = static_cast<int>(i) == selectedSpawnIndex;
        const COLOR_F tint = GetColorF(selected ? 1.0f : 0.78f, selected ? 0.82f : 0.86f, 1.0f, 1.0f);
        MV1SetDifColorScale(handle, tint);
        MV1SetAmbColorScale(handle, tint);
        MV1DrawModel(handle);
        MV1SetDifColorScale(handle, GetColorF(1, 1, 1, 1));
        MV1SetAmbColorScale(handle, GetColorF(1, 1, 1, 1));
        MV1SetPosition(handle, oldPosition);
        MV1SetRotationXYZ(handle, oldRotation);
        MV1SetScale(handle, oldScale);
        const VECTOR label = ConvWorldPosToScreenPos(VGet(position.x, position.y + 220.0f, position.z));
        SetFontSize(14);
        DrawFormatString(static_cast<int>(label.x), static_cast<int>(label.y), GetColor(255, 225, 120),
                         "W%d #%d", spawn.wave, static_cast<int>(i));
    }
    if (selectedSpawnIndex >= 0 && cursorX >= 0 && cursorZ >= 0)
    {
        const auto& selected = waveData.spawns[selectedSpawnIndex];
        const auto* definition = waveData.FindEnemy(selected.enemyId);
        if (definition && definition->modelId >= 0 && definition->modelId < MODEL_MAX)
        {
            const int handle = Map::modelHandles[definition->modelId];
            if (handle >= 0)
            {
                const VECTOR oldPosition = MV1GetPosition(handle);
                const VECTOR oldRotation = MV1GetRotationXYZ(handle);
                const VECTOR oldScale = MV1GetScale(handle);
                MV1SetPosition(handle, VGet(Map::CellToWorldCenter(cursorX), Map::currentLayer * BLOCK_SIZE + 8,
                                            Map::CellToWorldCenter(cursorZ)));
                MV1SetRotationXYZ(handle, VGet(0, DX_PI_F, 0));
                MV1SetScale(handle, VScale(oldScale, definition->size));
                const COLOR_F tint = GetColorF(1.0f, 0.9f, 0.45f, 0.75f);
                MV1SetDifColorScale(handle, tint);
                MV1SetAmbColorScale(handle, tint);
                MV1DrawModel(handle);
                MV1SetDifColorScale(handle, GetColorF(1, 1, 1, 1));
                MV1SetAmbColorScale(handle, GetColorF(1, 1, 1, 1));
                MV1SetPosition(handle, oldPosition);
                MV1SetRotationXYZ(handle, oldRotation);
                MV1SetScale(handle, oldScale);
            }
        }
    }
    SetFontSize(20);
    SetLightEnable(lighting);
    SetUseLighting(TRUE);
}

unsigned long long PlayerEditor::TerrainFingerprint() const
{
	unsigned long long hash = 14695981039346656037ULL;
	// FNV-1a形式で各整数を混ぜる。購入で変える壁やタレットの占有情報は、この比較対象に含めない。
	const auto add = [&](int value) { hash = (hash ^ static_cast<unsigned int>(value)) * 1099511628211ULL; };
	for (int y = 0; y < BLOCK_NUM_Y; ++y)
		for (int z = 0; z < BLOCK_NUM_Z; ++z)
			for (int x = 0; x < BLOCK_NUM_X; ++x)
			{
				add(Map::FloorMap[y][z][x]);
				add(Map::FloorRot[y][z][x]);
				add(Map::FloorColorMap[y][z][x]);
				add(Map::CornerMap[y][z][x]);
				add(Map::DecoMap[y][z][x]);
				add(Map::EventMap[y][z][x]);
			}
	return hash;
}

// 壁とタレットを購入し、占有・回転・通貨不足・マウス選択・描画を確認する。通常プレイでは呼ばない。
bool PlayerEditor::CaptureSmokeTest(const std::string& path)
{
	if (currentMapName == "arena")
	{
		int floorCount = 0;
		for (int z = 0; z < BLOCK_NUM_Z; ++z)
			for (int x = 0; x < BLOCK_NUM_X; ++x)
				if (Map::FloorMap[Map::currentLayer][z][x] >= 0)
					++floorCount;
		const VECTOR playerPosition = player.GetPosition();
		if (floorCount == 0 || !Map::CanStand(playerPosition.x, playerPosition.z, 60, player.GetLayer()))
			return false;
	}
	// テスト専用の選択補助。対象種類がなければ失敗し、最大で定義数ぶんだけ探して無限ループを避ける。
	const auto selectKind = [&](PlaceableKind kind)
	{
		const auto first = std::find_if(build.Definitions().begin(), build.Definitions().end(),
		                                [&](const Definition& definition) { return definition.kind == kind; });
		if (first == build.Definitions().end())
			return false;
		for (size_t index = 0; index < build.Definitions().size(); ++index)
		{
			if (build.Selected()->id == first->id)
			{
				SyncSelection();
				return true;
			}
			build.Select(1);
		}
		return false;
	};
	// 画面の操作と同じPlaceを使い、置けるマスを端から探して1個購入する。
	const auto placeFree = [&]()
	{
		for (int z = BLOCK_NUM_Z - 1; z >= 0; --z)
			for (int x = BLOCK_NUM_X - 1; x >= 0; --x)
			{
				cursorX = x;
				cursorZ = z;
				if (CheckPlacement(x, z) == BuildResult::Success)
					return Place() == BuildResult::Success;
			}
		return false;
	};
	if (!selectKind(PlaceableKind::Wall) || !placeFree())
		return false;
	// 回転したタレットを置き、購入記録の向きとMapのBOX登録が両方反映されているかを調べる。
	Map::currentRot = 1;
	if (!selectKind(PlaceableKind::Turret) || !placeFree())
		return false;
	const auto& turret = build.Objects().back();
	if (turret.rotation != 1 || Map::CollisionMap[Map::currentLayer][turret.y][turret.x] < 0 ||
	    Map::CollisionBoxSizeXMap[Map::currentLayer][turret.y][turret.x] != 240)
		return false;
	// 同じマスへもう一度置こうとしても重複配置できないことを確認する。
	if (Place() != BuildResult::Occupied)
		return false;
	if (!selectKind(PlaceableKind::Wall) || !placeFree() || !placeFree())
		return false;
	// 壁3個(50×3)とタレット1個(150)で初期300を使い切る。地形ハッシュが変わらないことも同時に確認する。
	if (build.Objects().size() != 4 || build.Money() != 0 || TerrainFingerprint() != mapHash)
		return false;
	if (!selectKind(PlaceableKind::Turret))
		return false;
	Draw();
	for (int z = 0; z < BLOCK_NUM_Z; ++z)
		for (int x = 0; x < BLOCK_NUM_X; ++x)
		{
			if (CheckPlacement(x, z) == BuildResult::NoMoney)
			{
				// ワールド上のマス中心を画面へ投影し、逆にPickCellで選び直す。同じマスなら描画と選択の座標が一致している。
				const auto screen = ConvWorldPosToScreenPos(
				    VGet(Map::CellToWorldCenter(x), Map::currentLayer * BLOCK_SIZE, Map::CellToWorldCenter(z)));
				const int mx = static_cast<int>(screen.x), my = static_cast<int>(screen.y);
				if (!OnWorkspace(mx, my))
					continue;
				PickCell(mx, my);
				if (cursorX != x || cursorZ != z)
					return false;
				const auto result = Place();
				if (result != BuildResult::NoMoney || build.Objects().size() != 4 || TerrainFingerprint() != mapHash)
					return false;
				ShowResult(result);
				Draw();
				if (!Map::SaveImage(path))
					return false;
				Map::camRotY += 0.3f;
				Map::camDist *= 0.92f;
				Draw();
				auto cameraImage = std::filesystem::path(path);
				cameraImage.replace_extension(".camera.png");
				if (!Map::SaveImage(cameraImage))
					return false;
				// 戦闘プレビューの前後で、読込済み敵マーカーを比較する。描画だけでMapの敵配置を変えていないことを確認する。
				std::array<int, BLOCK_NUM_Y * BLOCK_NUM_Z * BLOCK_NUM_X> markers{};
				std::memcpy(markers.data(), Map::EnemyMap, sizeof(Map::EnemyMap));
				if (!waveManager.BeginBattle())
					return false;
				build.SetPreparing(false);
				Draw();
				if (std::memcmp(markers.data(), Map::EnemyMap, sizeof(Map::EnemyMap)) != 0)
					return false;
				auto battleImage = std::filesystem::path(path);
				battleImage.replace_extension(".battle.png");
				return Map::SaveImage(battleImage);
			}
		}
	return false;
}

void PlayerEditor::UpdateEnemyDataEditor()
{
    if (enemyNameInput != -1)
    {
        GetKeyInputString(enemyNameBuffer, enemyNameInput);
        if (Input::IsKeyTrigger(KEY_INPUT_RETURN) || Input::IsKeyTrigger(KEY_INPUT_ESCAPE))
        {
            if (Input::IsKeyTrigger(KEY_INPUT_RETURN) && enemyDataRow >= 0 && enemyDataRow < static_cast<int>(waveData.enemies.size()))
                waveData.enemies[enemyDataRow].name = enemyNameBuffer;
            DeleteKeyInput(enemyNameInput);
            enemyNameInput = -1;
            SetActiveKeyInput(-1);
        }
        return;
    }
    if (Input::IsKeyTrigger(KEY_INPUT_ESCAPE) || Input::IsKeyTrigger(KEY_INPUT_F2)) { enemyDataEditorOpen = false; return; }
    if (Input::IsKeyTrigger(KEY_INPUT_TAB)) { enemyDataTable = (enemyDataTable + 1) % 4; enemyDataRow = enemyDataField = 0; }

    const int mx = Input::GetMouseX(), my = Input::GetMouseY();
    const bool click = Input::IsMouseTrigger(MOUSE_INPUT_LEFT);
    if (enemyDataTable == 2 && click && my >= 58 && my < 98)
    {
        int maxWave = 1;
        for (const auto& phase : waveData.phases) maxWave = (std::max)(maxWave, phase.wave);
        for (const auto& spawn : waveData.spawns) maxWave = (std::max)(maxWave, spawn.wave);
        if (mx >= 920 && mx < 965) { enemySpawnWaveFilter = (std::max)(1, enemySpawnWaveFilter - 1); enemyDataRow = 0; }
        if (mx >= 1040 && mx < 1085) { enemySpawnWaveFilter = (std::min)(maxWave, enemySpawnWaveFilter + 1); enemyDataRow = 0; }
    }

    std::vector<int> spawnRows;
    if (enemyDataTable == 2)
        for (int i = 0; i < static_cast<int>(waveData.spawns.size()); ++i)
            if (waveData.spawns[i].wave == enemySpawnWaveFilter) spawnRows.push_back(i);
    int rows = enemyDataTable == 0 ? static_cast<int>(waveData.enemies.size()) :
               enemyDataTable == 1 ? static_cast<int>(waveData.phases.size()) :
               enemyDataTable == 2 ? static_cast<int>(spawnRows.size()) : 1;
    if (rows == 0) enemyDataRow = 0;
    else enemyDataRow = (std::min)(enemyDataRow, rows - 1);
    const int fields = enemyDataTable == 0 ? 8 : enemyDataTable == 1 ? 3 : enemyDataTable == 2 ? 8 : 1;
    bool add = Input::IsKeyTrigger(KEY_INPUT_N), remove = Input::IsKeyTrigger(KEY_INPUT_DELETE), save = Input::IsKeyTrigger(KEY_INPUT_F5);
    bool place = false;
    int change = Input::IsKeyTrigger(KEY_INPUT_K) ? 1 : Input::IsKeyTrigger(KEY_INPUT_J) ? -1 : 0;
    bool editName = Input::IsKeyTrigger(KEY_INPUT_RETURN) && enemyDataTable == 0 && enemyDataField == 7;
    bool toggleAuto = Input::IsKeyTrigger(KEY_INPUT_RETURN) && enemyDataTable == 1 && enemyDataField == 2;
    if (click)
    {
        if (my >= 178 && my < 603 && mx >= 106 && mx < 1174 && rows > 0)
        {
            const int first = (std::max)(0, enemyDataRow - 10);
            const int clickedRow = first + (my - 178) / 25;
            if (clickedRow < rows) { enemyDataRow = clickedRow; enemyDataField = enemyDataTable == 3 ? 0 : (std::min)(fields - 1, (mx - 110) / (enemyDataTable == 0 ? 120 : enemyDataTable == 1 ? 330 : enemyDataTable == 2 ? 130 : 148)); editName = enemyDataTable == 0 && enemyDataField == 7; toggleAuto = enemyDataTable == 1 && enemyDataField == 2; }
        }
        if (my >= 610 && my < 640)
        {
            if (mx >= 110 && mx < 220) add = true;
            else if (mx >= 230 && mx < 340) remove = true;
            else if (mx >= 560 && mx < 700 && enemyDataTable == 2 && rows > 0) place = true;
            else if (mx >= 730 && mx < 810) change = -1;
            else if (mx >= 820 && mx < 900) change = 1;
            else if (mx >= 930 && mx < 1035) save = true;
        }
    }
    const int selectedSpawnIndex = enemyDataTable == 2 && enemyDataRow >= 0 && enemyDataRow < static_cast<int>(spawnRows.size()) ? spawnRows[enemyDataRow] : -1;
    if (place && selectedSpawnIndex >= 0)
    {
        enemySpawnPlacementMode = true;
        enemySpawnPlacementIndex = selectedSpawnIndex;
        enemyDataEditorOpen = false;
        cursorX = waveData.spawns[selectedSpawnIndex].x;
        cursorZ = waveData.spawns[selectedSpawnIndex].z;
        enemyDataEditorMessage = "\u30de\u30c3\u30d7\u3067\u6575\u4f4d\u7f6e\u3092\u6307\u5b9a\u3002\u660e\u308b\u3044\u6575\u304c\u9078\u629e\u4e2d";
        return;
    }
    if (rows > 0 && Input::IsKeyTrigger(KEY_INPUT_UP)) enemyDataRow = (enemyDataRow + rows - 1) % rows;
    if (rows > 0 && Input::IsKeyTrigger(KEY_INPUT_DOWN)) enemyDataRow = (enemyDataRow + 1) % rows;
    if (Input::IsKeyTrigger(KEY_INPUT_LEFT)) enemyDataField = (enemyDataField + fields - 1) % fields;
    if (Input::IsKeyTrigger(KEY_INPUT_RIGHT)) enemyDataField = (enemyDataField + 1) % fields;
    if (add)
    {
        if (enemyDataTable == 0) { EnemyDefinition v; v.id = waveData.enemies.empty() ? 0 : waveData.enemies.back().id + 1; v.name = "\u65b0\u3057\u3044\u6575"; waveData.enemies.push_back(v); rows = static_cast<int>(waveData.enemies.size()); }
        else if (enemyDataTable == 1) { PhaseDefinition v; v.wave = waveData.phases.empty() ? 1 : waveData.phases.back().wave + 1; waveData.phases.push_back(v); rows = static_cast<int>(waveData.phases.size()); }
        else if (enemyDataTable == 2) { EnemySpawn v; v.wave = enemySpawnWaveFilter; v.enemyId = waveData.enemies.empty() ? 0 : waveData.enemies.front().id; waveData.spawns.push_back(v); spawnRows.push_back(static_cast<int>(waveData.spawns.size()) - 1); rows = static_cast<int>(spawnRows.size()); }
        enemyDataRow = rows - 1;
    }
    if (remove && enemyDataTable != 3 && ((enemyDataTable == 2 && rows > 0) || rows > 1))
    {
        if (enemyDataTable == 0) waveData.enemies.erase(waveData.enemies.begin() + enemyDataRow);
        else if (enemyDataTable == 1) waveData.phases.erase(waveData.phases.begin() + enemyDataRow);
        else waveData.spawns.erase(waveData.spawns.begin() + selectedSpawnIndex);
        rows = enemyDataTable == 0 ? static_cast<int>(waveData.enemies.size()) : enemyDataTable == 1 ? static_cast<int>(waveData.phases.size()) : rows - 1;
        enemyDataRow = rows == 0 ? 0 : (std::min)(enemyDataRow, rows - 1);
    }
    if (rows > 0 && toggleAuto) waveData.phases[enemyDataRow].autoStart = !waveData.phases[enemyDataRow].autoStart;
    else if (rows > 0 && editName)
    {
        strcpy_s(enemyNameBuffer, sizeof(enemyNameBuffer), waveData.enemies[enemyDataRow].name.c_str());
        enemyNameInput = MakeKeyInput(static_cast<int>(sizeof(enemyNameBuffer)) - 1, FALSE, FALSE, FALSE);
        if (enemyNameInput != -1) { SetKeyInputString(enemyNameBuffer, enemyNameInput); SetActiveKeyInput(enemyNameInput); }
    }
    else if (rows > 0 && (enemyDataTable != 0 || enemyDataField != 7) && change != 0)
    {
        const int d = change;
        if (enemyDataTable == 0)
        {
            auto& v = waveData.enemies[enemyDataRow];
            switch (enemyDataField) { case 0: v.id = (std::max)(0, v.id + d); break; case 1: v.modelId = (std::max)(0, (std::min)(MODEL_MAX - 1, v.modelId + d)); break; case 2: v.hp = (std::max)(1, v.hp + d * 10); break; case 3: v.damage = (std::max)(0, v.damage + d); break; case 4: v.speed = (std::max)(0.0f, v.speed + d * 10.0f); break; case 5: v.reward = (std::max)(0, v.reward + d); break; case 6: v.size = (std::max)(0.1f, (std::min)(5.0f, v.size + d * 0.1f)); break; }
        }
        else if (enemyDataTable == 1)
        {
            auto& v = waveData.phases[enemyDataRow];
            if (enemyDataField == 0) v.wave = (std::max)(1, v.wave + d);
            if (enemyDataField == 1) v.prepareSeconds = (std::max)(0, (std::min)(3600, v.prepareSeconds + d * 10));
            if (enemyDataField == 2) v.autoStart = !v.autoStart;
        }
        else if (enemyDataTable == 2 && selectedSpawnIndex >= 0)
        {
            auto& v = waveData.spawns[selectedSpawnIndex];
            switch (enemyDataField) { case 0: v.wave = (std::max)(1, v.wave + d); break; case 1: v.enemyId = (std::max)(0, v.enemyId + d); break; case 2: v.layer = (std::max)(0, (std::min)(7, v.layer + d)); break; case 3: v.x = (std::max)(0, (std::min)(19, v.x + d)); break; case 4: v.z = (std::max)(0, (std::min)(19, v.z + d)); break; case 5: v.count = (std::max)(1, (std::min)(1000, v.count + d)); break; case 6: v.interval = (std::max)(0.25f, v.interval + d * 0.25f); break; case 7: v.startDelay = (std::max)(0.0f, (std::min)(3600.0f, v.startDelay + d * 0.25f)); break; }
        }
        else if (enemyDataTable == 3)
        {
            playerMaxHp = (std::max)(1, (std::min)(1000000, playerMaxHp + d * 100));
            player.SetMaxHp(playerMaxHp);
        }
    }
    if (save)
    {
        std::string error;
        if (waveData.Save(waveDataDirectory, error))
        {
            waveManager.Initialize(waveData);
            std::ofstream settings(waveDataDirectory / "player_settings.csv", std::ios::trunc);
            if (settings)
            {
                settings << "max_hp\n" << playerMaxHp << "\n";
                enemyDataEditorMessage = "CSV\u3068\u30d7\u30ec\u30a4\u30e4\u30fcHP\u3092\u4fdd\u5b58\u3057\u307e\u3057\u305f";
            }
            else enemyDataEditorMessage = "\u30d7\u30ec\u30a4\u30e4\u30fc\u8a2d\u5b9a\u3092\u4fdd\u5b58\u3067\u304d\u307e\u305b\u3093";
        }
        else enemyDataEditorMessage = error;
    }
}

void PlayerEditor::DrawEnemyDataEditor() const
{
    const int bg = GetColor(18, 24, 32), row = GetColor(35, 45, 57), sel = GetColor(74, 91, 111), accent = GetColor(255, 216, 92), fg = GetColor(238, 242, 246), muted = GetColor(165, 176, 190);
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255); DrawBox(80, 42, 1200, 678, bg, TRUE); SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0); DrawBox(80, 42, 1200, 678, accent, FALSE);
    SetFontSize(24); DrawFormatString(110, 62, accent, "\u958b\u767a\u7528CSV\u7de8\u96c6  |  %s", enemyDataTable == 0 ? "\u6575\u7a2e\u985e" : enemyDataTable == 1 ? "\u30a6\u30a7\u30fc\u30d6" : enemyDataTable == 2 ? "\u6575\u914d\u7f6e" : "\u30d7\u30ec\u30a4\u30e4\u30fc");
    if (enemyDataTable == 2)
    {
        SetFontSize(18);
        DrawString(780, 68, "\u8868\u793a\u30a6\u30a7\u30fc\u30d6", muted);
        DrawBox(920, 60, 965, 94, row, TRUE); DrawBox(920, 60, 965, 94, accent, FALSE); DrawString(936, 66, "-", fg);
        DrawFormatString(980, 67, accent, "%d", enemySpawnWaveFilter);
        DrawBox(1040, 60, 1085, 94, row, TRUE); DrawBox(1040, 60, 1085, 94, accent, FALSE); DrawString(1056, 66, "+", fg);
    }
    SetFontSize(16); DrawString(110, 104, enemyDataTable == 3 ? "\u884c\u30fb\u9805\u76ee\u3092\u30af\u30ea\u30c3\u30af  |  Tab: \u8868\u3092\u5207\u66ff  |  J/K\u30fb\u00b1: HP\u3092\u0031\u0030\u0030\u305a\u3064\u5909\u66f4" : "\u884c\u30fb\u9805\u76ee\u3092\u30af\u30ea\u30c3\u30af  |  Tab: \u8868\u3092\u5207\u66ff  |  J/K\u30fb\u00b1: \u5024\u3092\u5909\u66f4", muted);
    DrawString(110, 128, "N: \u8ffd\u52a0  Delete: \u524a\u9664  Enter: \u540d\u524d\u7de8\u96c6  F5: CSV\u4fdd\u5b58  Esc: \u9589\u3058\u308b", muted);
    const char* enemyHeaders[] = {"\u6575ID", "\u30e2\u30c7\u30eb", "HP", "\u653b\u6483\u529b", "\u901f\u5ea6", "\u5831\u916c", "\u500d\u7387", "\u540d\u524d"};
    const char* phaseHeaders[] = {"\u30a6\u30a7\u30fc\u30d6", "\u6e96\u5099\u79d2", "\u81ea\u52d5\u958b\u59cb"};
    const char* spawnHeaders[] = {"\u30a6\u30a7\u30fc\u30d6", "\u6575ID", "\u968e\u5c64", "X", "Z", "\u51fa\u73fe\u6570", "\u9593\u9694\u79d2", "\u958b\u59cb\u9045\u5ef6\u79d2"};
    const char* playerHeaders[] = {"\u6700\u5927HP"};
    std::vector<int> spawnRows;
    if (enemyDataTable == 2)
        for (int i = 0; i < static_cast<int>(waveData.spawns.size()); ++i)
            if (waveData.spawns[i].wave == enemySpawnWaveFilter) spawnRows.push_back(i);
    const int count = enemyDataTable == 0 ? (int)waveData.enemies.size() : enemyDataTable == 1 ? (int)waveData.phases.size() : enemyDataTable == 2 ? (int)spawnRows.size() : 1;
    const int fields = enemyDataTable == 0 ? 8 : enemyDataTable == 1 ? 3 : enemyDataTable == 2 ? 8 : 1;
    const char** headers = enemyDataTable == 0 ? enemyHeaders : enemyDataTable == 1 ? phaseHeaders : enemyDataTable == 2 ? spawnHeaders : playerHeaders;
    int headerX = 118;
    for (int f = 0; f < fields; ++f) { DrawString(headerX, 154, headers[f], accent); headerX += enemyDataTable == 0 ? 120 : fields == 3 ? 330 : enemyDataTable == 2 ? 130 : 148; }
    const int first = (std::max)(0, enemyDataRow - 10);
    for (int i = first; i < (std::min)(count, first + 17); ++i)
    {
        const int dataIndex = enemyDataTable == 2 ? spawnRows[i] : i;
        const int y = 178 + (i - first) * 25; DrawBox(106, y - 2, 1174, y + 22, i == enemyDataRow ? sel : row, TRUE); int x = 118;
        for (int f = 0; f < fields; ++f)
        {
            const int color = i == enemyDataRow && f == enemyDataField ? accent : fg;
            if (f > 0) DrawFormatString(x - 8, y + 2, muted, "|");
            if (enemyDataTable == 0)
            {
                const auto& v = waveData.enemies[i];
                if (f == 0) DrawFormatString(x, y + 2, color, "%d", v.id);
                if (f == 1) DrawFormatString(x, y + 2, color, "%d", v.modelId);
                if (f == 2) DrawFormatString(x, y + 2, color, "%d", v.hp);
                if (f == 3) DrawFormatString(x, y + 2, color, "%d", v.damage);
                if (f == 4) DrawFormatString(x, y + 2, color, "%.1f", v.speed);
                if (f == 5) DrawFormatString(x, y + 2, color, "%d", v.reward);
                if (f == 6) DrawFormatString(x, y + 2, color, "%.1f", v.size);
                if (f == 7) { if (enemyNameInput != -1 && i == enemyDataRow) DrawKeyInputString(x, y + 2, enemyNameInput, TRUE); else DrawFormatString(x, y + 2, color, "%s", v.name.c_str()); }
            }
            else if (enemyDataTable == 1)
            {
                const auto& v = waveData.phases[i];
                if (f == 0) DrawFormatString(x, y + 2, color, "%d", v.wave);
                if (f == 1) DrawFormatString(x, y + 2, color, "%d", v.prepareSeconds);
                if (f == 2) DrawFormatString(x, y + 2, color, "%s", v.autoStart ? "\u30aa\u30f3" : "\u30aa\u30d5");
            }
            else if (enemyDataTable == 2)
            {
                const auto& v = waveData.spawns[dataIndex];
                if (f == 0) DrawFormatString(x, y + 2, color, "%d", v.wave);
                if (f == 1) DrawFormatString(x, y + 2, color, "%d", v.enemyId);
                if (f == 2) DrawFormatString(x, y + 2, color, "%d", v.layer);
                if (f == 3) DrawFormatString(x, y + 2, color, "%d", v.x);
                if (f == 4) DrawFormatString(x, y + 2, color, "%d", v.z);
                if (f == 5) DrawFormatString(x, y + 2, color, "%d", v.count);
                if (f == 6) DrawFormatString(x, y + 2, color, "%.2f", v.interval);
                if (f == 7) DrawFormatString(x, y + 2, color, "%.2f", v.startDelay);
            }
            else if (f == 0) DrawFormatString(x, y + 2, color, "%d", playerMaxHp);
            x += enemyDataTable == 0 ? 120 : fields == 3 ? 330 : enemyDataTable == 2 ? 130 : 330;
        }
        if (enemyDataTable != 2 && enemyDataTable != 3) DrawFormatString(1090, y + 2, muted, "#%d", dataIndex);
    }
    if (enemyDataTable == 2 && count == 0) DrawString(118, 188, "\u3053\u306e\u30a6\u30a7\u30fc\u30d6\u306b\u306f\u6575\u914d\u7f6e\u304c\u3042\u308a\u307e\u305b\u3093", muted);
    if (enemyDataTable != 3) { DrawBox(110, 610, 220, 638, row, TRUE); DrawBox(110, 610, 220, 638, accent, FALSE); DrawString(135, 616, "\u8ffd\u52a0", fg);
    DrawBox(230, 610, 340, 638, row, TRUE); DrawBox(230, 610, 340, 638, accent, FALSE); DrawString(252, 616, "\u524a\u9664", fg); }
    if (enemyDataTable == 2) { DrawBox(560, 610, 700, 638, row, TRUE); DrawBox(560, 610, 700, 638, accent, FALSE); DrawString(574, 616, "\u30de\u30c3\u30d7\u306b\u914d\u7f6e", fg); }
    DrawBox(730, 610, 810, 638, row, TRUE); DrawBox(730, 610, 810, 638, accent, FALSE); DrawString(762, 616, "-", fg);
    DrawBox(820, 610, 900, 638, row, TRUE); DrawBox(820, 610, 900, 638, accent, FALSE); DrawString(852, 616, "+", fg);
    DrawBox(930, 610, 1035, 638, row, TRUE); DrawBox(930, 610, 1035, 638, accent, FALSE); DrawString(958, 616, "\u4fdd\u5b58", fg);
    DrawFormatString(110, 650, enemyDataEditorMessage.empty() ? muted : accent, "%s", enemyDataEditorMessage.empty() ? "\u884c\u3092\u9078\u3093\u3067\u7de8\u96c6\u3002\u5909\u66f4\u5f8c\u306fF5\u3067CSV\u4fdd\u5b58" : enemyDataEditorMessage.c_str()); SetFontSize(20);
}

void PlayerEditor::UpdateBattleLockOn(Player& battlePlayer)
{
	if (waveManager.Phase() != WavePhase::Battle)
		return;

	if (!wavePlayback.Active())
		wavePlayback.Start(
			waveData, waveManager.Wave(), Map::currentLayer,
			build.BaseX(), build.BaseY(), build);

	battlePlayer.UpdateLockOn(wavePlayback.GetEnemyManager());
}