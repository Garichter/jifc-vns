#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace garden {

struct Sector {
    std::int64_t splendor;
    std::int64_t normal;
    std::int64_t additional;
};

struct Instance {
    int palace;
    std::int64_t capacity;
    std::vector<Sector> sectors;
    std::vector<std::vector<int>> adj;
};

struct Deadline {
    std::chrono::steady_clock::time_point start;
    double limit;

    double seconds() const {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    }
    bool expired() const { return seconds() >= limit; }
};

class Solution {
public:
    explicit Solution(const Instance& g)
        : g_(&g), inside_(g.sectors.size()), selectedNeighbors_(g.sectors.size()) {}

    const Instance& graph() const { return *g_; }
    bool contains(int v) const { return inside_[v]; }
    std::int64_t splendor() const { return splendor_; }
    const std::set<int>& selected() const { return selected_; }
    const std::set<int>& frontier() const { return frontier_; }

    std::pair<std::int64_t, std::int64_t> topTwoAdditional() const {
        if (additionalValues_.empty()) {
            return {0, 0};
        }
        auto it = additionalValues_.rbegin();
        std::int64_t first = it->first;
        ++it;
        std::int64_t second = (it == additionalValues_.rend()) ? 0 : it->first;
        return {first, second};
    }

    std::int64_t water() const {
        auto [first, second] = topTwoAdditional();
        return normalWater_ + first + second;
    }

    // Marginal cost of adding v, or nullopt if it exceeds the water slack.
    std::optional<std::int64_t> feasibleCost(int v, std::int64_t secondMax,
                                             std::int64_t slack) const {
        const Sector& s = g_->sectors[v];
        std::int64_t cost = s.normal + std::max(std::int64_t{0}, s.additional - secondMax);
        if (cost > slack) {
            return std::nullopt;
        }
        return cost;
    }

    void add(int v) {
        const Sector& s = g_->sectors[v];
        inside_[v] = true;
        selected_.insert(v);
        frontier_.erase(v);
        normalWater_ += s.normal;
        splendor_ += s.splendor;
        additionalValues_.emplace(s.additional, v);
        for (int u : g_->adj[v]) {
            if (++selectedNeighbors_[u] == 1 && !contains(u)) {
                frontier_.insert(u);
            }
        }
    }

    void remove(int v) {
        const Sector& s = g_->sectors[v];
        inside_[v] = false;
        selected_.erase(v);
        normalWater_ -= s.normal;
        splendor_ -= s.splendor;
        additionalValues_.erase({s.additional, v});
        if (selectedNeighbors_[v] > 0) {
            frontier_.insert(v);
        }
        for (int u : g_->adj[v]) {
            if (--selectedNeighbors_[u] == 0) {
                frontier_.erase(u);
            }
        }
    }

private:
    const Instance* g_;
    std::vector<bool> inside_;
    std::vector<int> selectedNeighbors_;
    std::set<int> selected_;
    std::set<int> frontier_;
    std::set<std::pair<std::int64_t, int>> additionalValues_;
    std::int64_t normalWater_ = 0;
    std::int64_t splendor_ = 0;
};

struct Result {
    std::optional<Solution> best;
    std::int64_t initialSplendor = 0;
    double seconds = 0;
    int cyclesWithoutImprovement = 0;
    std::uint64_t improvements = 0;
    const char* stopReason = "infeasible";
};

std::optional<Solution> buildGreedy(const Instance& g, const Deadline& deadline);
Result solveVns(const Instance& g, std::uint32_t seed, double limit, int kMax = 2);

} // namespace garden
