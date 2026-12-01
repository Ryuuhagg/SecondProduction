#include "Map.h"
// Developer editor map data, CSV loading/saving, camera picking, and preview rendering.
// Grid storage is indexed [layer][z][x]; START/GOAL metadata uses x,y,z.
#include <algorithm>
#include <charconv>
#include <fstream>
#include <limits>
#include <cstdlib>
#include <stdexcept>

bool Map::SaveImage(const std::filesystem::path& file)
{
	const bool existed = std::filesystem::is_regular_file(file);
	const auto before = existed ? std::filesystem::last_write_time(file) : (std::filesystem::file_time_type::min)();
	SetUseCharCodeFormat(DX_CHARCODEFORMAT_UTF8);
	if (SaveDrawScreenToPNG(0, 0, SCREEN_W, SCREEN_H, file.u8string().c_str()) != 0)
		return false;
	return std::filesystem::is_regular_file(file) && std::filesystem::file_size(file) > 0 &&
	       std::filesystem::last_write_time(file) != before;
}

bool Map::IsMapPosValid(int y, int z, int x)
{
	return y >= 0 && y < BLOCK_NUM_Y && z >= 0 && z < BLOCK_NUM_Z && x >= 0 && x < BLOCK_NUM_X;
}
int Map::WorldToCell(float position)
{
	return (int)std::floor(position / BLOCK_SIZE);
}
float Map::CellToWorldCenter(int cell)
{
	return cell * BLOCK_SIZE + BLOCK_SIZE * 0.5f;
}

std::vector<std::string> Map::SplitCSV(const std::string& line)
{
	std::vector<std::string> result;
	std::string item;
	for (char c : line)
	{
		if (c == ',')
		{
			result.push_back(item);
			item.clear();
		}
		else
			item += c;
	}
	result.push_back(item);
	return result;
}

int Map::Number(const std::string& field)
{
	int value = 0;
	const auto result = std::from_chars(field.data(), field.data() + field.size(), value);
	if (result.ec != std::errc{} || result.ptr != field.data() + field.size())
		throw std::runtime_error("Invalid map number");
	return value;
}

int Map::ModelTab(const std::string& name)
{
	if (name == "FLOOR")
		return FLOOR;
	if (name == "WALL")
		return WALL;
	if (name == "CORNER")
		return CORNER;
	if (name == "DECO")
		return DECO;
	if (name == "ENEMY")
		return ENEMY;
	return -1;
}

void Map::Reset()
{
	startX = startY = startZ = -1;
	for (int y = 0; y < BLOCK_NUM_Y; y++)
		for (int z = 0; z < BLOCK_NUM_Z; z++)
			for (int x = 0; x < BLOCK_NUM_X; x++)
			{
				FloorMap[y][z][x] = WallMapA[y][z][x] = WallMapB[y][z][x] = -1;
				CornerMap[y][z][x] = DecoMap[y][z][x] = EventMap[y][z][x] = EnemyMap[y][z][x] = -1;
				FloorRot[y][z][x] = WallRotA[y][z][x] = WallRotB[y][z][x] = CornerRot[y][z][x] = DecoRot[y][z][x] = 0;
				FloorColorMap[y][z][x] = WallColorMapA[y][z][x] = WallColorMapB[y][z][x] = 0;
				CornerColorMap[y][z][x] = DecoColorMap[y][z][x] = 0;
				CollisionMap[y][z][x] = -1;
				CollisionEdgeMap[y][z][x] = 0;
				CollisionBoxOffsetXMap[y][z][x] = CollisionBoxOffsetZMap[y][z][x] = 0;
				CollisionBoxSizeXMap[y][z][x] = CollisionBoxSizeZMap[y][z][x] = 200;
			}
}

bool Map::Init(std::string& error)
{
	error.clear();
	Reset();
	std::fill_n(modelHandles, MODEL_MAX, -1);
	std::fill_n(paletteTex, MODEL_MAX, -1);
	std::fill_n(tabModelCount, TAB_MAX, 0);
	std::fill_n(modelOffsetX, MODEL_MAX, 0.0f);
	std::fill_n(modelOffsetY, MODEL_MAX, 0.0f);
	std::fill_n(modelOffsetZ, MODEL_MAX, 0.0f);
	std::ifstream file("model_config.csv");
	if (!file)
	{
		error = "Cannot read model_config.csv";
		return false;
	}
	try
	{
		std::string line;
		bool registered[MODEL_MAX]{};
		while (std::getline(file, line))
		{
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			if (line.empty() || line[0] == '#')
				continue;
			auto cols = SplitCSV(line);
			if (cols.size() < 7)
				throw std::runtime_error("Invalid model row");
			if (cols[0] == "id")
				continue;
			const int tab = ModelTab(cols[1]);
			const bool turretModel = cols[1] == "TURRET";
			if (tab < 0 && !turretModel)
				continue;
			const int id = Number(cols[0]);
			if (id < 0 || id >= MODEL_MAX)
				throw std::runtime_error("Invalid model ID");
			if (registered[id])
				throw std::runtime_error("Duplicate model ID");
			registered[id] = true;
			const float sx = std::stof(cols[4]), sy = std::stof(cols[5]), sz = std::stof(cols[6]);
			if (!std::isfinite(sx) || !std::isfinite(sy) || !std::isfinite(sz) || sx <= 0 || sy <= 0 || sz <= 0)
				throw std::runtime_error("Invalid model scale");
			if (cols[2] != "-")
			{
				modelHandles[id] = MV1LoadModel(cols[2].c_str());
				if (modelHandles[id] < 0)
					throw std::runtime_error("Cannot load model: " + cols[2]);
				MV1SetScale(modelHandles[id], VGet(sx, sy, sz));
			}
			if (cols[3] != "-")
				paletteTex[id] = LoadGraph(cols[3].c_str());
			if (tab != ENEMY)
			{
				if (cols.size() > 7 && !cols[7].empty())
					modelOffsetX[id] = std::stof(cols[7]);
				if (cols.size() > 8 && !cols[8].empty())
					modelOffsetZ[id] = std::stof(cols[8]);
				if (cols.size() > 9 && !cols[9].empty())
					modelOffsetY[id] = std::stof(cols[9]);
			}
			// タレット専用モデルは読み込むが、通常のマップ素材パレットには出さない。
			if (!turretModel)
				tabModelList[tab][tabModelCount[tab]++] = id;
		}
		return true;
	}
	catch (const std::exception& exception)
	{
		error = exception.what();
		return false;
	}
}

bool Map::Load(const std::filesystem::path& path, std::string& error)
{
	error.clear();
	std::ifstream file(path);
	std::string line, section;
	struct Row
	{
		std::string section;
		std::vector<int> values;
	};
	std::vector<Row> rows;
	int baseX = -1, baseY = -1, baseZ = -1;
	if (!file || !std::getline(file, line))
	{
		error = "Cannot read arena map";
		return false;
	}
	if (!line.empty() && line.back() == '\r')
		line.pop_back();
	if (line != "#MAP3D")
	{
		error = "Expected #MAP3D map";
		return false;
	}
	try
	{
		while (std::getline(file, line))
		{
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			if (line.empty() || line[0] == '#')
				continue;
			if (line[0] == '[')
			{
				section = line;
				continue;
			}
			auto cols = SplitCSV(line);
			if (cols[0] == "NAME" || cols[0] == "GOAL")
				continue;
			if (cols[0] == "SIZE")
			{
				if (cols.size() != 4 || Number(cols[1]) != BLOCK_NUM_X || Number(cols[2]) != BLOCK_NUM_Y ||
				    Number(cols[3]) != BLOCK_NUM_Z)
					throw std::runtime_error("Unsupported map size");
				continue;
			}
			if (cols[0] == "START")
			{
				if (cols.size() != 4)
					throw std::runtime_error("Invalid START row");
				baseX = Number(cols[1]);
				baseY = Number(cols[2]);
				baseZ = Number(cols[3]);
				continue;
			}
			if (cols[0] == "y" || cols[0] == "enemyY")
				continue;
			if (section != "[FLOOR]" && section != "[WALL_A]" && section != "[WALL_B]" && section != "[CORNER]" &&
			    section != "[DECO]" && section != "[EVENT]" && section != "[ENEMY]" && section != "[COLLISION]" &&
			    section != "[COLLISION_EDGE]" && section != "[CLIMB_LINK]")
				continue;
			if (cols.size() < 4)
				throw std::runtime_error("Invalid map row");
			Row row{section, {}};
			for (const auto& field : cols)
				row.values.push_back(Number(field));
			const auto& v = row.values;
			if (!IsMapPosValid(v[0], v[1], v[2]))
				throw std::runtime_error("Map cell is outside grid");
			if (v[3] < 0 || (section != "[COLLISION]" && section != "[COLLISION_EDGE]" && v[3] >= MODEL_MAX))
				throw std::runtime_error("Invalid map object ID");
			if ((section == "[FLOOR]" || section == "[WALL_A]" || section == "[WALL_B]" || section == "[CORNER]" ||
			     section == "[DECO]") &&
			    (v.size() < 5 || modelHandles[v[3]] < 0))
				throw std::runtime_error("Map model not loaded");
			rows.push_back(std::move(row));
		}
		// Legacy requirement (kept for reference): a START row had to identify a floor cell.
		// if (!IsMapPosValid(baseY, baseZ, baseX)) throw std::runtime_error("Invalid START cell");
		const auto hasFloorAt = [&rows](int y, int z, int x)
		{
			for (const auto& row : rows)
				if (row.section == "[FLOOR]" && row.values[0] == y && row.values[1] == z && row.values[2] == x)
					return true;
			return false;
		};
		bool baseFloor = IsMapPosValid(baseY, baseZ, baseX) && hasFloorAt(baseY, baseZ, baseX);
		if (!baseFloor)
		{
			// Prefer an event START marker if present, otherwise use the nearest floor to the board center.
			for (const auto& row : rows)
				if (row.section == "[EVENT]" && row.values[3] == 0 && hasFloorAt(row.values[0], row.values[1], row.values[2]))
				{
					baseY = row.values[0]; baseZ = row.values[1]; baseX = row.values[2];
					baseFloor = true;
					break;
				}
		}
		if (!baseFloor)
		{
			int bestScore = (std::numeric_limits<int>::max)();
			for (const auto& row : rows)
				if (row.section == "[FLOOR]")
				{
					const int y = row.values[0], z = row.values[1], x = row.values[2];
					const int score = std::abs(x - BLOCK_NUM_X / 2) + std::abs(z - BLOCK_NUM_Z / 2) + y * BLOCK_NUM_X;
					if (score < bestScore)
					{ bestScore = score; baseY = y; baseZ = z; baseX = x; }
				}
			baseFloor = bestScore != (std::numeric_limits<int>::max)();
		}
		// Legacy requirement (kept commented): maps without a START/base floor were rejected.
		// if (!baseFloor) throw std::runtime_error("Base requires a floor");
		if (!baseFloor)
			throw std::runtime_error("Map requires at least one floor cell");
		Reset();
		startX = baseX;
		startY = baseY;
		startZ = baseZ;
		for (const auto& row : rows)
		{
			const auto& v = row.values;
			const int y = v[0], z = v[1], x = v[2], id = v[3];
			const int rot = v.size() > 4 ? v[4] & 3 : 0;
			const int color = v.size() > 5 ? v[5] : 0;
			if (row.section == "[FLOOR]")
			{
				FloorMap[y][z][x] = id;
				FloorRot[y][z][x] = rot;
				FloorColorMap[y][z][x] = color;
			}
			if (row.section == "[WALL_A]")
			{
				WallMapA[y][z][x] = id;
				WallRotA[y][z][x] = rot;
				WallColorMapA[y][z][x] = color;
			}
			if (row.section == "[WALL_B]")
			{
				WallMapB[y][z][x] = id;
				WallRotB[y][z][x] = rot;
				WallColorMapB[y][z][x] = color;
			}
			if (row.section == "[CORNER]")
			{
				CornerMap[y][z][x] = id;
				CornerRot[y][z][x] = rot;
				CornerColorMap[y][z][x] = v.size() > 8 ? v[8] : 0;
			}
			if (row.section == "[DECO]")
			{
				DecoMap[y][z][x] = id;
				DecoRot[y][z][x] = rot;
				DecoColorMap[y][z][x] = color;
			}
			if (row.section == "[EVENT]")
				EventMap[y][z][x] = id;
			if (row.section == "[ENEMY]")
				EnemyMap[y][z][x] = id;
			if (row.section == "[COLLISION]")
			{
				CollisionMap[y][z][x] = id;
				if (v.size() >= 8)
				{
					CollisionBoxOffsetXMap[y][z][x] = v[4];
					CollisionBoxOffsetZMap[y][z][x] = v[5];
					CollisionBoxSizeXMap[y][z][x] = v[6];
					CollisionBoxSizeZMap[y][z][x] = v[7];
				}
			}
			if (row.section == "[COLLISION_EDGE]")
				CollisionEdgeMap[y][z][x] = id;
		}
		EventMap[startY][startZ][startX] = 0;
		currentLayer = startY;
		return true;
	}
	catch (const std::exception& exception)
	{
		error = exception.what();
		return false;
	}
}

COLOR_F Map::Color(int index)
{
	if (index & 0x01000000)
		return GetColorF(((index >> 16) & 255) / 255.0f, ((index >> 8) & 255) / 255.0f, (index & 255) / 255.0f, 1);
	switch (index % 6)
	{
	case 1:
		return GetColorF(1, 0.35f, 0.35f, 1);
	case 2:
		return GetColorF(0.35f, 0.55f, 1, 1);
	case 3:
		return GetColorF(0.35f, 1, 0.50f, 1);
	case 4:
		return GetColorF(1, 0.86f, 0.30f, 1);
	case 5:
		return GetColorF(0.72f, 0.42f, 1, 1);
	default:
		return GetColorF(1, 1, 1, 1);
	}
}

void Map::DrawModel(int tab, int id, int x, int y, int z, int rot, int color, float opacity)
{
	if (id < 0 || id >= MODEL_MAX || modelHandles[id] < 0)
		return;
	VECTOR pos = VGet(CellToWorldCenter(x), y * BLOCK_SIZE, CellToWorldCenter(z));
	int drawRot = rot & 3;
	if (tab == WALL)
	{
		switch (rot & 3)
		{
		case 0:
			pos.z = z * BLOCK_SIZE;
			break;
		case 1:
			pos.x = (x + 1) * BLOCK_SIZE;
			break;
		case 2:
			pos.z = (z + 1) * BLOCK_SIZE;
			break;
		case 3:
			pos.x = x * BLOCK_SIZE;
			break;
		}
		drawRot = (rot + (id == 33 ? 1 : 2)) & 3;
	}
	else if (tab == CORNER && id == 29)
		drawRot = (rot + 1) & 3;
	pos.x += modelOffsetX[id];
	pos.y += modelOffsetY[id];
	pos.z += modelOffsetZ[id];
	const int handle = modelHandles[id];
	MV1SetPosition(handle, pos);
	MV1SetRotationXYZ(handle, VGet(0, drawRot * 1.570796327f, 0));
	MV1SetDifColorScale(handle, Color(color));
	MV1SetAmbColorScale(handle, Color(color));
	MV1SetOpacityRate(handle, opacity);
	MV1DrawModel(handle);
	MV1SetDifColorScale(handle, GetColorF(1, 1, 1, 1));
	MV1SetAmbColorScale(handle, GetColorF(1, 1, 1, 1));
	MV1SetOpacityRate(handle, 1);
	if (tab == DECO && id == 6)
		DrawCube3D(VGet(x * BLOCK_SIZE, y * BLOCK_SIZE, z * BLOCK_SIZE),
		           VGet((x + 1) * BLOCK_SIZE, y * BLOCK_SIZE + BLOCK_SIZE * 0.5f, (z + 1) * BLOCK_SIZE),
		           GetColor(82, 72, 58), GetColor(42, 35, 27), TRUE);
}

void Map::SetCamera()
{
	const VECTOR target = VGet(camTargetX, currentLayer * BLOCK_SIZE, camTargetZ);
	SetCameraPositionAndTarget_UpVecY(VGet(target.x + std::sin(camRotY) * std::cos(camRotX) * camDist,
	                                       target.y + std::sin(camRotX) * camDist + BLOCK_SIZE * 2.0f,
	                                       target.z + std::cos(camRotY) * std::cos(camRotX) * camDist),
	                                  target);
}

bool Map::PickCell(int mx, int my, int& x, int& z)
{
	const VECTOR nearPoint = ConvScreenPosToWorldPos(VGet((float)mx, (float)my, 0));
	const VECTOR farPoint = ConvScreenPosToWorldPos(VGet((float)mx, (float)my, 1));
	const float dy = farPoint.y - nearPoint.y;
	if (std::fabs(dy) < 0.0001f)
		return false;
	const float t = (currentLayer * BLOCK_SIZE - nearPoint.y) / dy;
	if (t < 0 || t > 1)
		return false;
	x = WorldToCell(nearPoint.x + (farPoint.x - nearPoint.x) * t);
	z = WorldToCell(nearPoint.z + (farPoint.z - nearPoint.z) * t);
	return IsMapPosValid(currentLayer, z, x);
}

void Map::Draw()
{
	ClearDrawScreen();
	SetCamera();
	const int lighting = GetLightEnable();
	SetUseLighting(FALSE);
	SetLightEnable(FALSE);
	for (int y = 0; y < BLOCK_NUM_Y; y++)
	{
		if (showCurrentLayerOnly && y != currentLayer)
			continue;
		for (int z = 0; z < BLOCK_NUM_Z; z++)
			for (int x = 0; x < BLOCK_NUM_X; x++)
			{
				DrawModel(FLOOR, FloorMap[y][z][x], x, y, z, FloorRot[y][z][x], FloorColorMap[y][z][x]);
				DrawModel(WALL, WallMapA[y][z][x], x, y, z, WallRotA[y][z][x], WallColorMapA[y][z][x]);
				DrawModel(WALL, WallMapB[y][z][x], x, y, z, WallRotB[y][z][x], WallColorMapB[y][z][x]);
				DrawModel(CORNER, CornerMap[y][z][x], x, y, z, CornerRot[y][z][x], CornerColorMap[y][z][x]);
				DrawModel(DECO, DecoMap[y][z][x], x, y, z, DecoRot[y][z][x], DecoColorMap[y][z][x]);
			}
	}
	if (showGrid)
	{
		const float y = currentLayer * BLOCK_SIZE + 2;
		for (int z = 0; z <= BLOCK_NUM_Z; z++)
			DrawLine3D(VGet(0, y, z * BLOCK_SIZE), VGet(BLOCK_NUM_X * BLOCK_SIZE, y, z * BLOCK_SIZE),
			           GetColor(95, 115, 95));
		for (int x = 0; x <= BLOCK_NUM_X; x++)
			DrawLine3D(VGet(x * BLOCK_SIZE, y, 0), VGet(x * BLOCK_SIZE, y, BLOCK_NUM_Z * BLOCK_SIZE),
			           GetColor(95, 115, 95));
	}
	if (IsMapPosValid(currentLayer, hoverZ, hoverX) && currentTab == WALL && selectedModel >= 0 &&
	    selectedModel < tabModelCount[WALL])
		DrawModel(WALL, tabModelList[WALL][selectedModel], hoverX, currentLayer, hoverZ, currentRot, editorColorIndex,
		          0.4f);
	if (IsMapPosValid(startY, startZ, startX))
		DrawSphere3D(VGet(CellToWorldCenter(startX), startY * BLOCK_SIZE + 80, CellToWorldCenter(startZ)), 70, 8,
		             GetColor(70, 220, 140), GetColor(30, 100, 70), TRUE);
	SetLightEnable(lighting);
	SetUseLighting(TRUE);
}

bool Map::CanStand(float x, float z, float radius, int layer)
{
    if (!std::isfinite(x) || !std::isfinite(z) || !std::isfinite(radius) || radius < 0 ||
        radius > BLOCK_SIZE * (std::max)(BLOCK_NUM_X, BLOCK_NUM_Z) || x < 0 || z < 0 ||
        x > BLOCK_NUM_X * BLOCK_SIZE || z > BLOCK_NUM_Z * BLOCK_SIZE) return false;
    const int minX = WorldToCell(x - radius), maxX = WorldToCell(x + radius);
    const int minZ = WorldToCell(z - radius), maxZ = WorldToCell(z + radius);
    for (int cz = minZ; cz <= maxZ; cz++) for (int cx = minX; cx <= maxX; cx++)
    {
        if (!IsMapPosValid(layer, cz, cx) || FloorMap[layer][cz][cx] < 0) return false;
        if (WallMapA[layer][cz][cx] >= 0 || WallMapB[layer][cz][cx] >= 0 ||
            CornerMap[layer][cz][cx] >= 0 || DecoMap[layer][cz][cx] >= 0 ||
            EventMap[layer][cz][cx] >= 0 || CollisionMap[layer][cz][cx] >= 0 ||
            CollisionEdgeMap[layer][cz][cx] > 0) return false;
    }
    return true;
}

VECTOR Map::MovePlayer(VECTOR current, VECTOR next, float radius, int layer)
{
    if (CanStand(next.x, current.z, radius, layer)) current.x = next.x;
    if (CanStand(current.x, next.z, radius, layer)) current.z = next.z;
    return current;
}
