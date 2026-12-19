
#pragma once

#include <vector>
#include <cmath>
#include <algorithm>
#include <limits>

namespace BatuAnalysis {

constexpr double TARGET_TPS = 2555.0;
constexpr double TARGET_TIME = 86400.0;

struct InputWindow {
    double timeSeconds = 0.0;
    double frames = 0.0;
};

struct Result {
    double precision = 0.0;
    double successChance = 0.0;
    double expectedAttempts = 0.0;
    double expectedAttemptTime = 0.0;
    double expectedCompletionTime = 0.0;
    bool valid = false;
};

inline double passProbability(
    double frames,
    double precision,
    double tps
) {
    if (frames <= 0.0)
        return 0.0;

    double window = frames / tps;
    double sigma = 0.5 * window * precision;

    return std::erf(
        sigma / std::sqrt(2.0)
    );
}

inline Result calculate(
    const std::vector<InputWindow>& inputs,
    double precision,
    double tps = TARGET_TPS,
    double respawnTime = 0.0
) {
    Result out;

    if (inputs.empty() || precision <= 0.0 ||
        tps <= 0.0 || respawnTime < 0.0)
        return out;

    double completionProbability = 1.0;
    double expectedAttemptTime = 0.0;

    std::vector<double> probabilities;

    for (const auto& input : inputs) {
        if (input.frames <= 0.0 ||
            input.timeSeconds < 0.0)
            return out;

        double p = std::clamp(
            passProbability(input.frames, precision, tps),
            0.0,
            1.0
        );

        probabilities.push_back(p);
        completionProbability *= p;
    }

    for (size_t i = 0; i < inputs.size(); ++i) {
        double reach = 1.0;

        for (size_t j = 0; j < i; ++j)
            reach *= probabilities[j];

        double fail = 1.0 - probabilities[i];

        double time =
            inputs[i].timeSeconds + respawnTime;

        expectedAttemptTime +=
            time * reach * fail;
    }

    double finalTime =
        inputs.back().timeSeconds + respawnTime;

    expectedAttemptTime +=
        finalTime * completionProbability;

    out.precision = precision;
    out.successChance = completionProbability;
    out.expectedAttemptTime = expectedAttemptTime;

    out.expectedAttempts =
        completionProbability > 0.0
        ? 1.0 / completionProbability
        : std::numeric_limits<double>::infinity();

    out.expectedCompletionTime =
        completionProbability > 0.0
        ? expectedAttemptTime / completionProbability
        : std::numeric_limits<double>::infinity();

    out.valid = true;
    return out;
}

inline double solvePrecision(
    const std::vector<InputWindow>& inputs,
    double targetTime = TARGET_TIME,
    double tps = TARGET_TPS,
    double respawnTime = 0.0
) {
    if (inputs.empty() || targetTime <= 0.0)
        return 0.0;

    double low = 0.0;
    double high = 1.0;

    for (int i = 0; i < 80; ++i) {
        auto result = calculate(
            inputs, high, tps, respawnTime
        );

        if (result.valid &&
            result.expectedCompletionTime <= targetTime)
            break;

        high *= 2.0;

        if (high > 1e12)
            return 0.0;
    }

    for (int i = 0; i < 100; ++i) {
        double mid = (low + high) / 2.0;

        auto result = calculate(
            inputs, mid, tps, respawnTime
        );

        if (!result.valid)
            return 0.0;

        if (result.expectedCompletionTime > targetTime)
            low = mid;
        else
            high = mid;
    }

    return (low + high) / 2.0;
}

}
