#include "Build.h"
#include <algorithm>
#include <charconv>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>

// 拠点を初期位置に予約する。マップのSTARTを使う場合は、設置前にConfigureBaseCellで更新する。
Build::Build(int width, int height, int money)
    : mapWidth(width), mapHeight(height), coins(money), baseCellX(width / 2), baseCellZ(height / 2)
{
	if (width <= 0 || height <= 0 || width > 1000 || height > 1000 || money < 0)
		throw std::invalid_argument("Invalid board or money");
	// 横幅×奥行きの禁止マスを1列の配列にする。アクセス時の添字は「奥行き×横幅＋横位置」。
	blockedCells.resize(static_cast<size_t>(width) * height, false);
	blockedCells[BaseY() * mapWidth + BaseX()] = true;
}

// CSVを一時配列へ読み、重複ID・価格・モデルの設定を確認してから差し替える。
bool Build::LoadDefinitions(const std::string& path, std::string& error)
{
	std::ifstream file(path);
	std::string line;
	std::vector<Definition> loaded;
	error.clear();
	if (!file || !std::getline(file, line))
	{
		error = "Cannot read placeables CSV: " + path;
		return false;
	}
	if (!line.empty() && line.back() == '\r')
		line.pop_back();
	// ヘッダーを見て列の形式を決める。旧形式はid,name,cost,hp,damage、新形式はkindとmodel_idを追加した7列。
	const bool typed = line == "id,name,cost,hp,damage,kind,model_id";
	if (!typed && line != "id,name,cost,hp,damage")
	{
		error = "Unexpected placeables CSV header";
		return false;
	}
	// ヘッダーを1行目として数える。入力ミスの警告にCSVの行番号を出すためのカウンター。
	int row = 1;
	while (std::getline(file, line))
	{
		++row;
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (line.empty())
			continue;
		// 旧5列のCSVと現在の7列のCSVを受け付ける。値に引用符やカンマを含める形式には対応しない。
		std::istringstream csv(line);
		std::vector<std::string> columns;
		std::string column;
		while (std::getline(csv, column, ','))
			columns.push_back(column);
		if (columns.size() != (typed ? 7u : 5u) || line.back() == ',')
		{
			error = "Unexpected CSV field count at row " + std::to_string(row);
			return false;
		}
		Definition entry{};
		entry.name = columns[1];
		// from_charsは変換結果の終端も返す。「50abc」など、数値の後ろに文字が残る値も拒否する。
		const auto parse = [](const std::string& field, int& value)
		{
			const auto result = std::from_chars(field.data(), field.data() + field.size(), value);
			return result.ec == std::errc{} && result.ptr == field.data() + field.size();
		};
		// 0列目=設置物ID、2列目=購入額、3列目=初期耐久値、4列目=攻撃力。
		// 未入力の名前・負の価格・重複IDを防ぎ、購入欄で同じIDを二重に扱わない。
		if (!parse(columns[0], entry.id) || !parse(columns[2], entry.cost) || !parse(columns[3], entry.hp) ||
		    !parse(columns[4], entry.damage) || entry.id < 0 || entry.cost < 0 || entry.hp <= 0 || entry.damage < 0 ||
		    entry.name.empty() || entry.name.find_first_of("\"\r\n") != std::string::npos ||
		    std::any_of(loaded.begin(), loaded.end(), [&](const Definition& other) { return other.id == entry.id; }))
		{
			error = "Invalid CSV row " + std::to_string(row);
			return false;
		}
		// 旧5列形式ではIDをそのままモデルIDとして使う。7列形式のmodel_idがあれば後で上書きする。
		entry.modelId = entry.id;
		if (typed)
		{
			if ((columns[5] != "WALL" && columns[5] != "TURRET") || !parse(columns[6], entry.modelId))
			{
				error = "Invalid kind or model_id at row " + std::to_string(row);
				return false;
			}
			// Walls and turrets both use registered models.
			entry.kind = columns[5] == "WALL" ? PlaceableKind::Wall : PlaceableKind::Turret;
			if (entry.modelId < 0)
			{
				error = "WALL and TURRET require a non-negative model_id";
				return false;
			}
		}
		loaded.push_back(entry);
	}
	if (file.bad() || loaded.empty())
	{
		error = "CSV is empty or could not be read";
		return false;
	}
	// 読込し直しても、すでに購入した設置物の定義は消せない。
	// 種類やモデルだけが入れ替わると描画と占有情報が食い違うため、その変更も拒否する。
	for (const auto& object : placedObjects)
	{
		const auto replacement = std::find_if(loaded.begin(), loaded.end(),
		                                      [&](const Definition& entry) { return entry.id == object.definitionId; });
		if (replacement == loaded.end())
		{
			error = "CSV removes a definition used by a placed object";
			return false;
		}
		const auto* previous = FindDefinition(object.definitionId);
		if (previous && (previous->kind != replacement->kind || previous->modelId != replacement->modelId))
		{
			error = "CSV changes the kind or model of a placed object";
			return false;
		}
	}
	// ここまで成功した場合だけ設定を確定する。途中のreturnでは古い設定と購入済み記録は残る。
	objectTypes = std::move(loaded);
	selectedIndex = 0;
	return true;
}

const Definition* Build::Selected() const
{
	// 定義が0件の状態では参照先がない。呼び出し側はnullptrを確認してから価格や種類を読む。
	return objectTypes.empty() ? nullptr : &objectTypes[selectedIndex];
}

const Definition* Build::FindDefinition(int id) const
{
	for (const auto& entry : objectTypes)
		if (entry.id == id)
			return &entry;
	return nullptr;
}

// 左右の選択を端で折り返す。directionの正負だけを使うため、キーとPADで共通に扱える。
void Build::Select(int direction)
{
	if (objectTypes.empty() || direction == 0)
		return;
	const auto count = static_cast<unsigned int>(objectTypes.size());
	if (direction > 0)
		selectedIndex = (selectedIndex + 1) % count;
	else
		selectedIndex = (selectedIndex + count - 1) % count;
}

bool Build::Inside(int x, int y) const
{
	return x >= 0 && y >= 0 && x < mapWidth && y < mapHeight;
}

bool Build::Blocked(int x, int y) const
{
	// 先に範囲外かを評価する。||の短絡評価により、範囲外の添字でblockedCellsを読まない。
	return !Inside(x, y) || blockedCells[y * mapWidth + x];
}

// 固定マップの占有を登録する。拠点や購入済みのマスを後から空き扱いに戻さない。
bool Build::SetBlocked(int x, int y, bool blocked)
{
	if (!Inside(x, y) || (x == BaseX() && y == BaseY()))
		return false;
	for (const auto& object : placedObjects)
		if (object.x == x && object.y == y)
			return false;
	blockedCells[y * mapWidth + x] = blocked;
	return true;
}

// 拠点位置の変更は設置開始前だけ許可する。旧位置の予約を外し、新しい位置を予約する。
bool Build::HasWallAt(int x, int y) const
{
	return std::any_of(placedObjects.begin(), placedObjects.end(), [&](const PlacedObject& placed)
	{
		const auto* definition = FindDefinition(placed.definitionId);
		return placed.x == x && placed.y == y && definition && definition->kind == PlaceableKind::Wall;
	});
}

bool Build::HasObjectAt(int x, int y) const
{
	return std::any_of(placedObjects.begin(), placedObjects.end(), [&](const PlacedObject& object)
	{
		return object.x == x && object.y == y;
	});
}

bool Build::DamageObjectAt(int x, int y, int damage)
{
	if (damage <= 0)
		return false;
	auto object = std::find_if(placedObjects.begin(), placedObjects.end(), [&](const PlacedObject& placed)
	{
		return placed.x == x && placed.y == y;
	});
	if (object == placedObjects.end())
		return false;
	object->hp = (std::max)(0, object->hp - damage);
	if (object->hp == 0)
		placedObjects.erase(object);
	return true;
}

bool Build::DamageWallAt(int x, int y, int damage)
{
	if (damage <= 0)
		return false;
	auto object = std::find_if(placedObjects.begin(), placedObjects.end(), [&](const PlacedObject& placed)
	{
		const auto* definition = FindDefinition(placed.definitionId);
		return placed.x == x && placed.y == y && definition && definition->kind == PlaceableKind::Wall;
	});
	if (object == placedObjects.end())
		return false;
	object->hp = (std::max)(0, object->hp - damage);
	if (object->hp == 0)
		placedObjects.erase(object);
	return true;
}

bool Build::ConfigureBaseCell(int x, int y)
{
	if (!Inside(x, y) || !placedObjects.empty())
		return false;
	blockedCells[baseCellZ * mapWidth + baseCellX] = false;
	baseCellX = x;
	baseCellZ = y;
	blockedCells[baseCellZ * mapWidth + baseCellX] = true;
	return true;
}

// 準備中か、範囲内か、占有されていないか、通貨が足りるかの順に確認する。
BuildResult Build::CheckPlacement(int x, int y) const
{
	// ゲーム終了と戦闘中の判定を先に行い、購入処理へ進ませない。
	if (baseHealth == 0)
		return BuildResult::GameOver;
	if (!isPreparing)
		return BuildResult::NotPreparing;
	if (!Inside(x, y))
		return BuildResult::Outside;
	if (!Selected())
		return BuildResult::NoDefinition;
	if (Blocked(x, y))
		return BuildResult::Blocked;
	// 固定マップによる禁止と、購入済み設置物の重複は別の理由として返す。
	for (const auto& object : placedObjects)
		if (object.x == x && object.y == y)
			return BuildResult::Occupied;
	// 価格と同額なら購入可能。「足りない」場合だけNoMoneyを返す。ここでは残高を変更しない。
	if (coins < Selected()->cost)
		return BuildResult::NoMoney;
	return BuildResult::Success;
}

// チェック成功時だけ購入を確定する。記録の追加が完了した後で通貨を減らす。
BuildResult Build::Place(int x, int y, int rotation)
{
	// 実際の購入直前にも判定する。プレビューが置ける色でも、状態が変われば購入を中止する。
	const auto result = CheckPlacement(x, y);
	if (result != BuildResult::Success)
		return result;
	const auto& entry = *Selected();
	// 追加が失敗しても所持通貨は残るよう、記録の確保を支払いより先に行う。
	placedObjects.push_back({entry.id, x, y, entry.hp, ((rotation % 4) + 4) % 4});
	// rotationは記録追加時に0～3へ正規化する。記録ができた後の1回だけ購入額を引く。
	coins -= entry.cost;
	return BuildResult::Success;
}

// 準備中に通貨を払って回復する。満タン・通貨不足・拠点破壊時は支払いを行わない。
BuildResult Build::HealBase()
{
	if (baseHealth == 0)
		return BuildResult::GameOver;
	if (!isPreparing)
		return BuildResult::NotPreparing;
	if (baseHealth == BaseMaxHP())
		return BuildResult::BaseFull;
	if (coins < HealCost())
		return BuildResult::NoMoney;
	coins -= HealCost();
	// 回復量は仮の200。残り不足HPと比べて小さい方を足し、最大HPを超えないようにする。
	baseHealth += std::min(200, BaseMaxHP() - baseHealth);
	return BuildResult::Success;
}

// 負の報酬と整数の上限を超える加算を拒否して、通貨が不正な値になるのを防ぐ。
bool Build::AddReward(int amount)
{
	if (amount < 0 || amount > std::numeric_limits<int>::max() - coins)
		return false;
	coins += amount;
	return true;
}

// HPは0未満にしない。拠点が破壊されたら、以降の購入と回復も禁止する。
void Build::DamageBase(int damage)
{
	// 0以下の値を回復として使わせない。被害量が残りHPより大きくても0で止める。
	if (damage > 0)
		baseHealth -= std::min(damage, baseHealth);
	if (baseHealth == 0)
		isPreparing = false;
}

// 画面のフェーズを設置判定へ反映する。破壊済みの拠点は準備中へ戻せない。
void Build::SetPreparing(bool preparing)
{
	isPreparing = baseHealth > 0 && preparing;
}
