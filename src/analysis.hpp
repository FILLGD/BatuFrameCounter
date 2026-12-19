
#pragma once

#include <vector>
#include <cmath>
#include <algorithm>

namespace BatuAnalysis {

constexpr double TARGET_TPS = 2555.0;

struct InputWindow {
    double time;
    double frames;
};

struct Result {
    double precision = 0.0;
    double successChance = 0.0;
    double expectedAttempts = 0.0;
    double completionTime = 0.0;
    bool valid = false;
};

inline Result calculate(
    const std::vector<InputWindow>& windows,
    double precision = 1.0,
    double tps = TARGET_TPS
) {
    Result result;

    if (windows.empty() || precision <= 0.0 || tps <= 0.0)
        return result;

    double probability = 1.0;

    for (const auto& window : windows) {
        if (window.frames <= 0.0)
            return result;

        double sigma =
            0.5 * (window.frames / tps) * precision;

        double p = std::erf(sigma / std::sqrt(2.0));
        probability *= std::clamp(p, 0.0, 1.0);
    }

    result.precision = precision;
    result.successChance = probability;
    result.expectedAttempts = probability > 0.0
        ? 1.0 / probability
        : INFINITY;

    result.valid = true;
    return result;
}

}
