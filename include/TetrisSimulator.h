#pragma once

#include "AI.h"
#include <random>

// 纯逻辑模拟器，无渲染、无输入、无动画
// 用于遗传算法快速跑几千局游戏
// ──── 游戏坐标系（row 0=顶部, row 23=底部, y++下落）────
// 物理逻辑与 Tetris 类一致，使用 getBestMoveGame 决策
class TetrisSimulator
{
public:
    TetrisSimulator();

    // 设置随机种子（同代个体用相同种子保证公平比较）
    void setSeed(unsigned int seed);

    // 重置为一局新游戏
    void reset();

    // 用给定的 AI 跑一局完整游戏，返回最终得分
    // maxPieces: 最多落多少块（防止完美AI无限循环）
    int runGame(AI& ai, int maxPieces = 500);

    int getScore() const { return score; }
    int getLinesCleared() const { return linesCleared; }
    int getPiecesPlaced() const { return piecesPlaced; }

private:
    // 棋盘（和真实游戏完全一致的尺寸）
    int field[FIELD_HEIGHT][FIELD_WIDTH];

    // 随机数生成器（可外部设定种子）
    std::mt19937 rng;

    // Bag7 状态
    int bagArray[7];
    int bagIndex;

    // 当前分数、消行数、落块数
    int score;
    int linesCleared;
    int piecesPlaced;

    // Bag7 抽下一个方块编号 (0-6)
    int nextPiece();

    // 游戏结束判定：检查 row 4（可见区顶部），与 Tetris::isWin 一致
    bool isGameOver() const;

    // 获取方块旋转后的形状（游戏旋转公式，与 AI::getGameShape / Tetris::rotateFunc 一致）
    std::vector<Vector2i> getShape(int shapeNum, int rotation);

    // 把方块硬降到底（游戏物理：y++下落），blocks 会被修改为落地后的坐标
    void hardDrop(std::vector<Vector2i>& blocks);

    // 把方块写入棋盘 → 消行 → 下沉，返回此次消灭的行数
    int lockAndClear(const std::vector<Vector2i>& blocks);

    // 执行 AI 决策的完整流程：旋转→平移→硬降→锁定→消行
    // 返回 true 表示执行成功
    bool executeMove(AIMove move, int shapeNum);
};
