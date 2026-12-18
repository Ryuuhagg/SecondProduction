static bool MiniMapHasLocalWallEdge(int z, int x, int edge)
{
    if (!IsMapPosValid(0, z, x))
        return false;

    const int rot = edge & 3;
    if (GameWallMapA[0][z][x] >= 0 && GameWallRotA[0][z][x] == rot)
        return true;
    if (GameWallMapB[0][z][x] >= 0 && GameWallRotB[0][z][x] == rot)
        return true;
    return GameCollisionEdgeMap[0][z][x] >= 0 &&
           (GameCollisionEdgeMap[0][z][x] & GetCollisionEdgeBit(rot)) != 0;
}

static void RevealMiniMapAroundPlayer(VECTOR)
{
    for (int z = 0; z < BLOCK_NUM_Z; ++z)
        for (int x = 0; x < BLOCK_NUM_X; ++x)
            GameMiniMapVisited[0][z][x] = true;
}

static int MiniMapToScreenInt(float value)
{
    return static_cast<int>(value);
}

static int MiniMapPosX(int mapX, float cellSize, float cellX)
{
    return mapX + MiniMapToScreenInt(cellX * cellSize);
}

static int MiniMapPosY(int mapY, float cellSize, float cellZ)
{
    return mapY + MiniMapToScreenInt((BLOCK_NUM_Z - cellZ) * cellSize);
}

void DrawMiniMap(VECTOR playerPos, const std::vector<VECTOR>& enemyPositions,
                 const std::vector<VECTOR>& objectPositions)
{
    const int mapSize = 240;
    const int margin = 20;
    const int mapX = SCREEN_W - mapSize - margin;
    const int mapY = margin;
    const float cellSize = mapSize / static_cast<float>(BLOCK_NUM_X);

    RevealMiniMapAroundPlayer(playerPos);
    SetUseZBuffer3D(FALSE);
    SetWriteZBuffer3D(FALSE);

    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 180);
    DrawBox(mapX - 6, mapY - 6, mapX + mapSize + 6, mapY + mapSize + 28, GetColor(0, 0, 0), TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    DrawBox(mapX, mapY, mapX + mapSize, mapY + mapSize, GetColor(8, 12, 18), TRUE);
    DrawString(mapX + 8, mapY + mapSize + 5, "MINIMAP", GetColor(210, 220, 230));

    for (int z = 0; z < BLOCK_NUM_Z; ++z)
    {
        for (int x = 0; x < BLOCK_NUM_X; ++x)
        {
            if (!GameMiniMapVisited[0][z][x])
                continue;

            const int left = MiniMapPosX(mapX, cellSize, static_cast<float>(x));
            const int right = MiniMapPosX(mapX, cellSize, static_cast<float>(x + 1));
            const int top = MiniMapPosY(mapY, cellSize, static_cast<float>(z + 1));
            const int bottom = MiniMapPosY(mapY, cellSize, static_cast<float>(z));

            if (GameFloorMap[0][z][x] >= 0)
                DrawBox(left + 1, top + 1, right - 1, bottom - 1, GetColor(42, 58, 66), TRUE);
            if (GameCollisionMap[0][z][x] >= 0)
                DrawBox(left + 2, top + 2, right - 2, bottom - 2, GetColor(120, 55, 70), TRUE);

            if (MiniMapHasLocalWallEdge(z, x, 0))
                DrawLine(left, bottom, right, bottom, GetColor(120, 235, 255), 3);
            if (MiniMapHasLocalWallEdge(z, x, 1))
                DrawLine(right, top, right, bottom, GetColor(120, 235, 255), 3);
            if (MiniMapHasLocalWallEdge(z, x, 2))
                DrawLine(left, top, right, top, GetColor(120, 235, 255), 3);
            if (MiniMapHasLocalWallEdge(z, x, 3))
                DrawLine(left, top, left, bottom, GetColor(120, 235, 255), 3);

            if (GameCornerMap[0][z][x] >= 0)
            {
                if (GameCornerRot[0][z][x] % 2 == 0)
                    DrawLine(left + 2, bottom - 2, right - 2, top + 2, GetColor(120, 235, 255), 3);
                else
                    DrawLine(right - 2, bottom - 2, left + 2, top + 2, GetColor(120, 235, 255), 3);
            }
        }
    }

    const auto drawMarker = [&](int z, int x, int color)
    {
        if (!IsMapPosValid(0, z, x) || !GameMiniMapVisited[0][z][x])
            return;
        const int cx = MiniMapPosX(mapX, cellSize, x + 0.5f);
        const int cy = MiniMapPosY(mapY, cellSize, z + 0.5f);
        DrawCircle(cx, cy, 5, color, TRUE);
    };

    drawMarker(gameStartZ, gameStartX, GetColor(80, 180, 255));
    drawMarker(gameGoalZ, gameGoalX, GetColor(255, 220, 70));

    const float playerCellX = playerPos.x / BLOCK_SIZE;
    const float playerCellZ = playerPos.z / BLOCK_SIZE;
    const int playerX = MiniMapPosX(mapX, cellSize, playerCellX);
    const int playerY = MiniMapPosY(mapY, cellSize, playerCellZ);
    DrawCircle(playerX, playerY, 6, GetColor(80, 230, 255), TRUE);
    DrawCircle(playerX, playerY, 6, GetColor(255, 255, 255), FALSE);

    const auto drawEntityMarker = [&](const VECTOR& position, int color, int radius, bool square)
    {
        if (static_cast<int>(position.y / BLOCK_SIZE) != 0)
            return;
        const float cellX = position.x / BLOCK_SIZE;
        const float cellZ = position.z / BLOCK_SIZE;
        if (cellX < 0.0f || cellX >= BLOCK_NUM_X || cellZ < 0.0f || cellZ >= BLOCK_NUM_Z)
            return;
        const int cx = MiniMapPosX(mapX, cellSize, cellX);
        const int cy = MiniMapPosY(mapY, cellSize, cellZ);
        if (square)
        {
            DrawBox(cx - radius, cy - radius, cx + radius + 1, cy + radius + 1, color, TRUE);
            DrawBox(cx - radius, cy - radius, cx + radius + 1, cy + radius + 1, GetColor(255, 255, 255), FALSE);
        }
        else
        {
            DrawCircle(cx, cy, radius, color, TRUE);
            DrawCircle(cx, cy, radius, GetColor(255, 255, 255), FALSE);
        }
    };
    for (const auto& position : objectPositions)
        drawEntityMarker(position, GetColor(255, 195, 70), 4, true);
    for (const auto& position : enemyPositions)
        drawEntityMarker(position, GetColor(255, 65, 70), 5, false);

    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(TRUE);
}

void DrawMiniMap(VECTOR playerPos)
{
    const std::vector<VECTOR> noMarkers;
    DrawMiniMap(playerPos, noMarkers, noMarkers);
}
