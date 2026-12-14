#pragma once

#include <vector>
#include <cmath>

namespace SignalCoreLib {

// 有效值（均方根）：sqrt(Σx²/N)，空序列返回 0
class RmsCalculator {
public:
    static double compute(const std::vector<double>& samples) {
        if (samples.empty()) {
            return 0.0;
        }
        double sumSq = 0.0;
        for (double x : samples) {
            sumSq += x * x;
        }
        return std::sqrt(sumSq / static_cast<double>(samples.size()));
    }
};

} // namespace SignalCoreLib
