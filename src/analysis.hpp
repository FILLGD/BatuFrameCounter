
#pragma once

#include <vector>
#include <cmath>
#include <algorithm>
#include <limits>
#include <cstddef>

namespace BatuAnalysis {

    constexpr double DEFAULT_TARGET_SECONDS = 86400.0;

    struct InputWindow {
        // Time from the beginning of the level.
        double timeSeconds = 0.0;

        // Measured window in the macro's selected TPS frames.
        double frames = 0.0;

        bool enabled = true;
    };

    struct Settings {
        // Must match the TPS used by the macro/window measurements.
        double tps = 240.0;

        // Time goal used by solvePrecision().
        double targetSeconds = DEFAULT_TARGET_SECONDS;

        // Extra time added to an attempt.
        double respawnTime = 0.0;
    };

    struct Result {
        double precision = 0.0;
        double successChance = 0.0;
        double expectedAttempts = 0.0;
        double expectedAttemptTime = 0.0;
        double expectedCompletionTime = 0.0;

        std::size_t countedInputs = 0;
        bool valid = false;
    };

    struct WindowStats {
        std::size_t total = 0;
        std::size_t zero = 0;
        std::size_t one = 0;
        std::size_t two = 0;
        std::size_t threeToFour = 0;
        std::size_t fiveToEight = 0;
        std::size_t nineToSixteen = 0;
        std::size_t seventeenToThirtyTwo = 0;
        std::size_t aboveThirtyTwo = 0;
    };

    inline bool validSettings(const Settings& settings) {
        return
            std::isfinite(settings.tps) &&
            std::isfinite(settings.targetSeconds) &&
            std::isfinite(settings.respawnTime) &&
            settings.tps > 0.0 &&
            settings.targetSeconds > 0.0 &&
            settings.respawnTime >= 0.0;
    }

    // Convert macro frames to seconds using the macro's own TPS.
    inline double framesToSeconds(
        double frames,
        double tps
    ) {
        if (
            !std::isfinite(frames) ||
            !std::isfinite(tps) ||
            frames < 0.0 ||
            tps <= 0.0
        ) {
            return 0.0;
        }

        return frames / tps;
    }

    // Probability of passing one symmetric frame window.
    // precision is the L multiplier used by the NaNDL-style model.
    inline double passProbability(
        double frames,
        double precision,
        double tps
    ) {
        if (
            !std::isfinite(frames) ||
            !std::isfinite(precision) ||
            !std::isfinite(tps) ||
            frames <= 0.0 ||
            precision <= 0.0 ||
            tps <= 0.0
        ) {
            return 0.0;
        }

        const double windowSeconds =
            framesToSeconds(frames, tps);

        const double sigma =
            0.5 * windowSeconds * precision;

        const double probability =
            std::erf(sigma / std::sqrt(2.0));

        return std::clamp(probability, 0.0, 1.0);
    }

    inline Result calculate(
        const std::vector<InputWindow>& inputs,
        double precision,
        const Settings& settings
    ) {
        Result out;

        if (
            inputs.empty() ||
            !validSettings(settings) ||
            !std::isfinite(precision) ||
            precision <= 0.0
        ) {
            return out;
        }

        std::vector<const InputWindow*> activeInputs;
        activeInputs.reserve(inputs.size());

        for (const auto& input : inputs) {
            if (!input.enabled)
                continue;

            if (
                !std::isfinite(input.frames) ||
                !std::isfinite(input.timeSeconds) ||
                input.frames <= 0.0 ||
                input.timeSeconds < 0.0
            ) {
                return out;
            }

            activeInputs.push_back(&input);
        }

        if (activeInputs.empty())
            return out;

        std::vector<double> probabilities;
        probabilities.reserve(activeInputs.size());

        double completionProbability = 1.0;

        for (const auto* input : activeInputs) {
            const double probability = passProbability(
                input->frames,
                precision,
                settings.tps
            );

            probabilities.push_back(probability);
            completionProbability *= probability;
        }

        // Expected duration of one attempt:
        // each failed input ends the attempt at its own timestamp;
        // a fully successful attempt ends at the final input.
        double expectedAttemptTime = 0.0;
        double reachProbability = 1.0;

        for (std::size_t i = 0; i < activeInputs.size(); ++i) {
            const double pass = probabilities[i];
            const double fail = 1.0 - pass;

            const double attemptEnd =
                activeInputs[i]->timeSeconds +
                settings.respawnTime;

            expectedAttemptTime +=
                reachProbability * fail * attemptEnd;

            reachProbability *= pass;
        }

        const double successfulAttemptEnd =
            activeInputs.back()->timeSeconds +
            settings.respawnTime;

        expectedAttemptTime +=
            completionProbability * successfulAttemptEnd;

        out.precision = precision;
        out.successChance = completionProbability;
        out.expectedAttemptTime = expectedAttemptTime;
        out.countedInputs = activeInputs.size();

        if (completionProbability > 0.0) {
            out.expectedAttempts =
                1.0 / completionProbability;

            out.expectedCompletionTime =
                expectedAttemptTime / completionProbability;
        }
        else {
            out.expectedAttempts =
                std::numeric_limits<double>::infinity();

            out.expectedCompletionTime =
                std::numeric_limits<double>::infinity();
        }

        out.valid = true;
        return out;
    }

    inline Result calculate(
        const std::vector<InputWindow>& inputs,
        double precision,
        double tps = 240.0,
        double respawnTime = 0.0
    ) {
        Settings settings;
        settings.tps = tps;
        settings.respawnTime = respawnTime;

        return calculate(inputs, precision, settings);
    }

    inline double solvePrecision(
        const std::vector<InputWindow>& inputs,
        const Settings& settings
    ) {
        if (
            inputs.empty() ||
            !validSettings(settings)
        ) {
            return 0.0;
        }

        double low = 0.0;
        double high = 1.0;

        // Find an upper bound that reaches the requested time.
        bool foundUpperBound = false;

        for (int i = 0; i < 100; ++i) {
            const Result result =
                calculate(inputs, high, settings);

            if (
                result.valid &&
                result.expectedCompletionTime <=
                    settings.targetSeconds
            ) {
                foundUpperBound = true;
                break;
            }

            high *= 2.0;

            if (!std::isfinite(high))
                return 0.0;
        }

        if (!foundUpperBound)
            return 0.0;

        // Binary search for the required precision.
        for (int i = 0; i < 100; ++i) {
            const double middle = (low + high) / 2.0;

            const Result result =
                calculate(inputs, middle, settings);

            if (!result.valid)
                return 0.0;

            if (
                result.expectedCompletionTime >
                settings.targetSeconds
            ) {
                low = middle;
            }
            else {
                high = middle;
            }
        }

        return (low + high) / 2.0;
    }

    inline double solvePrecision(
        const std::vector<InputWindow>& inputs,
        double targetSeconds = DEFAULT_TARGET_SECONDS,
        double tps = 240.0,
        double respawnTime = 0.0
    ) {
        Settings settings;
        settings.targetSeconds = targetSeconds;
        settings.tps = tps;
        settings.respawnTime = respawnTime;

        return solvePrecision(inputs, settings);
    }

    inline WindowStats countWindows(
        const std::vector<InputWindow>& inputs
    ) {
        WindowStats stats;

        for (const auto& input : inputs) {
            if (
                !input.enabled ||
                !std::isfinite(input.frames) ||
                input.frames < 0.0
            ) {
                continue;
            }

            ++stats.total;

            if (input.frames < 1.0)
                ++stats.zero;
            else if (input.frames < 2.0)
                ++stats.one;
            else if (input.frames < 3.0)
                ++stats.two;
            else if (input.frames < 5.0)
                ++stats.threeToFour;
            else if (input.frames < 9.0)
                ++stats.fiveToEight;
            else if (input.frames < 17.0)
                ++stats.nineToSixteen;
            else if (input.frames < 33.0)
                ++stats.seventeenToThirtyTwo;
            else
                ++stats.aboveThirtyTwo;
        }

        return stats;
    }
}
