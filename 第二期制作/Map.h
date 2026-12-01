#pragma once
#include "DxLib.h"
#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

const int SCREEN_W = 1280;
const int SCREEN_H = 720;
// 元エディターと同じマップサイズと1マスのワールド寸法を使う。
const int BLOCK_NUM_X = 20;
const int BLOCK_NUM_Y = 8;
const int BLOCK_NUM_Z = 20;
const float BLOCK_SIZE = 400.0f;
const int MODEL_MAX = 40;
enum TabType
{
	FLOOR,
	WALL,
	CORNER,
	DECO,
	ENEMY,
	TAB_MAX
};


// 固定マップの読込と描画を共有するクラス。地形編集・コピー・巡回編集は扱わない。
// 配列とカメラはクラス内の static で共有するため、同時に保持できるマップは1つ。
class Map
{
public:
	// モデル設定CSVと素材を読み込む。呼ぶ時点の作業フォルダーは元の素材フォルダーにする。
	static bool Init(std::string& error);
	// #MAP3D形式を読込。全行を確認してからマップ配列へ反映し、不正なCSVでは現状を残す。
	static bool Load(const std::filesystem::path& file, std::string& error);
	static void Draw();
	// 日本語パスをUTF-8でDxLibへ渡し、画像ファイルが実際に更新されたことも確認する。
	// 固定物・購入済み物体に入らない簡易マス判定。階段や複雑な形状は扱わない。
	static bool CanStand(float x, float z, float radius, int layer);
	static VECTOR MovePlayer(VECTOR current, VECTOR next, float radius, int layer);
	static bool SaveImage(const std::filesystem::path& file);
	// camTargetは注視点、camRotYは横回転、camRotXは俯角、camDistは注視点からの距離を指定する。
	static void SetCamera();
	// マウス位置から現在の階層の平面へ光線を伸ばす。結果のx/zはワールド座標ではなくマス番号。
	static bool PickCell(int mx, int my, int& x, int& z);
	static bool IsMapPosValid(int y, int z, int x);
	static int WorldToCell(float position);
	static float CellToWorldCenter(int cell);
	// 配列の添字は[階層Y][奥行きZ][横X]。物体IDの-1は何も置かれていない状態。
	inline static int FloorMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int FloorRot[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	// 0～5は既定色。0x01000000付きの番号は自由色で、下位24bitがRGB。
	inline static int FloorColorMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	// 壁は1マスにつきA/Bの2枠。元マップの壁辺配置を崩さないため、この構造を残す。
	inline static int WallMapA[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int WallMapB[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	// 壁の向きは0=Zの小さい辺、1=Xの大きい辺、2=Zの大きい辺、3=Xの小さい辺。
	inline static int WallRotA[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int WallRotB[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int WallColorMapA[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int WallColorMapB[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int CornerMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int CornerRot[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int CornerColorMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int DecoMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int DecoRot[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int DecoColorMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	// イベントは拠点だけを扱う。EnemyMapは読込済み出現マーカーで、設定への取込に使う。
	inline static int EventMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int EnemyMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	// 設置を禁止するマスとタレットの占有情報。手動でサイズを編集するUIは用意しない。
	inline static int CollisionMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int CollisionEdgeMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int CollisionBoxOffsetXMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int CollisionBoxOffsetZMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int CollisionBoxSizeXMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	inline static int CollisionBoxSizeZMap[BLOCK_NUM_Y][BLOCK_NUM_Z][BLOCK_NUM_X];
	// 現在の表示・選択状態。回転値0～3が90度ずつの向きに対応する。
	inline static int currentLayer = 0, currentRot = 0, currentTab = WALL, selectedModel = -1;
	inline static int hoverX = -1, hoverZ = -1, editorColorIndex = 0;
	// マップのSTART由来の拠点位置。読込前は-1で未設定を示す。
	inline static int startX = -1, startY = -1, startZ = -1;
	inline static bool showGrid = false, showCurrentLayerOnly = true;
	inline static float camRotY = 0, camRotX = 1.1f, camDist = 7400;
	inline static float camTargetX = 4000, camTargetZ = 4000;
	// DxLibのモデル・画像ハンドル。ハンドルが-1の素材は使えない。
	inline static int modelHandles[MODEL_MAX];
	inline static int paletteTex[MODEL_MAX];
	// タブごとのモデルID一覧。selectedModelを添字にしてモデルIDを取り出す。
	inline static int tabModelList[TAB_MAX][MODEL_MAX];
	inline static int tabModelCount[TAB_MAX];

private:
	static void Reset();
	static std::vector<std::string> SplitCSV(const std::string& line);
	static int Number(const std::string& field);
	static int ModelTab(const std::string& name);
	static COLOR_F Color(int index);
	static void DrawModel(int tab, int id, int x, int y, int z, int rot, int color, float opacity = 1);
	// 素材固有の原点補正。model_config.csvの位置補正を、マスへの整列が済んだ後に足す。
	inline static float modelOffsetX[MODEL_MAX], modelOffsetY[MODEL_MAX], modelOffsetZ[MODEL_MAX];
};
