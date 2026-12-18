#include "WaveData.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>

// 整数は文字列全体を読み切れた場合だけ受け付ける。
bool WaveData::Number(const std::string& field, int& value)
{
	const auto parsed = std::from_chars(field.data(), field.data() + field.size(), value);
	return parsed.ec == std::errc{} && parsed.ptr == field.data() + field.size();
}

// 小数も文字列全体を検証する。NaNや無限大は時間・速度の計算に使わせない。
bool WaveData::Number(const std::string& field, float& value)
{
	const auto parsed = std::from_chars(field.data(), field.data() + field.size(), value);
	return parsed.ec == std::errc{} && parsed.ptr == field.data() + field.size() && std::isfinite(value);
}

// 列数とヘッダーを厳密に確認する。Windowsの改行とUTF-8 BOMは読込時に取り除く。
bool WaveData::ReadRows(const std::filesystem::path& path, const std::string& header, size_t fields, Rows& rows,
                        std::string& error)
{
	std::ifstream file(path);
	std::string line;
	if (!file || !std::getline(file, line))
	{
		error = "Cannot read " + path.filename().string();
		return false;
	}
	if (!line.empty() && line.back() == '\r')
		line.pop_back();
	// Excelなどが付けるUTF-8 BOMをヘッダーの先頭から外す。列名の誤りまでは修正しない。
	if (line.compare(0, 3, "\xEF\xBB\xBF") == 0)
		line.erase(0, 3);
	const bool legacyEnemyHeader = path.filename() == "enemy_types.csv" &&
	                               line == "id,name,model_id,hp,damage,speed,reward";
	const bool legacySpawnHeader = path.filename() == "enemy_spawns.csv" &&
	                               line == "wave,enemy_id,layer,x,z,count,interval_seconds";
	if (line != header && !legacyEnemyHeader && !legacySpawnHeader)
	{
		error = "Invalid header in " + path.filename().string();
		return false;
	}
	while (std::getline(file, line))
	{
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (line.empty())
			continue;
		std::istringstream stream(line);
		std::vector<std::string> columns;
		std::string column;
		while (std::getline(stream, column, ','))
			columns.push_back(column);
		// 列が足りない・多い・末尾が空欄の行を拒否し、固定の列番号で読む処理を保護する。
		const bool legacyEnemyRow = path.filename() == "enemy_types.csv" && fields == 8 && columns.size() == 7;
		const bool legacySpawnRow = path.filename() == "enemy_spawns.csv" && fields == 8 && columns.size() == 7;
		if ((columns.size() != fields && !legacyEnemyRow && !legacySpawnRow) || line.back() == ',')
		{
			error = "Invalid fields in " + path.filename().string();
			return false;
		}
		rows.push_back(std::move(columns));
	}
	if (file.bad())
	{
		error = "Read failed: " + path.filename().string();
		return false;
	}
	return true;
}

// 3ファイルを一時データへ読み込む。関連するIDの検証とウェーブ順の整列後にだけ設定を更新する。
bool WaveData::Load(const std::filesystem::path& directory, std::string& error)
{
	error.clear();
	// 現在の設定を直接書き換えず、最後まで正しく読めた場合だけ差し替える。
	WaveData draft;
	Rows rows;
	// まず敵定義を読む。列順はID・表示名・モデルID・HP・攻撃力・移動速度・撃破報酬。
	if (!ReadRows(directory / "enemy_types.csv", "id,name,model_id,hp,damage,speed,reward,size", 8, rows, error))
		return false;
	for (const auto& row : rows)
	{
		EnemyDefinition enemy;
		enemy.name = row[1];
		if (!Number(row[0], enemy.id) || !Number(row[2], enemy.modelId) || !Number(row[3], enemy.hp) ||
		    !Number(row[4], enemy.damage) || !Number(row[5], enemy.speed) || !Number(row[6], enemy.reward) ||
		    (row.size() == 8 && !Number(row[7], enemy.size)))
		{
			error = "Invalid enemy number";
			return false;
		}
		draft.enemies.push_back(enemy);
	}
	rows.clear();
	// 次に準備設定を読む。ウェーブ番号・準備秒数・自動開始(0/1)の3列。前の読込行はrows.clearで消してある。
	if (!ReadRows(directory / "wave_settings.csv", "wave,prepare_seconds,auto_start", 3, rows, error))
		return false;
	for (const auto& row : rows)
	{
		PhaseDefinition phase;
		int automatic = 0;
		if (!Number(row[0], phase.wave) || !Number(row[1], phase.prepareSeconds) || !Number(row[2], automatic) ||
		    (automatic != 0 && automatic != 1))
		{
			error = "Invalid phase number";
			return false;
		}
		phase.autoStart = automatic != 0;
		draft.phases.push_back(phase);
	}
	rows.clear();
	// 最後に出現点を読む。ウェーブ番号・敵ID・階層・X・Z・出現数・出現間隔(秒)の順。
	if (!ReadRows(directory / "enemy_spawns.csv", "wave,enemy_id,layer,x,z,count,interval_seconds,start_delay_seconds", 8, rows, error))
		return false;
	for (const auto& row : rows)
	{
		EnemySpawn spawn;
		if (!Number(row[0], spawn.wave) || !Number(row[1], spawn.enemyId) || !Number(row[2], spawn.layer) ||
		    !Number(row[3], spawn.x) || !Number(row[4], spawn.z) || !Number(row[5], spawn.count) ||
		    !Number(row[6], spawn.interval) || (row.size() == 8 && !Number(row[7], spawn.startDelay)))
		{
			error = "Invalid spawn number";
			return false;
		}
		if (spawn.interval <= 0.0f)
			spawn.interval = 1.0f; // Old CSV rows now spawn one enemy per second.
		draft.spawns.push_back(spawn);
	}
	// 3種類を読み終えてから相互参照を確認する。出現点に指定した敵ID・ウェーブが存在しなければ失敗。
	if (!draft.Validate(error))
		return false;
	// CSVの行順が前後していても、ウェーブ番号の小さい順で進行するよう並べ直す。
	std::sort(draft.phases.begin(), draft.phases.end(),
	          [](const PhaseDefinition& a, const PhaseDefinition& b) { return a.wave < b.wave; });
	*this = std::move(draft);
	return true;
}

const EnemyDefinition* WaveData::FindEnemy(int id) const
{
	for (const auto& enemy : enemies)
		if (enemy.id == id)
			return &enemy;
	return nullptr;
}

// 出現点の数ではなく、各出現点に設定されたcountの合計を返す。
int WaveData::EnemyCount(int wave) const
{
	int count = 0;
	for (const auto& spawn : spawns)
		if (spawn.wave == wave)
			count += spawn.count;
	return count;
}

int WaveData::Reward(int wave) const
{
	int reward = 0;
	for (const auto& spawn : spawns)
		if (spawn.wave == wave)
		{
			if (const auto* enemy = FindEnemy(spawn.enemyId))
				// 出現点1行の報酬は1体の報酬×count。今は全滅を模擬するF2でまとめて加算するための値。
				reward += enemy->reward * spawn.count;
		}
	return reward;
}

// IDの重複、数値の範囲、敵とウェーブの参照先、ウェーブごとの出現数をまとめて確認する。
bool WaveData::Validate(std::string& error) const
{
	error.clear();
	if (enemies.empty() || phases.empty())
	{
		error = "Enemy types and waves cannot be empty";
		return false;
	}
	// setに同じIDを挿入したときの失敗を利用して重複を見つける。敵IDとウェーブ番号は別々に管理する。
	std::set<int> ids, waves;
	for (const auto& enemy : enemies)
	{
		// 名前にカンマや引用符を許すと簡易CSVの列が崩れるため拒否する。モデルIDは40個のカタログの範囲内にする。
		if (enemy.id < 0 || enemy.id > 100000 || !ids.insert(enemy.id).second || enemy.name.empty() ||
		    enemy.name.find_first_of(",\"\r\n") != std::string::npos || enemy.modelId < 0 || enemy.modelId >= 40 ||
		    enemy.hp <= 0 || enemy.hp > 1000000 || enemy.damage < 0 || enemy.damage > 100000 ||
		    !std::isfinite(enemy.speed) || enemy.speed < 0 || enemy.speed > 10000 || !std::isfinite(enemy.size) ||
		    enemy.size < 0.1f || enemy.size > 5.0f || enemy.reward < 0 || enemy.reward > 10000)
		{
			error = "Invalid or duplicate enemy definition";
			return false;
		}
	}
	for (const auto& phase : phases)
	{
		if (phase.wave <= 0 || phase.wave > 100000 || !waves.insert(phase.wave).second || phase.prepareSeconds < 0 ||
		    phase.prepareSeconds > 3600)
		{
			error = "Invalid or duplicate wave";
			return false;
		}
	}
	for (const auto& spawn : spawns)
	{
		// 出現点が存在する敵・ウェーブを参照しているかを確認し、階層とマス番号も固定マップの範囲に収める。
		if (!waves.count(spawn.wave) || !FindEnemy(spawn.enemyId) || spawn.layer < 0 || spawn.layer >= 8 ||
		    spawn.x < 0 || spawn.x >= 20 || spawn.z < 0 || spawn.z >= 20 || spawn.count <= 0 || spawn.count > 1000 ||
		    !std::isfinite(spawn.interval) || spawn.interval < 0 || spawn.interval > 60 ||
		    !std::isfinite(spawn.startDelay) || spawn.startDelay < 0 || spawn.startDelay > 3600)
		{
			error = "Invalid spawn or missing enemy/wave reference";
			return false;
		}
	}
	for (int wave : waves)
	{
		// 各ウェーブは1～10000体が必要。合計途中のオーバーフローを避けるため、検証はlong longで計算する。
		long long total = 0;
		for (const auto& spawn : spawns)
			if (spawn.wave == wave)
				total += spawn.count;
		if (total == 0 || total > 10000)
		{
			error = "Each wave requires 1..10000 enemies";
			return false;
		}
	}
	return true;
}

// 3ファイルの書込準備を済ませてから元ファイルを置き換える。エラー時はバックアップからの復元を試みる。
bool WaveData::Save(const std::filesystem::path& directory, std::string& error) const
{
	if (!Validate(error))
		return false;
	const std::array<std::string, 3> names = {"enemy_types.csv", "wave_settings.csv", "enemy_spawns.csv"};
	// 一時ファイルとバックアップに時刻由来の識別子を付け、前回の保存の作業ファイルと区別する。
	const auto stamp = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
	std::array<std::filesystem::path, 3> temp, backup;
	// movedは旧ファイルの退避済み、installedは新ファイルの設置済み。失敗時にどの段階を戻すかを記録する。
	std::array<bool, 3> moved{}, installed{};
	try
	{
		std::filesystem::create_directories(directory);
		std::array<std::ostringstream, 3> content;
		// 元ヘッダーと同じ列順で3種類を組み立てる。UIで編集していない能力値・間隔も保存内容へ含める。
		content[0] << "id,name,model_id,hp,damage,speed,reward,size\n";
		for (const auto& enemy : enemies)
			content[0] << enemy.id << ',' << enemy.name << ',' << enemy.modelId << ',' << enemy.hp << ','
			           << enemy.damage << ',' << enemy.speed << ',' << enemy.reward << ',' << enemy.size << '\n';
		content[1] << "wave,prepare_seconds,auto_start\n";
		for (const auto& phase : phases)
			content[1] << phase.wave << ',' << phase.prepareSeconds << ',' << (phase.autoStart ? 1 : 0) << '\n';
		content[2] << "wave,enemy_id,layer,x,z,count,interval_seconds,start_delay_seconds\n";
		for (const auto& spawn : spawns)
			content[2] << spawn.wave << ',' << spawn.enemyId << ',' << spawn.layer << ',' << spawn.x << ',' << spawn.z
			           << ',' << spawn.count << ',' << spawn.interval << ',' << spawn.startDelay << '\n';
		// 先に3ファイル分の一時ファイルを作る。この段階では元のCSVを変更しない。
		for (size_t i = 0; i < names.size(); ++i)
		{
			temp[i] = directory / (names[i] + ".tmp." + stamp);
			backup[i] = directory / (names[i] + ".bak." + stamp);
			std::ofstream file(temp[i]);
			file << content[i].str();
			// ストリームを閉じてから書込結果を確認する。ディスクへの書込が失敗した状態で元CSVを置き換えない。
			file.close();
			if (!file)
				throw std::runtime_error("CSV write failed");
		}
		for (size_t i = 0; i < names.size(); ++i)
		{
			// 全一時ファイルが書けた後の確定段階。旧ファイルを退避し、一時ファイルを正式な名前へ変更する。
			const auto target = directory / names[i];
			if (std::filesystem::exists(target))
			{
				std::filesystem::rename(target, backup[i]);
				moved[i] = true;
			}
			std::filesystem::rename(temp[i], target);
			installed[i] = true;
		}
	}
	// 途中で失敗した場合は書込済みの新ファイルを除き、退避していた元ファイルへ戻すことを試みる。
	catch (const std::exception& exception)
	{
		error = exception.what();
		std::error_code ignored;
		for (size_t i = 0; i < names.size(); ++i)
		{
			// 確定済みの新ファイルだけを取り除き、退避済みの元ファイルだけを戻す。
			// 復元時の追加エラーはerror_codeで受け、最初の保存エラーを呼出元へ返す。
			if (installed[i])
				std::filesystem::remove(directory / names[i], ignored);
			if (moved[i])
				std::filesystem::rename(backup[i], directory / names[i], ignored);
			if (!temp[i].empty())
				std::filesystem::remove(temp[i], ignored);
		}
		return false;
	}
	std::error_code ignored;
	// 全ファイルの確定成功後だけバックアップを片付ける。元データへの復元はここでは不要。
	for (const auto& path : backup)
		std::filesystem::remove(path, ignored);
	return true;
}

// 設定はコピーせず参照する。最初のウェーブの準備状態と残り時間を設定する。
void WaveManager::Initialize(const WaveData& settings)
{
	waveData = &settings;
	phaseIndex = 0;
	phase = settings.phases.empty() ? WavePhase::Completed : WavePhase::Preparation;
	remainingTime = settings.phases.empty() ? 0 : static_cast<float>(settings.phases[0].prepareSeconds);
}

int WaveManager::Wave() const
{
	return waveData && !waveData->phases.empty() ? waveData->phases[phaseIndex].wave : 0;
}

bool WaveManager::Timed() const
{
	return waveData && !waveData->phases.empty() && waveData->phases[phaseIndex].autoStart;
}

// 自動開始がONの準備フェーズだけ時間を減らす。手動開始の設定では時間経過で戦闘へ進めない。
void WaveManager::Update(float seconds)
{
	if (phase != WavePhase::Preparation || !Timed() || !std::isfinite(seconds) || seconds < 0)
		return;
	// secondsは経過時間。大きな値が来ても残り時間は0未満にせず、0になったフレームで戦闘へ進める。
	remainingTime = (std::max)(0.0f, remainingTime - seconds);
	if (remainingTime == 0)
		BeginBattle();
}

// 準備から戦闘への切替だけを許可する。戦闘中やゲーム終了後の再開始は拒否する。
bool WaveManager::BeginBattle()
{
	if (phase != WavePhase::Preparation)
		return false;
	phase = WavePhase::Battle;
	return true;
}

// 戦闘から次の準備へ進め、残り時間を次の設定で初期化する。最終ウェーブ後はクリア扱いにする。
bool WaveManager::FinishBattle()
{
	// 戦闘状態だけから次へ進める。ボタンなどから重複して呼ばれても、準備状態ではウェーブを飛ばさない。
	if (!waveData || phase != WavePhase::Battle)
		return false;
	if (phaseIndex + 1 >= waveData->phases.size())
		phase = WavePhase::Completed;
	else
	{
		++phaseIndex;
		phase = WavePhase::Preparation;
		remainingTime = static_cast<float>(waveData->phases[phaseIndex].prepareSeconds);
	}
	return true;
}
