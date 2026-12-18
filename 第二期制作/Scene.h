//Scene.h
#pragma once
#include"UIManager.h"
#include"Option.h"
#include"Input.h"
#include"OptionMenuUI.h"
#include"Timer.h"
#include <functional>
#include <memory>
#include <vector>
class SceneManager;
class Player;

struct WaveBattleCallbacks
{
    std::function<void(Player&)> initializePlayer;
    std::function<void(Player&)> respawnPlayer;
    std::function<int(float, Player&)> update; // Hit stop in milliseconds.
    std::function<void()> drawObjects;
    std::function<std::vector<VECTOR>()> enemyPositions;
    std::function<std::vector<VECTOR>()> objectPositions;
    std::function<int()> money;
    std::function<void()> drawEnemyCollision;
    std::function<bool()> finished;
    std::function<bool()> gameOver;
    std::function<bool()> cleared;
    std::function<int()> waveNumber;
    std::function<int()> enemiesRemaining;
    std::function<int()> totalEnemies;
    std::function<int()> remainingEnemyHP;
    std::function<int()> totalEnemyHP;
    std::function<int()> baseHP;
    std::function<int()> baseMaxHP;
    std::function<void(SceneManager&)> returnToPreparation;
	std::function<void(Player&)> updateLockOn;
};

class Scene {
protected:
	SceneManager& manager;
	UIManager uiManager;
	bool first = true;
public:
	explicit Scene(SceneManager& manager)
		: manager(manager) {
	}

	virtual ~Scene() = default;
	virtual void Init() = 0;
	virtual void Update() = 0;
	virtual void Draw() = 0;
	//2026-07-10: UIをInitにそのまま書くと見ずらくなるのでここに書く
	virtual void UISet() = 0;
};
// タイトルシーン
class Title :public Scene {
	Config config;
	Option option;

	int img;
public:
	explicit Title(SceneManager& manager);
	void UISet() override;
	void Init() override;
	void Update() override;
	void Draw() override;

};
// マップ選択シーン
class Select :public Scene {
	//サムネハンドル
	int thumbnail_img = -1;
	// 2026-05-18: タイトル画面で遊ぶCSVマップを選べるようにするため追加。
	int selectedMapIndex;
	// 2026-06-15: タイトルから遊ぶ時、START/GOALが床の上にないマップを止める警告用。
	bool titleMapFloorWarning = false;
	// 2026-07-09: マップのスタートとゴールがつながっていなかったら警告を出す。
	bool showStartGoalWarning = false;
	//bool confirmSaveOnTitle;
	void ApplySelectedMap();
	//サムネをロードする関数
	void LoadSelectedThumbnail();
	void OpenWaveScene();

	void StartGame();
	void OpenEditor();
public:
	explicit Select(SceneManager& manager);
	~Select();
	void UISet() override;
	void Init() override;
	void Update() override;
	void Draw() override;

};

enum GamePauseMode {
	PauseMenu,
	OptionInGame
};

enum class GameLaunchMode {
	NormalPlay,
	EditorTestPlay
};

enum class GameResult {
	Win,
	Lose
};
// 迷路をプレイするシーン
class Game :public Scene {
	GameLaunchMode launchMode;
	std::shared_ptr<WaveBattleCallbacks> waveBattle;
	bool showEnemyCollision = false;
	int wavePreviousFrame = 0;
	float waveRespawnTimer = 0.0f;
	bool waveGameOver = false;
	bool waveGameClear = false;
	bool isPause;
	bool goTitle;
	bool confirmSaveOnTitle;
	bool restart;
	bool goOption;
	//別クラスで設定のやつ作成
	OptionMenuUI optionUI;
	bool showingOption = false;
	//ポーズ画面とオプション切替用
	GamePauseMode pauseMode = PauseMenu;
	UIManager option;

	Stopwatch timer;
	int elapsed;
public:
	Game(SceneManager& manager,
		GameLaunchMode launchMode = GameLaunchMode::NormalPlay);

	Game(SceneManager& manager,
		std::shared_ptr<WaveBattleCallbacks> waveBattle);
	void UISet() override;
	void Init() override;
	void Update() override;
	void Draw() override;
	void DrawOption();
	void BuildPauseUI();

	bool IsGoal();
};
// リザルトシーン
class Result :public Scene {
	GameLaunchMode launchMode;
	GameResult result;
	int clearTime = 0;
	int goalImg = 0;
	int totalTime = 0;

	int elapsed = 0;
	int minutes = 0;

	float goalScale = 0.0f;
	bool goalScaleBack = false;

	int countTimer = 0;
	const int countDuration = 60;

	void ScaleUpAnimation();
	void CountUp();
public:
	Result(
		SceneManager& manager,
		int time,
		GameLaunchMode launchMode = GameLaunchMode::NormalPlay,
		GameResult result = GameResult::Win
	);
	void UISet() override;
	void Init() override;
	void Update() override;
	void Draw() override;

	bool ScaleUpEnd() const { return goalScaleBack && goalScale == 1.0f; }
};
// マップ制作シーン
class Create : public Scene {
	// 2026-05-18: エディター画面からタイトルへ戻るボタンの押下状態を持つため追加。
	bool goTitle = false;
	// 2026-
	// : エディターで作った現在のマップを、そのままゲームシーンで遊ぶため追加。
	bool playCurrentMap = false;
	// 2026-06-15: START/GOALが床の上にない時、このマップで遊べないことを警告するため追加。
	bool playMapFloorWarning = false;
	// 2026-05-27: エディター変更後にタイトルへ戻る前、保存確認を出すため追加。
	bool confirmSaveOnTitle = false;
public:
	explicit Create(SceneManager& manager);
	void UISet() override;
	void Init()override;
	void Update() override;
	void Draw() override;
};
// 設定シーン
class OptionMenu : public Scene {
	//別クラスで設定のやつ作成
	OptionMenuUI optionUI;
public:
	explicit OptionMenu(SceneManager& manager);
	void UISet() override;
	void Init()override;
	void Update()override;
	void Draw()override;
};