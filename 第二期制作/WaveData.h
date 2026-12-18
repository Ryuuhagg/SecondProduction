#pragma once
#include <filesystem>
#include <string>
#include <vector>

// enemy_types.csvの1行。敵の種類と能力値を保持する。
struct EnemyDefinition
{
	int id = 0;
	std::string name = "Bee";
	int modelId = 8;
	int hp = 100;
	int damage = 10;
	float speed = 160;
	float size = 1.0f;
	// 敵1体を倒したときの通貨設定。ウェーブ合計では出現数を掛ける。
	int reward = 20;
};

// wave_settings.csvの1行。準備時間は秒単位で、自動開始がOFFなら時間では進めない。
struct PhaseDefinition
{
	// ゲーム上のウェーブ番号。配列添字ではなく1以上のIDで、読込時にこの順で並べ替える。
	int wave = 1;
	int prepareSeconds = 180;
	// trueなら準備秒数の終了で自動開始。falseなら準備完了入力を待ち続ける。
	bool autoStart = false;
};

// enemy_spawns.csvの1行。1つの出現点に敵の種類・出現数・間隔を指定する。
// intervalは秒単位の設定値として保存するだけで、時間差で敵を生成する処理は未実装。
struct EnemySpawn
{
	int wave = 1;
	// EnemyDefinitionのidを参照する。存在しない番号はValidateで拒否する。
	int enemyId = 0;
	// 高さのワールド座標ではなく階層の番号。表示する地面の高さはlayer×BLOCK_SIZEで求める。
	int layer = 0;
	int x = 4;
	int z = 4;
	// この出現点から出す敵の数。プレビューはモデル1個とxN表示で数を示す。
	int count = 1;
	float interval = 1.0f;
	float startDelay = 0; // Seconds after the wave begins before this spawn row starts.
};

// 敵の種類・フェーズ・出現点の3つのCSVをまとめて読込／保存する。
// 敵IDやウェーブ番号の参照が一致しているかも、保存前にまとめて検証する。
class WaveData
{
public:
	// 一時データへ読み込み、3ファイルすべてが正しい場合だけ現在の設定を置き換える。
	bool Load(const std::filesystem::path& directory, std::string& error);
	// 一時ファイルとバックアップを使って保存する。途中失敗時は元ファイルへの復元を試みる。
	bool Save(const std::filesystem::path& directory, std::string& error) const;
	bool Validate(std::string& error) const;
	const EnemyDefinition* FindEnemy(int id) const;
	int EnemyCount(int wave) const;
	// ウェーブ内の敵の報酬×出現数を合計する。今はF2による戦闘終了テストで使う。
	int Reward(int wave) const;
	std::vector<EnemyDefinition> enemies;
	std::vector<PhaseDefinition> phases;
	std::vector<EnemySpawn> spawns;

private:
	using Rows = std::vector<std::vector<std::string>>;
	static bool ReadRows(const std::filesystem::path& file, const std::string& header, size_t fields, Rows& rows,
	                     std::string& error);
	static bool Number(const std::string& field, int& value);
	static bool Number(const std::string& field, float& value);
};

enum class WavePhase
{
	Preparation,
	Battle,
	Completed,
	GameOver
};

// 準備→戦闘→次の準備を管理する。敵のAI・生成・全滅の判定は担当しない。
class WaveManager
{
public:
	// 渡されたWaveDataを参照して使う。管理中は参照元を破棄したり設定を入れ替えたりしない。
	void Initialize(const WaveData& settings);
	void Update(float seconds);
	bool BeginBattle();
	// 戦闘終了時に1回呼ぶ。次の設定がなければクリア状態に進める。
	bool FinishBattle();
	void EndGame()
	{
		phase = WavePhase::GameOver;
	}
	WavePhase Phase() const
	{
		return phase;
	}
	int Wave() const;
	float Remaining() const
	{
		return remainingTime;
	}
	bool Timed() const;

private:
	// 設定そのものは所有せず、PlayerEditorなどが保持するデータを参照する。
	const WaveData* waveData = nullptr;
	// phasesの現在位置。Wave()で返すゲーム上のウェーブ番号とは別。
	size_t phaseIndex = 0;
	// 自動開始の準備残り時間(秒)。手動開始の設定ではUpdateによって減らさない。
	float remainingTime = 0;
	WavePhase phase = WavePhase::Preparation;
};
