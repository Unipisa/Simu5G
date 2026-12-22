#ifndef __SIMU5G_NTNCHECKER_H_
#define __SIMU5G_NTNCHECKER_H_

#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>

#include "inet/common/geometry/common/Coord.h"

namespace simu5g {
namespace ntntest {

// Compares values with their expected ones, and prints a verdict line for each and the totals.
class Checker
{
    int checks = 0;
    int failures = 0;

  public:
    void near(const std::string& what, double actual, double expected, double tolerance)
    {
        checks++;
        bool ok = std::abs(actual - expected) <= tolerance;    // false for NaN
        if (!ok)
            failures++;
        std::cout << (ok ? "ok: " : "FAILED: ") << what << std::setprecision(15) << " actual=" << actual
                  << " expected=" << expected << " tolerance=" << tolerance << std::endl;
    }

    void near(const std::string& what, const inet::Coord& actual, const inet::Coord& expected, double tolerance)
    {
        near(what + ".x", actual.x, expected.x, tolerance);
        near(what + ".y", actual.y, expected.y, tolerance);
        near(what + ".z", actual.z, expected.z, tolerance);
    }

    void summary() { std::cout << "checks=" << checks << " failures=" << failures << std::endl; }
};

} // namespace ntntest
} // namespace simu5g

#endif
