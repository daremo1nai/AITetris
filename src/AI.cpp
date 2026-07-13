#include "AI.h"
#include <algorithm>


// 七种方块的形状定义（与 Tetris.h 中的 Figures 一致）
// 每个值映射到 2×4 网格：x = value % 2, y = value / 2
static const int SHAPES[7][4] =
{
    {5, 3, 1, 7}, // I
    {4, 5, 2, 7}, // S
    {4, 5, 3, 6}, // Z
    {5, 3, 4, 7}, // T
    {5, 3, 2, 7}, // L
    {5, 7, 3, 6}, // J
    {2, 3, 4, 5}, // O
};


//定义构造函数
AI::AI(float w1, float w2, float w3, float w4, float w5, float w6)
{
    weight1 = w1;
    weight2 = w2;
    weight3 = w3;
    weight4 = w4;
    weight5 = w5;
    weight6 = w6;
}

// ──── 游戏坐标系版本的旋转（与 Tetris::rotateFunc 公式一致）────
std::vector<Vector2i> AI::getGameShape(int shape, int rotation)
{
    std::vector<Vector2i> blocks(4);
    for (int i = 0; i < 4; i++)
    {
        blocks[i].x = SHAPES[shape][i] % 2;
        blocks[i].y = SHAPES[shape][i] / 2;
    }
    // 游戏旋转公式：newX = center.x - (oldY - center.y), newY = center.y + (oldX - center.x)
    for (int r = 0; r < rotation; r++)
    {
        Vector2i center = blocks[0];
        for (int i = 0; i < 4; i++)
        {
            int oldX = blocks[i].x;
            int oldY = blocks[i].y;
            blocks[i].x = center.x - (oldY - center.y);
            blocks[i].y = center.y + (oldX - center.x);
        }
    }
    return blocks;
}

// ──── 游戏坐标系模拟下落 ────
int AI::simulateGameDrop(const int field[FIELD_HEIGHT][FIELD_WIDTH], int shape, int rotation, int column, int tempField[FIELD_HEIGHT][FIELD_WIDTH])
{
    // 1. 复制场地
    for (int r = 0; r < FIELD_HEIGHT; r++)
        for (int c = 0; c < FIELD_WIDTH; c++)
            tempField[r][c] = field[r][c];

    // 2. 获取游戏坐标系旋转形状
    std::vector<Vector2i> blocks = getGameShape(shape, rotation);

    // 3. 平移到目标列
    int minX = blocks[0].x;
    for (int i = 1; i < 4; i++)
        if (blocks[i].x < minX) minX = blocks[i].x;
    int dx = column - minX;
    for (int i = 0; i < 4; i++)
        blocks[i].x += dx;

    // 4. 下落：游戏物理 y++（增加行号=往下落）
    while (true)
    {
        bool canFall = true;
        for (int i = 0; i < 4; i++)
        {
            int below = blocks[i].y + 1;
            if (below >= FIELD_HEIGHT || tempField[below][blocks[i].x] != 0)
            {
                canFall = false;
                break;
            }
        }
        if (!canFall) break;
        for (int i = 0; i < 4; i++)
            blocks[i].y++;
    }

    // 5. 边界检查
    for (int i = 0; i < 4; i++)
    {
        if (blocks[i].x < 0 || blocks[i].x >= FIELD_WIDTH || blocks[i].y >= FIELD_HEIGHT)
            return -1;  // 无效落点
    }

    // 6. 锁定到临时场地
    for (int i = 0; i < 4; i++)
        tempField[blocks[i].y][blocks[i].x] = 1;

    // 7. 返回落底后的最高点（最小Y，游戏坐标中越小越靠近顶部）
    int highestY = blocks[0].y;
    for (int i = 1; i < 4; i++)
        if (blocks[i].y < highestY) highestY = blocks[i].y;
    return highestY;
}

// ──── 游戏坐标系原生决策 ────
// 旋转用游戏公式，下落用游戏物理，6个特征全部内联计算
// 训练(GET)和实战(Game)共用此函数，确保决策一致
AIMove AI::getBestMoveGame(const int field[FIELD_HEIGHT][FIELD_WIDTH], int currentShapeNum)
{
    AIMove bestMove;
    bestMove.rotation = 0;
    bestMove.targetColumn = FIELD_WIDTH / 2;
    bestMove.hardDrop = true;
    bestMove.useHold = false;
    float bestScore = -999999.0f;

    for (int rot = 0; rot < 4; rot++)
    {
        std::vector<Vector2i> shape = getGameShape(currentShapeNum, rot);

        // 跳过重复旋转
        if (rot > 0)
        {
            std::vector<Vector2i> prevShape = getGameShape(currentShapeNum, rot - 1);
            bool same = true;
            for (int i = 0; i < 4; i++)
                if (shape[i].x != prevShape[i].x || shape[i].y != prevShape[i].y)
                    { same = false; break; }
            if (same) continue;
        }

        int minX = shape[0].x, maxX = shape[0].x;
        for (int i = 1; i < 4; i++)
        {
            if (shape[i].x < minX) minX = shape[i].x;
            if (shape[i].x > maxX) maxX = shape[i].x;
        }

        for (int col = 0; col < FIELD_WIDTH - (maxX - minX); col++)
        {
            int tempField[FIELD_HEIGHT][FIELD_WIDTH];
            int highestY = simulateGameDrop(field, currentShapeNum, rot, col, tempField);
            if (highestY < 0) continue;  // 无效落点

            // ─── 在 tempField 上计算6个特征（游戏坐标系）───

            // 1. 下落高度：距底部距离 = FIELD_HEIGHT - 1 - 最低点
            int lowestY = highestY;
            for (int r = 0; r < FIELD_HEIGHT; r++)
                for (int c = 0; c < FIELD_WIDTH; c++)
                    if (tempField[r][c] != 0 && r > lowestY)
                        lowestY = r;
            int landingHeight = FIELD_HEIGHT - 1 - lowestY;  // 小=靠近底部=好

            // 2. 消行数（含压实）
            int linesCleared = 0;
            for (int r = 0; r < FIELD_HEIGHT; r++)
            {
                bool full = true;
                for (int c = 0; c < FIELD_WIDTH; c++)
                    if (tempField[r][c] == 0) { full = false; break; }
                if (full) { linesCleared++; }
            }
            int rowsEliminated = linesCleared;

            // 压实（游戏坐标系：从底部 row 23 向下扫描，非满行下移）
            if (linesCleared > 0)
            {
                for (int r = 0; r < FIELD_HEIGHT; r++)
                {
                    bool full = true;
                    for (int c = 0; c < FIELD_WIDTH; c++)
                        if (tempField[r][c] == 0) { full = false; break; }
                    if (full)
                        for (int c = 0; c < FIELD_WIDTH; c++)
                            tempField[r][c] = 0;
                }
                int writeRow = FIELD_HEIGHT - 1;
                for (int r = FIELD_HEIGHT - 1; r >= 0; r--)
                {
                    bool empty = true;
                    for (int c = 0; c < FIELD_WIDTH; c++)
                        if (tempField[r][c] != 0) { empty = false; break; }
                    if (!empty)
                    {
                        if (writeRow != r)
                        {
                            for (int c = 0; c < FIELD_WIDTH; c++)
                            {
                                tempField[writeRow][c] = tempField[r][c];
                                tempField[r][c] = 0;
                            }
                        }
                        writeRow--;
                    }
                }
            }

            // 3. 行变换（左→右扫描，虚拟左右墙）
            int rowTrans = 0;
            for (int r = 0; r < FIELD_HEIGHT; r++)
            {
                int prev = 1;
                for (int c = 0; c < FIELD_WIDTH; c++)
                {
                    int cur = (tempField[r][c] != 0) ? 1 : 0;
                    if (cur != prev) { rowTrans++; prev = cur; }
                }
                if (prev == 0) rowTrans++;
            }

            // 4. 列变换（游戏坐标系：从顶部 row 0 向底部扫描，虚拟顶墙）
            int colTrans = 0;
            for (int c = 0; c < FIELD_WIDTH; c++)
            {
                int prev = 1;
                for (int r = 0; r < FIELD_HEIGHT; r++)
                {
                    int cur = (tempField[r][c] != 0) ? 1 : 0;
                    if (cur != prev) { colTrans++; prev = cur; }
                }
                if (prev == 0) colTrans++;
            }

            // 5. 空洞数（游戏坐标系：从顶部 row 0 向底部扫描）
            int holes = 0;
            for (int c = 0; c < FIELD_WIDTH; c++)
            {
                bool hasBlock = false;
                for (int r = 0; r < FIELD_HEIGHT; r++)
                {
                    if (tempField[r][c] != 0)
                        hasBlock = true;
                    else if (hasBlock)
                        holes++;
                }
            }

            // 6. 井深和（游戏坐标系：高度从底部算）
            int heights[FIELD_WIDTH] = {0};
            for (int c = 0; c < FIELD_WIDTH; c++)
            {
                for (int r = 0; r < FIELD_HEIGHT; r++)
                {
                    if (tempField[r][c] != 0)
                    {
                        heights[c] = FIELD_HEIGHT - r;
                        break;
                    }
                }
            }
            int wellSum = 0;
            for (int c = 0; c < FIELD_WIDTH; c++)
            {
                int well;
                if (c == 0)
                    well = heights[1] - heights[c];
                else if (c == FIELD_WIDTH - 1)
                    well = heights[c - 1] - heights[c];
                else
                    well = std::min(heights[c - 1], heights[c + 1]) - heights[c];
                if (well > 0) wellSum += well;
            }

            // ─── 评分 ───
            float score = weight1 * landingHeight
                        + weight2 * rowsEliminated
                        + weight3 * rowTrans
                        + weight4 * colTrans
                        + weight5 * holes
                        + weight6 * wellSum;

            if (score > bestScore)
            {
                bestScore = score;
                bestMove.rotation = rot;
                bestMove.targetColumn = col;
            }
        }
    }

    return bestMove;
}
