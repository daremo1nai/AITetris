#include "TetrisSimulator.h"
#include <random>
#include <algorithm>

// 方块形状定义（与 Tetris.h Figures 和 AI.cpp SHAPES 完全一致）
static const int SHAPES[7][4] = {
    {5, 3, 1, 7}, // I
    {4, 5, 2, 7}, // S
    {4, 5, 3, 6}, // Z
    {5, 3, 4, 7}, // T
    {5, 3, 2, 7}, // L
    {5, 7, 3, 6}, // J
    {2, 3, 4, 5}, // O
};

TetrisSimulator::TetrisSimulator()
    : rng(std::random_device{}())
{
    reset();
}

void TetrisSimulator::setSeed(unsigned int seed)
{
    rng.seed(seed);
}

void TetrisSimulator::reset()
{
    // 清空棋盘（游戏坐标系：row 0=顶, row 23=底）
    for (int row = 0; row < FIELD_HEIGHT; row++)
        for (int col = 0; col < FIELD_WIDTH; col++)
            field[row][col] = 0;

    // 初始化 Bag7 状态（强制下次调用 nextPiece 时生成新袋）
    bagIndex = 7;

    score = 0;
    linesCleared = 0;
    piecesPlaced = 0;
}

// ──── Bag7：每 7 块随机排列，防重复 ────
int TetrisSimulator::nextPiece()
{
    if (bagIndex >= 7)
    {
        // 生成新袋 [0,1,2,3,4,5,6] 并打乱
        for (int i = 0; i < 7; i++)
            bagArray[i] = i;

        // Fisher-Yates 洗牌，使用成员 rng（可外部设定种子）
        for (int i = 6; i > 0; i--)
        {
            std::uniform_int_distribution<int> dist(0, i);
            int j = dist(rng);
            std::swap(bagArray[i], bagArray[j]);
        }
        bagIndex = 0;
    }
    return bagArray[bagIndex++];
}

// ──── 游戏结束判定：与 Tetris::isWin() 一致 ────
// 游戏坐标系：row 4 是可见区顶部，有方块即溢出
bool TetrisSimulator::isGameOver() const
{
    for (int col = 0; col < FIELD_WIDTH; col++)
    {
        if (field[4][col] != 0)
            return true;
    }
    return false;
}

// ──── 获取旋转后的方块坐标（游戏旋转公式，与 Tetris::rotateFunc 一致）────
std::vector<Vector2i> TetrisSimulator::getShape(int shapeNum, int rotation)
{
    std::vector<Vector2i> blocks(4);

    // 先将编码值转为坐标
    for (int i = 0; i < 4; i++)
    {
        blocks[i].x = SHAPES[shapeNum][i] % 2;
        blocks[i].y = SHAPES[shapeNum][i] / 2;
    }

    // 游戏旋转公式：newX = cx - (oldY - cy), newY = cy + (oldX - cx)
    // 顺时针旋转（屏幕坐标系 y 轴向下）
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

// ──── 硬降到底：模拟方块一直下落直到碰撞 ────
// 游戏物理：y++ 下落，碰撞条件 = below >= FIELD_HEIGHT || field[below][x] != 0
void TetrisSimulator::hardDrop(std::vector<Vector2i>& blocks)
{
    while (true)
    {
        for (int i = 0; i < 4; i++)
        {
            int below = blocks[i].y + 1;
            if (below >= FIELD_HEIGHT || field[below][blocks[i].x] != 0)
                return;
        }
        for (int i = 0; i < 4; i++)
            blocks[i].y++;
    }
}

// ──── 锁定 + 消行 + 下沉 ────
// 返回值：消灭的行数
// 压实逻辑与 Tetris::clearLine 一致：从底部向上扫描，满行丢弃，非满行下移
int TetrisSimulator::lockAndClear(const std::vector<Vector2i>& blocks)
{
    // 1. 把方块写入棋盘
    for (int i = 0; i < 4; i++)
    {
        field[blocks[i].y][blocks[i].x] = 1;
    }

    // 2. 消行 + 压实（与游戏 clearLine 一致）
    // writeRow 从底部开始，满行不复制（被丢弃），非满行复制到 writeRow 位置
    int writeRow = FIELD_HEIGHT - 1;
    int cleared = 0;

    for (int row = FIELD_HEIGHT - 1; row >= 0; row--)
    {
        bool full = true;
        for (int col = 0; col < FIELD_WIDTH; col++)
        {
            if (field[row][col] == 0)
            {
                full = false;
                break;
            }
        }

        if (full)
        {
            cleared++;
            // 满行不复制，writeRow 保持不变（下一非满行会覆盖此位置）
        }
        else
        {
            if (writeRow != row)
            {
                for (int col = 0; col < FIELD_WIDTH; col++)
                    field[writeRow][col] = field[row][col];
            }
            writeRow--;
        }
    }

    // 清空顶部剩余行（已被复制到下方）
    for (int row = writeRow; row >= 0; row--)
    {
        for (int col = 0; col < FIELD_WIDTH; col++)
            field[row][col] = 0;
    }

    return cleared;
}

// ──── 执行 AI 决策的完整流程 ────
bool TetrisSimulator::executeMove(AIMove move, int shapeNum)
{
    // 1. 获取旋转后的形状（游戏旋转公式）
    std::vector<Vector2i> blocks = getShape(shapeNum, move.rotation);

    // 2. 平移到目标列
    int minX = blocks[0].x;
    for (int i = 1; i < 4; i++)
        if (blocks[i].x < minX)
            minX = blocks[i].x;
    int dx = move.targetColumn - minX;
    for (int i = 0; i < 4; i++)
        blocks[i].x += dx;

    // 3. 边界检查
    for (int i = 0; i < 4; i++)
    {
        if (blocks[i].x < 0 || blocks[i].x >= FIELD_WIDTH)
            return false;
    }

    // 4. 硬降到底（游戏物理：y++ 下落）
    hardDrop(blocks);

    // 5. 锁定 + 消行
    int cleared = lockAndClear(blocks);
    linesCleared += cleared;

    // 6. 计分（和 checkLine 完全一致）
    switch (cleared)
    {
    case 1: score += 10;  break;
    case 2: score += 30;  break;
    case 3: score += 60;  break;
    case 4: score += 100; break;
    }

    piecesPlaced++;

    return true;
}

// ──── 跑一局完整游戏 ────
// 使用 getBestMoveGame（游戏坐标系原生决策），与真实游戏同一套代码路径
int TetrisSimulator::runGame(AI& ai, int maxPieces)
{
    reset();

    while (!isGameOver() && piecesPlaced < maxPieces)
    {
        int shapeNum = nextPiece();
        AIMove move = ai.getBestMoveGame(field, shapeNum);

        if (!executeMove(move, shapeNum))
            break;
    }

    return score;
}
