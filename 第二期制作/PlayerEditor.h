<<<<<<< HEAD
#pragma once
#include "Build.h"
#include "Map.h"
#include "ObjectDraw.h"
#include "ArenaDraw.h"
#include "WavePlayback.h"
#include "Player.h"


// プレイヤー画面。準備中は購入・設置、戦闘中は元のPlayerによる操作へ切り替える。
// 入力と表示はこのクラス、通貨や配置の判定はBuild、フェーズ進行はWaveManagerが担当する。
class PlayerEditor
{
public:
	// 設置物・ウェーブ・マップを読み、固定物・拠点・敵出現点・プレイヤー位置を設置禁止にする。
	bool Initialize(const std::string& catalog, const std::string& mapName, std::string& error, bool placementOnly = false);
	void Update(float seconds, bool updateInput = true);
	void SetExternalBattle(bool value) { externalBattle = value; }
	bool TakeBattleRequest() { const bool requested = battleRequested; battleRequested = false; return requested; }
	void UpdateBattle(float seconds, Player& battlePlayer);
	void InitializeBattlePlayer(Player& battlePlayer) const;
	void RespawnBattlePlayer(Player& battlePlayer) const;
	void DrawBattleObjects() const;
	void SyncPlacedWallsToGameMap() const;
	bool BattleFinished() const { return waveManager.Phase() != WavePhase::Battle; }
	bool BattleGameOver() const { return waveManager.Phase() == WavePhase::GameOver; }
	int WaveNumber() const { return waveManager.Wave(); }
	int RemainingEnemies() const { return wavePlayback.RemainingEnemies(); }
	int TotalEnemies() const { return wavePlayback.TotalEnemies(); }
	int BaseHP() const { return build.BaseHP(); }
	int BaseMaxHP() const { return build.BaseMaxHP(); }
	bool ExitRequested() const { return exitRequested; }
	bool DeveloperEditorActive() const { return enemyDataEditorOpen || enemySpawnPlacementMode; }
	void Draw();
	// --smoke専用の動作確認。購入・通貨不足・マス選択・描画を検証し、画像を保存する。
	bool CaptureSmokeTest(const std::string& path);

private:
	void SyncSelection();
	void UpdateCamera();
	float MinimumCameraDistance() const;
	void PickCell(int mx, int my);
	void MoveCursor(float seconds);
	// 固定物の判定に、現在のプレイヤー位置への重複禁止を加える。
	BuildResult CheckPlacement(int x, int z) const;
	BuildResult Place();
	void ShowResult(BuildResult result);
	void DrawOverlay() const;
	void UpdateEnemyDataEditor();
	void DrawEnemyDataEditor() const;
	void DrawEnemySpawnPlacementPreview() const;
	void DrawTurrets() const;
	void DrawPlacedWallHPBars() const;
	bool PadPressed(int button) const;
	bool PadTrigger(int button) const;
	// 床・装飾・拠点などが購入操作で書き換わっていないか、テスト用のハッシュ値で確認する。
	unsigned long long TerrainFingerprint() const;
	bool OnWorkspace(int x, int y) const;
	// 画面側で通貨を直接増減せず、このメンバーの判定と購入処理を通す。
	Build build{BLOCK_NUM_X, BLOCK_NUM_Z, 300};
	ObjectDraw objectDraw;
	ArenaDraw arenaDraw;
	Player player;
	int respawnX = -1;
	int respawnZ = -1;
	float respawnTimer = 0.0f;
	static constexpr float PlayerRespawnDelay = 5.0f;
	WaveData waveData;
	WaveManager waveManager;
	WavePlayback wavePlayback;
	std::string currentMapName;
	bool placementOnly = false;
	bool externalBattle = false;
	bool battleRequested = false;
=======
#pragma once
#include "Build.h"
#include "Map.h"
#include "ObjectDraw.h"
#include "ArenaDraw.h"
#include "WavePlayback.h"
#include "Player.h"


// プレイヤー画面。準備中は購入・設置、戦闘中は元のPlayerによる操作へ切り替える。
// 入力と表示はこのクラス、通貨や配置の判定はBuild、フェーズ進行はWaveManagerが担当する。
class PlayerEditor
{
public:
	// 設置物・ウェーブ・マップを読み、固定物・拠点・敵出現点・プレイヤー位置を設置禁止にする。
	bool Initialize(const std::string& catalog, const std::string& mapName, std::string& error, bool placementOnly = false);
	void Update(float seconds, bool updateInput = true);
	void SetExternalBattle(bool value) { externalBattle = value; }
	bool TakeBattleRequest() { const bool requested = battleRequested; battleRequested = false; return requested; }
	int UpdateBattle(float seconds, Player& battlePlayer);
	void InitializeBattlePlayer(Player& battlePlayer) const;
	void RespawnBattlePlayer(Player& battlePlayer) const;
	void DrawBattleObjects() const;
	void DrawEnemyCollisionDebug() const {
		wavePlayback.GetEnemyManager().DrawCollisionDebug(Map::currentLayer);
	}
	bool BattleFinished() const { return waveManager.Phase() != WavePhase::Battle; }
	bool BattleGameOver() const { return waveManager.Phase() == WavePhase::GameOver; }
	int WaveNumber() const { return waveManager.Wave(); }
	int RemainingEnemies() const { return wavePlayback.RemainingEnemies(); }
	int TotalEnemies() const { return wavePlayback.TotalEnemies(); }
	int BaseHP() const { return build.BaseHP(); }
	int BaseMaxHP() const { return build.BaseMaxHP(); }
	bool ExitRequested() const { return exitRequested; }
	bool DeveloperEditorActive() const { return enemyDataEditorOpen || enemySpawnPlacementMode; }
	void Draw();
	// --smoke専用の動作確認。購入・通貨不足・マス選択・描画を検証し、画像を保存する。
	bool CaptureSmokeTest(const std::string& path);

	void UpdateBattleLockOn(Player& battlePlayer);

private:
	void SyncSelection();
	void UpdateCamera();
	float MinimumCameraDistance() const;
	void PickCell(int mx, int my);
	void MoveCursor(float seconds);
	// 固定物の判定に、現在のプレイヤー位置への重複禁止を加える。
	BuildResult CheckPlacement(int x, int z) const;
	BuildResult Place();
	void ShowResult(BuildResult result);
	void DrawOverlay() const;
	void UpdateEnemyDataEditor();
	void DrawEnemyDataEditor() const;
	void DrawEnemySpawnPlacementPreview() const;
	void DrawTurrets() const;
	bool PadPressed(int button) const;
	bool PadTrigger(int button) const;
	// 床・装飾・拠点などが購入操作で書き換わっていないか、テスト用のハッシュ値で確認する。
	unsigned long long TerrainFingerprint() const;
	bool OnWorkspace(int x, int y) const;
	// 画面側で通貨を直接増減せず、このメンバーの判定と購入処理を通す。
	Build build{BLOCK_NUM_X, BLOCK_NUM_Z, 300};
	ObjectDraw objectDraw;
	ArenaDraw arenaDraw;
	Player player;
	int respawnX = -1;
	int respawnZ = -1;
	float respawnTimer = 0.0f;
	static constexpr float PlayerRespawnDelay = 5.0f;
	WaveData waveData;
	WaveManager waveManager;
	WavePlayback wavePlayback;
	std::string currentMapName;
	bool placementOnly = false;
	bool externalBattle = false;
	bool battleRequested = false;
>>>>>>> develop
	bool exitRequested = false;
	bool enemyDataEditorOpen = false;
	bool enemySpawnPlacementMode = false;
	int enemySpawnPlacementIndex = -1;
	int enemyDataTable = 0;
	int enemyDataRow = 0;
	int enemyDataField = 0;
	int enemySpawnWaveFilter = 1;
	std::filesystem::path waveDataDirectory;
	int enemyNameInput = -1;
	char enemyNameBuffer[128] = {};
	std::string enemyDataEditorMessage;
	// 失敗結果から作った日本語の警告。warningTimeが正の間だけHUDに表示する。
	std::string warningText;
	float warningTime = 0;
	// キー／スティックを押し続けたときの移動間隔。値は秒単位。
	float repeatTime = 0;
	// 前回の入力方向。方向の切替と同じ方向の押し続けを区別する。
	int lastDX = 0;
	int lastDZ = 0;
	// 選択中マスのX/Z。マウスが範囲外などで未選択なら両方-1にする。
	int cursorX = -1;
	int cursorZ = -1;
	// 前フレームの画面座標。カメラのドラッグ量と、マウスを動かしたかの判定に使う。
	int previousMouseX = 0;
	int previousMouseY = 0;
	// 初期地形のテスト用ハッシュ。壁の購入とタレットの占有登録は比較対象に含めない。
	unsigned long long mapHash = 0;
	// 画面UIの領域。ボタンやHP表示の上をクリックしてもマップへ設置しないために使う。
	static constexpr int LeftPanel = 220;
	static constexpr int RightPanel = SCREEN_W - 300;
	static constexpr int TopBar = 56;
	static constexpr int ToolbarTop = 594;
	static constexpr int SlotLeft = 240;
	static constexpr int SlotWidth = 138;
};
