#pragma once
#include <string>
#include <vector>

// 設置物の種類。地形を作れる種類は用意しない。
enum class PlaceableKind
{
	Wall,
	Turret
};

// 設置物1種類の設定。editor_placeables.csvの1行に対応する。
struct Definition
{
	// CSV内で種類を識別する番号。購入済み記録のdefinitionIdと対応する。
	int id;
	std::string name;
	// 設置1個につき支払う通貨。所持通貨と同額でも購入できる。
	int cost;
	// 購入直後の耐久値。敵から設置物への攻撃処理には、まだ接続していない。
	int hp;
	// タレットなどの攻撃設定として保持する値。現在の試作は射撃を行わない。
	int damage;
	PlaceableKind kind = PlaceableKind::Wall;
	// Registered model ID referenced by the wall or turret definition.
	int modelId = -1;
};

// 購入して置いた設置物の記録。yは高さではなく、マップのZ方向のマス番号。
struct PlacedObject
{
	int definitionId;
	int x;
	int y;
	// 設置時に定義からコピーした残り耐久値。種類の元設定とは別に持つ。
	int hp;
	// 向きは0～3。設置時に入力値を正規化して記録する。
	int rotation = 0;
};

// 設置・回復の判定結果。画面側で対応する警告文へ変換する。
// 元Scene.hのリザルト画面クラスResultと名前が衝突しないよう、設置の結果を区別する。
enum class BuildResult
{
	Success,
	NotPreparing,
	Outside,
	// 固定物・拠点・出現点などで予約された場所。購入済み設置物の重複はOccupiedで区別する。
	Blocked,
	Occupied,
	NoMoney,
	NoDefinition,
	// 回復を購入しようとしても拠点が満タンの場合。通貨は支払わない。
	BaseFull,
	GameOver
};

// 設置の可否、所持通貨、購入済み設置物、拠点HPを管理する。
// DxLibや描画に依存しないため、判定だけを単体テストできる。
class Build
{
public:
	Build(int width = 20, int height = 14, int money = 300);
	// CSVを検証してから設定を更新する。読込に失敗した場合は現在の設定を残す。
	bool LoadDefinitions(const std::string& path, std::string& error);
	void Select(int direction);
	// 通貨や設置済みデータを変更せず、置けるかだけを調べる。x/yはマス番号。
	BuildResult CheckPlacement(int x, int y) const;
	// 置ける場合だけ記録を追加して通貨を支払う。失敗時は通貨を減らさない。
	BuildResult Place(int x, int y, int rotation = 0);
	BuildResult HealBase();
	bool AddReward(int amount);
	void DamageBase(int damage);
	void SetPreparing(bool preparing);
	bool SetBlocked(int x, int y, bool blocked);
	// マップのSTART位置を拠点として登録する。設置を始める前にだけ呼ぶ。
	bool ConfigureBaseCell(int x, int y);
	const Definition* Selected() const;
	const Definition* FindDefinition(int id) const;
	// 参照で渡すため内容のコピーは作らない。記録を変更する場合はこのクラスの処理を通す。
	const std::vector<PlacedObject>& Objects() const
	{
		return placedObjects;
	}
	const std::vector<Definition>& Definitions() const
	{
		return objectTypes;
	}
	int Width() const
	{
		return mapWidth;
	}
	int Height() const
	{
		return mapHeight;
	}
	int Money() const
	{
		return coins;
	}
	int BaseHP() const
	{
		return baseHealth;
	}
	int BaseMaxHP() const
	{
		return 1000;
	}
	int HealCost() const
	{
		return 50;
	}
	int BaseX() const
	{
		return baseCellX;
	}
	int BaseY() const
	{
		return baseCellZ;
	}
	bool Preparing() const
	{
		return isPreparing;
	}
	bool Blocked(int x, int y) const;
	bool HasWallAt(int x, int y) const;
	bool HasObjectAt(int x, int y) const;
	bool DamageObjectAt(int x, int y, int damage);
	bool DamageWallAt(int x, int y, int damage);

private:
	bool Inside(int x, int y) const;
	int mapWidth;
	int mapHeight;
	int coins;
	int baseCellX;
	// 3DマップのZ方向の拠点マス。Buildの2D用APIではYとして受け渡す。
	int baseCellZ;
	int baseHealth = 1000;
	bool isPreparing = true;
	// 定義IDではなく、objectTypes内の位置。CSV再読込の成功時は先頭へ戻す。
	unsigned int selectedIndex = 0;
	std::vector<Definition> objectTypes;
	std::vector<PlacedObject> placedObjects;
	// 固定の壁・拠点・予約済みの出現点など、購入設置を禁止するマス。
	std::vector<bool> blockedCells;
};
