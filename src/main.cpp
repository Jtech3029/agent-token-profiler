// Minimum-Phi line placement on a tree: pick at most k lines of an indented
// checklist (the root's own line counts) so that Phi, the sum of s(v)^2 over
// the picked lines with no picked children, is as small as possible.
//
// Usage:  ./token_profiler k [--raw | --greedy] [--compare] [--profile] < tree.txt
//   (default)  optimized DP, exact          (lib/dp.h)
//   --raw      raw O(m k^2) DP, exact       (lib/dp.h, deprecated)
//   --greedy   greedy heuristic, not exact  (lib/greedy.h)
//   --compare  also run a second method: raw vs optimized, or greedy vs optimized
//   --profile  also print per-node DP timing to stderr
//
// Input format: see lib/tree.h.
//
// Output (stdout): the picked lines in the input's format (same indentation
// and text). The root is shown; an expanded node [-] shows its children, and a
// node that is not expanded [ ] hides everything below it. In the DP modes
// each line ends with {dp T us}: the time to compute the DP for that node's
// whole subtree.
// Summary (stderr): the method, run times, the number of lines picked and the
// minimum Phi.
//
// Exit code: 0 ok, 1 bad usage or input, 2 the picked lines do not give the
// reported Phi, 3 --compare found a disagreement.

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "lib/dp.h"
#include "lib/greedy.h"
#include "lib/tree.h"

namespace {

enum class Method { OptimizedDp, RawDp, Greedy };

std::unique_ptr<Solver> makeSolver(Method method) {
    if (method == Method::Greedy) return std::make_unique<Greedy>();
    auto dp = std::make_unique<Dp>();
    if (method == Method::RawDp) {
        // Deliberate: --raw exists to cross-check the optimized DP.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
        dp->useRawDp();
#pragma GCC diagnostic pop
    }
    return dp;
}

void printUsage(const char* program) {
    std::cerr << "usage: " << program << " k [--raw | --greedy] [--compare] [--profile] < tree.txt\n"
              << "  (default)  optimized DP (exact)\n"
              << "  --raw      raw O(m k^2) DP (exact)\n"
              << "  --greedy   greedy heuristic (not exact)\n"
              << "  --compare  also run a second method and compare: raw vs optimized,\n"
              << "             or for --greedy, greedy vs the optimized DP\n"
              << "  --profile  per-node DP timing (DP modes only)\n";
}

using Clock = std::chrono::steady_clock;

double millisecondsBetween(Clock::time_point start, Clock::time_point end) {
    return std::chrono::duration<double, std::milli>(end - start).count();
}

// Runs the second method for --compare and reports on stderr. Greedy is
// compared with the optimized DP; raw and optimized with each other.
// Returns 3 on a disagreement, otherwise 0.
int compareWithOtherMethod(const Tree& tree, int totalLines, Method method,
                           int64 reportedPhi) {
    Method otherMethod = (method == Method::OptimizedDp) ? Method::RawDp : Method::OptimizedDp;
    std::unique_ptr<Solver> other = makeSolver(otherMethod);

    auto otherStart = Clock::now();
    int64 otherPhi = other->solve(tree, totalLines);
    auto otherEnd = Clock::now();
    bool otherConsistent = (tree.phi(other->pickedLines(tree)) == otherPhi);

    std::cerr << "compare: " << other->name() << " took "
              << millisecondsBetween(otherStart, otherEnd) << " ms, minimum Phi = " << otherPhi;
    if (!otherConsistent) {
        std::cerr << "  ERROR (its picked lines do not give its Phi)\n";
        return 3;
    }
    if (method == Method::Greedy) {
        if (reportedPhi == otherPhi) std::cerr << " (greedy is optimal here)\n";
        else std::cerr << " (greedy is " << std::setprecision(2)
                       << 100.0 * (reportedPhi - otherPhi) / otherPhi << "% above optimal)\n";
        if (reportedPhi < otherPhi) {  // impossible if the DP is right
            std::cerr << "error: greedy beat the exact DP\n";
            return 3;
        }
        return 0;
    }
    if (otherPhi == reportedPhi) {
        std::cerr << " (agrees)\n";
        return 0;
    }
    std::cerr << "  MISMATCH\n";
    return 3;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }
    int totalLines = std::atoi(argv[1]);
    if (totalLines < 1) {
        std::cerr << "k must be >= 1 (the root's own line counts)\n";
        return 1;
    }
    bool showProfile = false, useRaw = false, useGreedy = false, compareBoth = false;
    for (int i = 2; i < argc; i++) {
        std::string flag = argv[i];
        if (flag == "--profile") showProfile = true;
        else if (flag == "--raw") useRaw = true;
        else if (flag == "--greedy") useGreedy = true;
        else if (flag == "--compare") compareBoth = true;
        else { std::cerr << "unknown option " << flag << "\n"; return 1; }
    }
    if (useRaw && useGreedy) { std::cerr << "pick one of --raw and --greedy\n"; return 1; }
    Method method = useGreedy ? Method::Greedy : (useRaw ? Method::RawDp : Method::OptimizedDp);

    auto startTime = Clock::now();
    std::unique_ptr<Tree> tree;
    try {
        tree = std::make_unique<Tree>(Tree::parse(std::cin));
    } catch (const std::invalid_argument& error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
    auto parsedTime = Clock::now();

    // Run the chosen method, then read back the lines it picked.
    std::unique_ptr<Solver> solver = makeSolver(method);
    const Dp* dp = dynamic_cast<const Dp*>(solver.get());  // null for greedy
    auto solveStart = Clock::now();
    int64 reportedPhi = solver->solve(*tree, totalLines);
    auto solvedTime = Clock::now();
    Selection picked = solver->pickedLines(*tree);
    auto tracedTime = Clock::now();

    int linesUsed = (int)std::count(picked.begin(), picked.end(), true);
    int64 recomputedPhi = tree->phi(picked);

    // stdout: the checklist only. stderr: the summary and timings.
    if (dp) {
        std::vector<double> subtreeTime = dp->subtreeMicroseconds(*tree);
        tree->print(std::cout, picked, &subtreeTime);
    } else {
        tree->print(std::cout, picked);
    }
    const std::string methodName = solver->name();
    std::cerr << "method:       " << methodName
              << (solver->isExact() ? " (exact)" : " (heuristic)") << "\n";
    std::cerr << "lines picked: " << linesUsed << " of at most " << totalLines << "\n";
    std::cerr << (solver->isExact() ? "minimum Phi:  " : "Phi:          ") << reportedPhi << "\n";
    std::cerr << std::fixed << std::setprecision(3)
              << "time (m=" << tree->size() << ", k=" << totalLines << "):\n"
              << "  parse:      " << millisecondsBetween(startTime, parsedTime) << " ms\n"
              << "  " << methodName << ": " << millisecondsBetween(solveStart, solvedTime) << " ms\n";
    if (dp)
        std::cerr << "  trace back: " << millisecondsBetween(solvedTime, tracedTime) << " ms\n";
    std::cerr << "  total:      " << millisecondsBetween(startTime, tracedTime) << " ms\n";
    if (showProfile) {
        if (dp) dp->printProfile(std::cerr, *tree);
        else std::cerr << "(--profile applies to the DP modes only)\n";
    }

    int exitCode = 0;
    if (recomputedPhi != reportedPhi) {
        std::cerr << "error: picked lines give Phi = " << recomputedPhi
                  << ", but the method reported " << reportedPhi << "\n";
        exitCode = 2;
    }
    if (compareBoth) {
        int compareCode = compareWithOtherMethod(*tree, totalLines, method, reportedPhi);
        if (compareCode != 0) exitCode = compareCode;
    }
    return exitCode;
}
