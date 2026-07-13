#pragma once
#include "Tetris.h"
#include <vector>

//AI operation after calculation
struct AIMove
{
    int rotation;     // 旋转次数 0-3
    int targetColumn; // 目标列号：形状最左格要放到的列 (0-9)
    bool hardDrop;    // true or false
    bool useHold;     // true or false
};

class AI
{
public:
    //constructor 6 parmeters 构造函数 6个参数
    AI(float w1, float w2, float w3, float w4, float w5, float w6);

    // 游戏坐标系原生决策 (row 0=顶部, y++下落) — 用于实际游戏与模拟器
    AIMove getBestMoveGame(const int field[FIELD_HEIGHT][FIELD_WIDTH], int currentShapeNum);

private:
    //PD权重参数
    float weight1, weight2, weight3, weight4, weight5, weight6;

    // 游戏坐标系版本：旋转公式与游戏 rotateFunc 一致
    std::vector<Vector2i> getGameShape(int shape, int rotation);

    // 游戏坐标系版本：模拟下落，返回落底后最高点Y（游戏坐标）
    int simulateGameDrop(const int field[FIELD_HEIGHT][FIELD_WIDTH], int shape, int rotation, int column, int tempField[FIELD_HEIGHT][FIELD_WIDTH]);
};
