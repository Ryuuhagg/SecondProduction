static bool IsGameCustomColor(int colorIndex)
{
    // 2026-07-21: エディターの自由色は0x01000000|RGBで保存し、ゲーム側でも同じ形式で読む。
    return (colorIndex & 0x01000000) != 0;
}

static COLOR_F GetGamePlacedColorF(int colorIndex)
{
    // 2026-07-21: エディターで保存した色番号を、ゲーム側モデル描画用のマテリアル色へ変換する。
    if (IsGameCustomColor(colorIndex))
    {
        int rgb = colorIndex & 0x00ffffff;
        return GetColorF(((rgb >> 16) & 255) / 255.0f, ((rgb >> 8) & 255) / 255.0f, (rgb & 255) / 255.0f, 1.0f);
    }

    switch (colorIndex % 6)
    {
    case 1: return GetColorF(1.0f, 0.35f, 0.35f, 1.0f);
    case 2: return GetColorF(0.35f, 0.55f, 1.0f, 1.0f);
    case 3: return GetColorF(0.35f, 1.0f, 0.50f, 1.0f);
    case 4: return GetColorF(1.0f, 0.86f, 0.30f, 1.0f);
    case 5: return GetColorF(0.72f, 0.42f, 1.0f, 1.0f);
    default: return GetColorF(1.0f, 1.0f, 1.0f, 1.0f);
    }
}

static VECTOR ApplyGameWallModelAlignmentOffset(int id, int rot, VECTOR pos)
{
    // 2026-07-22: モデル34はいったん外したため、ゲーム中の追加壁個別位置補正は使わない。
    return pos;
}

static int GetGamePlacedDrawColor(int colorIndex, int defaultColor)
{
    // 2026-07-21: モデル下の簡易床にも、保存された色変更を反映する。
    if (IsGameCustomColor(colorIndex))
    {
        int rgb = colorIndex & 0x00ffffff;
        return GetColor((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
    }

    switch (colorIndex % 6)
    {
    case 1: return GetColor(255, 90, 90);
    case 2: return GetColor(90, 140, 255);
    case 3: return GetColor(90, 220, 120);
    case 4: return GetColor(255, 220, 70);
    case 5: return GetColor(190, 110, 255);
    default: return defaultColor;
    }
}
static void DrawModelById(int id, VECTOR pos, int rot, int colorIndex = 0)
{
    if (id < 0 || id >= MODEL_MAX)
        return;


    if (gameModelHandles[id] == -1)
        return;

    pos = ApplyGameModelConfigOffset(id, pos);
    pos = ApplyGameWallModelAlignmentOffset(id, rot, pos);
    MV1SetPosition(gameModelHandles[id], pos);
    int drawRot = GetGameModelDrawRot(id, rot);
    MV1SetRotationXYZ(gameModelHandles[id], VGet(0.0f, RotToRad(drawRot), 0.0f));

    // 2026-07-21: 配置色は描画時だけマテリアルへ乗せ、同じモデルを別セルで使い回せるようにする。
    // 2026-07-21: MaterialDifColorはテクスチャ付きモデルだと効きにくいため、モデル全体の色倍率で tint する。
    MV1SetDifColorScale(gameModelHandles[id], GetGamePlacedColorF(colorIndex));
    MV1SetAmbColorScale(gameModelHandles[id], GetGamePlacedColorF(colorIndex));

    // 2026-07-21: 床や装飾も角度で暗くならないよう、モデル描画中だけライト計算を切る。
    int oldLighting = GetLightEnable();
    SetUseLighting(FALSE);
    SetLightEnable(FALSE);
    MV1DrawModel(gameModelHandles[id]);
    SetLightEnable(oldLighting);
    SetUseLighting(TRUE);
    MV1SetDifColorScale(gameModelHandles[id], GetColorF(1.0f, 1.0f, 1.0f, 1.0f));
    MV1SetAmbColorScale(gameModelHandles[id], GetColorF(1.0f, 1.0f, 1.0f, 1.0f));
}

static void DrawLitModelById(int id, VECTOR pos, int rot, int colorIndex = 0)
{
    if (id < 0 || id >= MODEL_MAX)
        return;

    if (gameModelHandles[id] == -1)
        return;

    pos = ApplyGameModelConfigOffset(id, pos);
    pos = ApplyGameWallModelAlignmentOffset(id, rot, pos);
    MV1SetPosition(gameModelHandles[id], pos);
    int drawRot = GetGameModelDrawRot(id, rot);
    MV1SetRotationXYZ(gameModelHandles[id], VGet(0.0f, RotToRad(drawRot), 0.0f));

    // 2026-07-21: 壁や角も配置色を描画時だけマテリアルへ乗せる。
    // 2026-07-21: MaterialDifColorはテクスチャ付きモデルだと効きにくいため、モデル全体の色倍率で tint する。
    MV1SetDifColorScale(gameModelHandles[id], GetGamePlacedColorF(colorIndex));
    MV1SetAmbColorScale(gameModelHandles[id], GetGamePlacedColorF(colorIndex));

    // 2026-07-21: 壁や角も床/装飾と同じく、描画中だけライト計算を切って全体を同じ明るさで見せる。
    int oldLighting = GetLightEnable();
    SetUseLighting(FALSE);
    SetLightEnable(FALSE);
    MV1DrawModel(gameModelHandles[id]);
    SetLightEnable(oldLighting);
    SetUseLighting(TRUE);
    MV1SetDifColorScale(gameModelHandles[id], GetColorF(1.0f, 1.0f, 1.0f, 1.0f));
    MV1SetAmbColorScale(gameModelHandles[id], GetColorF(1.0f, 1.0f, 1.0f, 1.0f));
}

//2026-07-14-床ブロックの下に厚みを持たせるためについか
static void DrawGameFloorBlockBase(int x, int y, int z, float topOffset, float height, int faceColor, int edgeColor)
{
    float left = x * BLOCK_SIZE;
    float right = (x + 1) * BLOCK_SIZE;
    float front = z * BLOCK_SIZE;
    float back = (z + 1) * BLOCK_SIZE;
    float topY = y * BLOCK_SIZE + topOffset - 2.0f;
    float bottomY = topY - height;
    

    DrawCube3D(
        VGet(left, bottomY, front),
        VGet(right, topY, back),
        faceColor,
        edgeColor,
        TRUE
    );
}




void DrawGameMap()
{
    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(TRUE);

    for (int y = 0; y < 1; y++)
    {
        // 2026-07-16: 階段機能はいったん使わないため、描画も現在層だけに戻す。

        for (int z = 0; z < BLOCK_NUM_Z; z++)
        {
            for (int x = 0; x < BLOCK_NUM_X; x++)
            {
                if (GameFloorMap[y][z][x] >= 0)
                {
                    DrawGameFloorBlockBase(x, y, z, 0.0f, BLOCK_SIZE * 0.22f, GetGamePlacedDrawColor(GameFloorColorMap[y][z][x], GetColor(82, 72, 58)), GetColor(38, 32, 26));
                    DrawModelById(
                        GameFloorMap[y][z][x],
                        GetModelDrawPosition(FLOOR, x, y, z, GameFloorRot[y][z][x]),
                        GameFloorRot[y][z][x],
                        GameFloorColorMap[y][z][x]
                    );
                }

                if (GameWallMapA[y][z][x] >= 0)
                {
                    DrawLitModelById(
                        GameWallMapA[y][z][x],
                        GetModelDrawPosition(WALL, x, y, z, GameWallRotA[y][z][x]),
                        GameWallRotA[y][z][x],
                        GameWallColorMapA[y][z][x]
                    );
                }

                if (GameWallMapB[y][z][x] >= 0)
                {
                    DrawLitModelById(
                        GameWallMapB[y][z][x],
                        GetModelDrawPosition(WALL, x, y, z, GameWallRotB[y][z][x]),
                        GameWallRotB[y][z][x],
                        GameWallColorMapB[y][z][x]
                    );
                }

                if (GameCornerMap[y][z][x] >= 0)
                {
                    DrawLitModelById(
                        GameCornerMap[y][z][x],
                        GetModelDrawPosition(CORNER, x, y, z, GameCornerRot[y][z][x]),
                        GameCornerRot[y][z][x],
                        GameCornerColorMap[y][z][x]
                    );
                }

                if (GameDecoMap[y][z][x] >= 0)
                {
                    DrawModelById(
                        GameDecoMap[y][z][x],
                        GetModelDrawPosition(DECO, x, y, z, GameDecoRot[y][z][x]),
                        GameDecoRot[y][z][x],
                        GameDecoColorMap[y][z][x]
                    );

                    if (IsLowPlatformDecoId(GameDecoMap[y][z][x]))
                    {
                        // 2026-07-22: 段差6はモデルを描いた後に半ブロック箱を重ね、画像のような足場面を前面に出す。
                        DrawGameFloorBlockBase(x, y, z, BLOCK_SIZE * 0.5f, BLOCK_SIZE * 0.5f, GetGamePlacedDrawColor(GameDecoColorMap[y][z][x], GetColor(90, 80, 62)), GetColor(42, 35, 27));
                    }
                }
            }
        }
    }

    // 2026-07-22: プレイ画面左上に出していたMap/Start/Goal座標のデバッグ文字は提出用に表示しない。

}


#include "MapLoaderMiniMap.inl"

#pragma endregion


#pragma region ===== セル単位判定 =====




