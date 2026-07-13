// ──── Program 2: GA 权重训练入口 ────
// 编译后运行 build/bin/ga_train.exe
// 训练完成后把输出最优权重写入 GA_weights.h 最后填入 Game.cpp 的 new AI(...)

#include "GA.h"
#include <iostream>
#include <iomanip>
#include <fstream>
#include <ctime>

int main()
{
    std::cout << "========================================" << std::endl;
    std::cout << "  Tetris AI - Genetic Algorithm Training" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "  Population:      30" << std::endl;
    std::cout << "  Generations:     30" << std::endl;
    std::cout << "  Games per eval:  15  (same seeds for all)" << std::endl;
    std::cout << "  Max pieces:      500" << std::endl;
    std::cout << "  Elite count:     5" << std::endl;
    std::cout << "  Seed: (-50,80,-2,-3,-60,-30)  + pieces×2 bonus" << std::endl;
    std::cout << "  Crossover:       uniform (50%)" << std::endl;
    std::cout << "  Mutation:        10%/gene, +-(range*5%) additive" << std::endl;
    std::cout << "----------------------------------------" << std::endl;

    time_t start = time(nullptr);

    GA ga(30,   // 种群大小
          10,   // 进化代数
          15,   // 每个体测评局数（同代固定种子公平比较）
          500); // 每局最多落块数

    GA::Individual best = ga.run();

    // ──── 自动写入 GA_weights.h ────
    const char* headerPath = "include/GA_weights.h";
    std::ofstream header(headerPath);
    if (header.is_open())
    {
        header << "#pragma once" << std::endl;
        header << "// ──── GA 训练自动生成 ────" << std::endl;
        header << "// 每次运行 ga_train.exe 后自动覆盖此文件" << std::endl;
        header << std::endl;
        const char* names[6] = {"GA_W1", "GA_W2", "GA_W3", "GA_W4", "GA_W5", "GA_W6"};
        const char* descs[6] = {
            "landing height", "rows eliminated", "row transitions",
            "column transitions", "holes", "well sums"
        };
        for (int i = 0; i < 6; i++)
        {
            header << "#define " << names[i] << "  "
                   << std::fixed << std::setprecision(2) << best.weights[i] << "f"
                   << "   // " << descs[i] << std::endl;
        }
        header.close();
        std::cout << "  >> Weights auto-saved to include/GA_weights.h" << std::endl;
        std::cout << "  >> Game.cpp already uses GA_W1..GA_W6 macros" << std::endl;
        std::cout << "  >> Just rebuild main.exe to apply new weights" << std::endl;
    }
    else
    {
        std::cout << "  Warning: Could not write " << headerPath << std::endl;
    }

    time_t end = time(nullptr);
    int elapsed = (int)(end - start);
    int minutes = elapsed / 60;
    int seconds = elapsed % 60;

    std::cout << "========================================" << std::endl;
    std::cout << "  TRAINING COMPLETE" << std::endl;
    std::cout << "  Time: " << minutes << "m " << seconds << "s" << std::endl;
    std::cout << "  Best fitness (avg score): " << (int)best.fitness << std::endl;
    std::cout << "  Best weights: ";
    for (int i = 0; i < 6; i++)
    {
        std::cout << std::fixed << std::setprecision(2) << best.weights[i] << "f";
        if (i < 5) std::cout << ", ";
    }
    std::cout << std::endl;
    std::cout << "========================================" << std::endl;

    return 0;
}
