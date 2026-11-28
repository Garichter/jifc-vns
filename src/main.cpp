#include "jardim.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace {
using garden::Instance;
using garden::Result;
using garden::Sector;

Instance readInstance(std::istream& input) {
    int n, m, palace;
    std::int64_t capacity;
    input >> n >> m >> palace >> capacity;

    Instance g{palace - 1, capacity, std::vector<Sector>(n),
               std::vector<std::vector<int>>(n)};
    for (Sector& s : g.sectors) {
        input >> s.splendor >> s.normal >> s.additional;
    }
    for (int i = 0; i < m; ++i) {
        int u, v;
        input >> u >> v;
        g.adj[u - 1].push_back(v - 1);
        g.adj[v - 1].push_back(u - 1);
    }
    for (auto& neighbors : g.adj) {
        std::sort(neighbors.begin(), neighbors.end());
    }
    return g;
}

double defaultTimeLimit(std::size_t n) {
    if (n <= 100) {
        return 60.0;
    }
    return n <= 1000 ? 180.0 : 600.0;
}

std::string formatRow(std::uint32_t seed, double limit, const Result& r) {
    std::ostringstream out;
    out << std::setprecision(9) << seed << ',' << limit << ',' << r.seconds << ','
        << r.stopReason << ',' << r.cyclesWithoutImprovement << ',' << r.improvements << ',';
    if (r.best) {
        out << r.initialSplendor << ',' << r.best->splendor() << ',' << r.best->water() << ','
            << r.best->selected().size() << ',';
        const char* sep = "";
        for (int v : r.best->selected()) {
            out << sep << v + 1;
            sep = " ";
        }
    } else {
        out << ",,,,";
    }
    out << '\n';
    return out.str();
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr
            << "Usage: garden output_file [--seed N] [--time SECONDS] [--kmax K] < instance.dat\n";
        return 1;
    }

    std::string outputPath = argv[1];
    std::optional<std::uint32_t> seed;
    std::optional<double> limit;
    int kMax = 2;

    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--seed" && i + 1 < argc) {
            seed = static_cast<std::uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--time" && i + 1 < argc) {
            limit = std::stod(argv[++i]);
        } else if (arg == "--kmax" && i + 1 < argc) {
            kMax = std::max(1, std::stoi(argv[++i]));
        }
    }

    Instance g = readInstance(std::cin);
    double seconds = limit.value_or(defaultTimeLimit(g.sectors.size()));
    std::uint32_t firstSeed = seed.value_or(42);
    int runs = seed ? 1 : 10;

    std::ofstream output(outputPath);
    const char* header =
        "seed,limit_s,time_s,stop_reason,cycles_without_improvement,"
        "vns_improvements,initial_splendor,splendor,robust_water,num_sectors,sectors\n";
    std::cout << header;
    output << header;

    for (int i = 0; i < runs; ++i) {
        std::uint32_t currentSeed = firstSeed + static_cast<std::uint32_t>(i);
        std::string row =
            formatRow(currentSeed, seconds, garden::solveVns(g, currentSeed, seconds, kMax));
        std::cout << row << std::flush;
        output << row << std::flush;
    }
    return 0;
}
