#include "jardim.hpp"

#include <algorithm>
#include <cstddef>
#include <random>
#include <tuple>
#include <utility>
#include <vector>

namespace garden {
namespace {

constexpr int maxPathSectors = 3;
constexpr std::size_t maxTargets = 20;
constexpr int maxCyclesWithoutImprovement = 100;

struct Swap {
    int out;
    int in;
};

// Iterative Tarjan DFS on the induced subgraph to find non-articulation sectors.
std::vector<int> removableSectors(const Solution& sol, const Deadline& deadline) {
    const Instance& g = sol.graph();
    std::size_t n = g.sectors.size();
    struct Frame {
        int v;
        int parent;
        std::size_t next = 0;
    };

    std::vector<int> discovery(n, -1), low(n);
    std::vector<bool> articulation(n, false);
    std::vector<Frame> stack{{g.palace, -1, 0}};
    discovery[g.palace] = low[g.palace] = 0;
    int order = 1;

    while (!stack.empty()) {
        if (deadline.expired()) {
            return {};
        }
        Frame& frame = stack.back();
        int v = frame.v;
        if (frame.next == g.adj[v].size()) {
            int parent = frame.parent;
            stack.pop_back();
            if (parent >= 0) {
                low[parent] = std::min(low[parent], low[v]);
                if (low[v] >= discovery[parent]) {
                    articulation[parent] = true;
                }
            }
            continue;
        }
        int u = g.adj[v][frame.next++];
        if (!sol.contains(u) || u == frame.parent) {
            continue;
        }
        if (discovery[u] < 0) {
            discovery[u] = low[u] = order++;
            stack.push_back({u, v, 0});
        } else {
            low[v] = std::min(low[v], discovery[u]);
        }
    }

    std::vector<int> sectors;
    for (int v : sol.selected()) {
        if (deadline.expired()) {
            return {};
        }
        if (v != g.palace && !articulation[v]) {
            sectors.push_back(v);
        }
    }
    return sectors;
}

bool improveAdd(Solution& sol, const Deadline& deadline) {
    const Instance& g = sol.graph();
    std::int64_t secondMax = sol.topTwoAdditional().second;
    std::int64_t slack = g.capacity - sol.water();

    for (int v : sol.frontier()) {
        if (deadline.expired()) {
            break;
        }
        if (g.sectors[v].splendor > 0 && sol.feasibleCost(v, secondMax, slack)) {
            sol.add(v);
            return true;
        }
    }
    return false;
}

// Iterates over feasible swaps (u out, v in). Stops early if visit(Swap) returns true.
template <typename Visitor>
void enumerateSwaps(Solution& sol, const Deadline& deadline, bool requireImprovement,
                    Visitor visit) {
    const Instance& g = sol.graph();
    for (int u : removableSectors(sol, deadline)) {
        if (deadline.expired()) {
            return;
        }
        sol.remove(u);
        std::int64_t secondMax = sol.topTwoAdditional().second;
        std::int64_t slack = g.capacity - sol.water();
        bool stop = false;

        for (int v : sol.frontier()) {
            if (deadline.expired()) {
                stop = true;
                break;
            }
            bool improves = !requireImprovement || g.sectors[v].splendor > g.sectors[u].splendor;
            if (v != u && improves && sol.feasibleCost(v, secondMax, slack) && visit(Swap{u, v})) {
                stop = true;
                break;
            }
        }
        sol.add(u);
        if (stop) {
            return;
        }
    }
}

bool improveSwap(Solution& sol, const Deadline& deadline) {
    std::optional<Swap> choice;
    enumerateSwaps(sol, deadline, true, [&](Swap sw) {
        choice = sw;
        return true;
    });
    if (!choice) {
        return false;
    }
    sol.remove(choice->out);
    sol.add(choice->in);
    return true;
}

bool improvePath(Solution& sol, const Deadline& deadline) {
    const Instance& g = sol.graph();
    std::size_t n = g.sectors.size();
    std::vector<int> distance(n, -1), parent(n, -1);
    std::vector<int> queue, targets;

    for (int v : sol.selected()) {
        if (deadline.expired()) {
            return false;
        }
        queue.push_back(v);
        distance[v] = 0;
    }
    for (std::size_t i = 0; i < queue.size(); ++i) {
        int u = queue[i];
        if (distance[u] == maxPathSectors) {
            break;
        }
        for (int v : g.adj[u]) {
            if (deadline.expired()) {
                return false;
            }
            if (distance[v] >= 0) {
                continue;
            }
            distance[v] = distance[u] + 1;
            parent[v] = u;
            queue.push_back(v);
            if (distance[v] >= 2 && g.sectors[v].splendor > 0) {
                targets.push_back(v);
            }
        }
    }

    auto end = targets.begin() + std::min(maxTargets, targets.size());
    std::partial_sort(targets.begin(), end, targets.end(), [&](int u, int v) {
        const Sector& a = g.sectors[u];
        const Sector& b = g.sectors[v];
        return std::tuple{-a.splendor, a.additional, a.normal, u} <
               std::tuple{-b.splendor, b.additional, b.normal, v};
    });

    for (auto it = targets.begin(); it != end; ++it) {
        if (deadline.expired()) {
            return false;
        }
        int path[maxPathSectors];
        int length = distance[*it];
        for (int v = *it, i = length - 1; i >= 0; --i) {
            path[i] = v;
            v = parent[v];
        }

        auto [first, second] = sol.topTwoAdditional();
        std::int64_t slack = g.capacity - sol.water();
        bool feasible = true;
        for (int i = 0; i < length; ++i) {
            int v = path[i];
            auto cost = sol.feasibleCost(v, second, slack);
            if (!cost) {
                feasible = false;
                break;
            }
            slack -= *cost;
            std::int64_t additional = g.sectors[v].additional;
            second = std::max(second, std::min(first, additional));
            first = std::max(first, additional);
        }
        if (feasible) {
            for (int i = 0; i < length; ++i) {
                sol.add(path[i]);
            }
            return true;
        }
    }
    return false;
}

void vnd(Solution& sol, const Deadline& deadline) {
    int j = 1;
    while (j <= 3 && !deadline.expired()) {
        bool improved = false;
        if (j == 1) {
            improved = improveAdd(sol, deadline);
        } else if (j == 2) {
            improved = improveSwap(sol, deadline);
        } else {
            improved = improvePath(sol, deadline);
        }
        j = improved ? 1 : j + 1;
    }
}

// Drop-and-add shaking: remove up to k safe sectors, then add up to k feasible frontier sectors.
bool shake(Solution& sol, int k, const Deadline& deadline, std::mt19937& rng) {
    const Instance& g = sol.graph();
    std::vector<int> removed;
    removed.reserve(static_cast<std::size_t>(k));

    for (int step = 0; step < k; ++step) {
        auto candidates = removableSectors(sol, deadline);
        if (candidates.empty() || deadline.expired()) {
            break;
        }
        std::uniform_int_distribution<std::size_t> pick(0, candidates.size() - 1);
        int u = candidates[pick(rng)];
        sol.remove(u);
        removed.push_back(u);
    }
    if (removed.empty() || deadline.expired()) {
        return false;
    }

    for (int step = 0; step < k; ++step) {
        if (deadline.expired()) {
            return false;
        }
        std::int64_t secondMax = sol.topTwoAdditional().second;
        std::int64_t slack = g.capacity - sol.water();
        std::vector<int> feasible;

        for (int v : sol.frontier()) {
            if (deadline.expired()) {
                return false;
            }
            bool wasRemoved = std::find(removed.begin(), removed.end(), v) != removed.end();
            if (!wasRemoved && sol.feasibleCost(v, secondMax, slack)) {
                feasible.push_back(v);
            }
        }
        if (feasible.empty()) {
            break;
        }
        std::uniform_int_distribution<std::size_t> pick(0, feasible.size() - 1);
        sol.add(feasible[pick(rng)]);
    }
    return !deadline.expired();
}

} // namespace

Result solveVns(const Instance& g, std::uint32_t seed, double limit, int kMax) {
    Deadline deadline{std::chrono::steady_clock::now(), limit};
    std::mt19937 rng(seed);
    Result res;
    res.best = buildGreedy(g, deadline);
    if (!res.best) {
        res.seconds = deadline.seconds();
        return res;
    }

    Solution& best = *res.best;
    res.initialSplendor = best.splendor();
    vnd(best, deadline);

    int k = 1;
    while (!deadline.expired() && res.cyclesWithoutImprovement < maxCyclesWithoutImprovement) {
        Solution attempt = best;
        if (shake(attempt, k, deadline, rng)) {
            vnd(attempt, deadline);
            if (attempt.splendor() > best.splendor()) {
                best = std::move(attempt);
                ++res.improvements;
                res.cyclesWithoutImprovement = 0;
                k = 1;
                continue;
            }
        }
        if (deadline.expired()) {
            break;
        }
        if (++k > kMax) {
            k = 1;
            ++res.cyclesWithoutImprovement;
        }
    }

    res.stopReason =
        (res.cyclesWithoutImprovement == maxCyclesWithoutImprovement) ? "stagnation" : "time";
    res.seconds = deadline.seconds();
    return res;
}

} // namespace garden
