#include "jardim.hpp"

#include <algorithm>
#include <tuple>

namespace garden {
namespace {

// Compares fractions a/b and c/d without 64-bit integer overflow.
int compareFractions(std::int64_t a, std::int64_t b, std::int64_t c, std::int64_t d) {
    int sign = 1;
    while (true) {
        std::int64_t quotientA = a / b;
        std::int64_t quotientB = c / d;
        if (quotientA != quotientB) {
            return quotientA > quotientB ? sign : -sign;
        }
        std::int64_t r = a % b;
        std::int64_t s = c % d;
        if (r == 0 || s == 0) {
            return r == s ? 0 : (r == 0 ? -sign : sign);
        }
        a = b;
        b = r;
        c = d;
        d = s;
        sign = -sign;
    }
}

bool prefersGreedy(const Instance& g, int v, std::int64_t cost, int best, std::int64_t bestCost) {
    const Sector& s = g.sectors[v];
    const Sector& other = g.sectors[best];
    bool infinite = (cost == 0 && s.splendor > 0);
    bool otherInfinite = (bestCost == 0 && other.splendor > 0);
    if (infinite != otherInfinite) {
        return infinite;
    }
    if (!infinite) {
        int cmp = compareFractions(s.splendor, std::max(std::int64_t{1}, cost),
                                   other.splendor, std::max(std::int64_t{1}, bestCost));
        if (cmp != 0) {
            return cmp > 0;
        }
    }
    return std::tuple{-s.splendor, cost, s.additional, v} <
           std::tuple{-other.splendor, bestCost, other.additional, best};
}

} // namespace

std::optional<Solution> buildGreedy(const Instance& g, const Deadline& deadline) {
    Solution sol(g);
    if (!sol.feasibleCost(g.palace, 0, g.capacity)) {
        return std::nullopt;
    }
    sol.add(g.palace);

    while (!deadline.expired()) {
        std::int64_t secondMax = sol.topTwoAdditional().second;
        std::int64_t slack = g.capacity - sol.water();
        int best = -1;
        std::int64_t bestCost = 0;

        for (int v : sol.frontier()) {
            if (deadline.expired()) {
                return sol;
            }
            auto cost = sol.feasibleCost(v, secondMax, slack);
            if (cost && (best < 0 || prefersGreedy(g, v, *cost, best, bestCost))) {
                best = v;
                bestCost = *cost;
            }
        }
        if (best < 0) {
            break;
        }
        sol.add(best);
    }
    return sol;
}

} // namespace garden
