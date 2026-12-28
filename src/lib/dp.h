// The exact DP for minimum-Phi line placement.
//
//   f(v, b)  = minCost[v][b]: the minimum Phi over v's subtree using at most
//              b lines below v (v's own line is not counted).
//   Answer   = f(root, k - 1), since the root's own line counts toward the k.
//
// For a node v with children u_1..u_d (c(v) = d):
//   f(v, b)  = s(v)^2                                  if b < c(v) or v is a leaf
//            = min( s(v)^2, g_d(b - c(v)) )            otherwise
// where splitting v spends one line on each child, and g_t splits the
// remaining budget over the first t children:
//   g_0(b)   = 0
//   g_t(b)   = min_{0 <= a <= b} [ g_{t-1}(b - a) + f(u_t, a) ]
//
// Optimization (size cap, no pruning):
// - A subtree with d descendants can use at most d lines below its root, so
//   its table has min(k, d + 1) entries; a budget past the end costs the same
//   as the last entry (costAt). A leaf's table has 1 entry instead of k.
// - Merges are capped the same way: tables of sizes p and q merge into
//   min(k, p + q - 1) entries, and every one of the p * q budget pairs is tried.
// - The standard tree-knapsack argument bounds the total work by O(m * k),
//   against O(m * k^2) for the raw DP (every table k entries, every merge
//   tries every split). The raw versions are kept below, marked deprecated,
//   only to cross-check the optimized DP (--raw, --compare).
// - The direct child count alone is not a valid cap: a node with one child
//   can still need many lines below it, as in a long chain.
#pragma once

#include <climits>
#include <ostream>
#include <string>
#include <vector>

#include "solver.h"

// One merge g_{t-1} + f(u_t) -> g_t, with the choices kept for tracing back.
struct MergeStep {
    std::vector<int64> cost;       // g_t
    std::vector<int> childBudget;  // for each budget b: lines given to child t
    std::vector<int> restBudget;   // ... and lines left for children 1..t-1
    int64 pairsTried = 0;          // (restBudget, childBudget) pairs evaluated
};

// Everything a DP run decided, kept so the chosen lines can be traced back.
struct DpTables {
    std::vector<std::vector<int64>> minCost;         // f(v, budget)
    std::vector<std::vector<bool>> splitAt;          // true = give every child a line
    std::vector<std::vector<MergeStep>> mergeSteps;  // per node, one per child
    std::vector<double> nodeMicroseconds;            // time to fill each node's table
};

class Dp : public Solver {
public:
    std::string name() const override { return useRaw_ ? "raw DP" : "optimized DP"; }
    bool isExact() const override { return true; }

    // Switches this solver to the raw O(m * k^2) DP. Same answer, much slower.
    [[deprecated("raw O(m k^2) DP: use only to cross-check the optimized DP")]]
    void useRawDp() { useRaw_ = true; }

    // Fills every node's table in post-order; returns f(root, k - 1).
    int64 solve(const Tree& tree, int totalLines) override;

    // Walks back from the root through the tables of the last solve().
    Selection pickedLines(const Tree& tree) const override;

    // ---- after solve(): DP-only reporting

    const DpTables& tables() const { return tables_; }

    // Time to compute each node's whole subtree: its own table plus the
    // subtree times of its children (hidden children included).
    std::vector<double> subtreeMicroseconds(const Tree& tree) const;

    // Per-node timing: every node as an indented tree (if there are not too
    // many), then the slowest nodes, and how many pairs the raw DP would try.
    void printProfile(std::ostream& out, const Tree& tree) const;

private:
    static constexpr int64 INFINITE_COST = LLONG_MAX / 4;

    // Reads a capped table: a budget past the end costs the same as the last entry.
    static int64 costAt(const std::vector<int64>& table, int budget);

    void fillNodeTable(const Tree& tree, int node);

    // Entries in the table of a node with `descendants` nodes below it:
    // min(k, descendants + 1).
    int tableLength(int descendants) const;

    // Entries in g_0: 1 (the single entry 0).
    int initialMergeLength() const { return 1; }

    // g_{t-1} (mergedSoFar) + f(u_t) (childCost) -> g_t. Tables of sizes p and
    // q merge into min(k, p + q - 1) entries, trying all p * q pairs
    // (restBudget, childBudget), then takeRunningMinimum.
    MergeStep mergeChild(const std::vector<int64>& mergedSoFar,
                         const std::vector<int64>& childCost) const;

    // "At most b lines": carries the best smaller budget forward, since the
    // capped merge only sees pairs adding up to exactly b. On a tie, keeps
    // the plan with fewer lines.
    static void takeRunningMinimum(MergeStep& step);

    // ---- raw O(m * k^2) DP, used only after useRawDp()

    // Every table has k entries.
    [[deprecated("raw DP")]] int rawTableLength(int /*descendants*/) const {
        return totalLines_;
    }

    // g_0 has k entries, all 0.
    [[deprecated("raw DP")]] int rawInitialMergeLength() const { return totalLines_; }

    // Straight from the recurrence, for every b < k:
    //   g_t(b) = min_{0 <= a <= b} [ g_{t-1}(b - a) + f(u_t, a) ]
    // No takeRunningMinimum needed: every a <= b is tried directly.
    [[deprecated("raw DP")]]
    MergeStep rawMergeChild(const std::vector<int64>& mergedSoFar,
                            const std::vector<int64>& childCost) const;

    bool useRaw_ = false;
    int totalLines_ = 0;             // k; budgets below the root run 0..k-1
    std::vector<int> descendants_;   // per node, filled during solve()
    DpTables tables_;
};
