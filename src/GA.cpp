#include "GA.h"
#include "AI.h"
#include "TetrisSimulator.h"
#include <algorithm>
#include <iostream>
#include <iomanip>

GA::GA(int popSize, int generations, int gamesPerEval, int maxPieces)
    : popSize(popSize),
      generations(generations),
      gamesPerEval(gamesPerEval),
      maxPieces(maxPieces),
      onGeneration(nullptr),
      rng(std::random_device{}())
{
}

// ──── 初始化种群 ────
// 个体0：用已知能玩的权重作为"种子"，给GA一个起点
// 个体1~29：在收窄范围内随机生成
void GA::initPopulation()
{
    population.resize(popSize);

    // 种子个体：w3/w4极小否则转换惩罚逼AI堆同一列
    population[0].weights[0] = -50.0f;   // landing height (逼分散)
    population[0].weights[1] =  80.0f;   // rows eliminated (重奖消行)
    population[0].weights[2] =  -2.0f;   // row transitions (轻微)
    population[0].weights[3] =  -3.0f;   // column transitions (轻微)
    population[0].weights[4] = -60.0f;   // holes
    population[0].weights[5] = -30.0f;   // well sums
    population[0].fitness = 0;

    // 其余个体在收窄范围内随机生成
    for (int i = 1; i < popSize; i++)
    {
        for (int g = 0; g < 6; g++)
        {
            std::uniform_real_distribution<float> dist(RANGE_MIN[g], RANGE_MAX[g]);
            population[i].weights[g] = dist(rng);
        }
        population[i].fitness = 0;
    }
}

// ──── 评估适应度：同一代所有人打完全相同的 gamesPerEval 局 ────
// 适应度 = 平均分 + 平均存活块数×2（没消行时也能区分好坏）
float GA::evaluateFitness(const float w[6], const std::vector<unsigned int>& seeds)
{
    AI ai(w[0], w[1], w[2], w[3], w[4], w[5]);
    TetrisSimulator sim;

    float totalScore = 0;
    float totalPieces = 0;
    for (int i = 0; i < gamesPerEval; i++)
    {
        sim.setSeed(seeds[i]);
        totalScore += sim.runGame(ai, maxPieces);
        totalPieces += sim.getPiecesPlaced();
    }
    return totalScore / gamesPerEval + totalPieces / gamesPerEval * 2.0f;
}

// ──── 轮盘赌选择：适应度越高，被选概率越大 ────
GA::Individual GA::selectParent()
{
    // 计算总适应度
    float total = 0;
    for (const auto& ind : population)
        total += ind.fitness;

    // 全零时均匀随机选
    if (total <= 0)
    {
        std::uniform_int_distribution<int> dist(0, popSize - 1);
        return population[dist(rng)];
    }

    std::uniform_real_distribution<float> dist(0, total);
    float r = dist(rng);
    float cumulative = 0;
    for (const auto& ind : population)
    {
        cumulative += ind.fitness;
        if (cumulative >= r)
            return ind;
    }
    return population.back();
}

// ──── 均匀交叉：每个基因 50% 概率来自父A或父B ────
GA::Individual GA::crossover(const Individual& a, const Individual& b)
{
    Individual child;
    std::uniform_real_distribution<float> coin(0, 1);

    for (int i = 0; i < 6; i++)
    {
        child.weights[i] = (coin(rng) < 0.5f) ? a.weights[i] : b.weights[i];
    }
    child.fitness = 0;
    return child;
}

// ──── 变异：10% 概率对每个基因加 ±(range×5%) 加法噪声 ────
void GA::mutate(Individual& ind)
{
    std::uniform_real_distribution<float> coin(0, 1);

    for (int i = 0; i < 6; i++)
    {
        if (coin(rng) < 0.10f)  // 每个基因 10% 概率变异
        {
            float range = RANGE_MAX[i] - RANGE_MIN[i];  // 如 w1: 29
            float noise = range * 0.05f;                 // 加减范围 5%
            std::uniform_real_distribution<float> disturb(-noise, noise);
            ind.weights[i] += disturb(rng);
        }
    }

    // 约束：w2（消行权重）必须为正
    if (ind.weights[1] < 0)
        ind.weights[1] = -ind.weights[1];
}

// ──── 单代进化 ────
// 关键改进：同代所有个体用同一组游戏种子，确保公平比较
void GA::evolve()
{
    // 1. 为该代生成固定的游戏种子（所有人打同样 15 局）
    std::vector<unsigned int> gameSeeds(gamesPerEval);
    for (int i = 0; i < gamesPerEval; i++)
        gameSeeds[i] = rng();

    // 2. 评估所有个体
    for (auto& ind : population)
    {
        ind.fitness = evaluateFitness(ind.weights, gameSeeds);
    }

    // 3. 按适应度降序排列
    std::sort(population.begin(), population.end(),
              [](const Individual& a, const Individual& b) {
                  return a.fitness > b.fitness;
              });

    // 4. 精英保留前 5 名，直接进下一代
    std::vector<Individual> nextGen;
    int eliteCount = std::min(5, popSize);
    for (int i = 0; i < eliteCount; i++)
        nextGen.push_back(population[i]);

    // 5. 交叉 + 变异填满下一代
    while ((int)nextGen.size() < popSize)
    {
        Individual child = crossover(selectParent(), selectParent());
        mutate(child);
        nextGen.push_back(child);
    }

    population = std::move(nextGen);
}

// ──── 运行完整进化 ────
GA::Individual GA::run()
{
    initPopulation();

    Individual bestEver;
    bestEver.fitness = -1;

    // 收集每代最优个体，最后用独立验证集重评
    std::vector<Individual> candidates;

    for (int gen = 0; gen < generations; gen++)
    {
        evolve();

        // 当前代最优 = population[0]（已在 evolve 中排序）
        Individual& best = population[0];

        // 更新历史最优
        if (best.fitness > bestEver.fitness)
            bestEver = best;

        // 保存候选（每代最优）
        candidates.push_back(best);

        // 计算平均适应度
        float avgFitness = 0;
        for (auto& ind : population)
            avgFitness += ind.fitness;
        avgFitness /= popSize;

        // 回调
        if (onGeneration)
            onGeneration(gen, best, avgFitness);

        // 默认打印进度
        std::cout << "Gen " << std::setw(3) << gen
                  << " | Best: " << std::setw(8) << (int)best.fitness
                  << " | Avg: " << std::setw(8) << (int)avgFitness
                  << " | Weights: ";
        for (int i = 0; i < 6; i++)
            std::cout << std::fixed << std::setprecision(2) << best.weights[i] << " ";
        std::cout << std::endl;
    }

    // ──── 最终验证：用一套独立的大样本种子重评所有候选 ────
    const int validationGames = 30;
    std::vector<unsigned int> valSeeds(validationGames);
    std::mt19937 valRng(std::random_device{}());
    for (int i = 0; i < validationGames; i++)
        valSeeds[i] = valRng();

    Individual validatedBest;
    validatedBest.fitness = -1;

    std::cout << "----------------------------------------" << std::endl;
    std::cout << "  Final validation (" << validationGames << " games, fresh seeds)" << std::endl;

    for (auto& cand : candidates)
    {
        float valFit = evaluateFitness(cand.weights, valSeeds);
        if (valFit > validatedBest.fitness)
        {
            validatedBest = cand;
            validatedBest.fitness = valFit;
        }
    }

    std::cout << "  Validation fitness: " << (int)validatedBest.fitness << std::endl;
    std::cout << "  Training fitness:   " << (int)bestEver.fitness << std::endl;

    return validatedBest;
}

void GA::setOnGeneration(void (*callback)(int, const Individual&, float))
{
    onGeneration = callback;
}
