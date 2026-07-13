#pragma once

#include <vector>
#include <random>

// 遗传算法：搜索最优的 PD 6 权重组合
class GA
{
public:
    // 个体：6个权重 + 适应度分数
    struct Individual
    {
        float weights[6];
        float fitness;
    };

    // 构造函数参数：
    //   popSize:      种群大小（建议 30）
    //   generations:  进化代数（建议 50）
    //   gamesPerEval: 每个体测评局数（建议 15）
    //   maxPieces:    每局最多落块数（建议 500）
    GA(int popSize = 30, int generations = 100,
        int gamesPerEval = 15, int maxPieces = 500);

    // 运行完整进化流程，返回最优个体
    Individual run();

    // 每代结束时的回调（可用于打印进度）
    // 参数：代数编号, 该代最优个体, 该代平均适应度
    // 设为 nullptr 则不回调
    void setOnGeneration(
        void (*callback)(int gen, const Individual& best, float avgFit));

private:
    int popSize;
    int generations;
    int gamesPerEval;
    int maxPieces;

    std::vector<Individual> population;
    std::mt19937 rng;

    // 各权重初始化范围（收窄，围绕已知合理的值）
    // PD 标准参考点：landingHeight~-10, rowsElim+30, rowTrans~-5, colTrans~-10, holes~-50, wells~-50
    static constexpr float RANGE_MIN[6] = {-20.0f,  15.0f, -15.0f, -20.0f, -70.0f, -70.0f};
    static constexpr float RANGE_MAX[6] = { -2.0f,  80.0f,  -2.0f,  -3.0f, -15.0f, -15.0f};

    // 初始化种群：随机生成 popSize 个个体
    void initPopulation();

    // 评估单个个体的适应度（同一代所有人共用相同 seeds）
    float evaluateFitness(const float w[6], const std::vector<unsigned int>& seeds);

    // 轮盘赌选择：适应度越高，被选中概率越大
    Individual selectParent();

    // 均匀交叉：每个基因随机选一个父本的
    Individual crossover(const Individual& a, const Individual& b);

    // 变异：10%概率对每个基因加 ±(range*5%) 的加法噪声
    void mutate(Individual& ind);

    // 单代进化
    void evolve();

    void (*onGeneration)(int gen, const Individual& best, float avgFit);
};
