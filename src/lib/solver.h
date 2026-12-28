// The interface every line-placement method implements: the exact DP (dp.h)
// and the greedy heuristic (greedy.h).
//
// Given a tree and k, pick at most k lines (the root's own line counts) so
// that Phi is as small as possible.
#pragma once

#include <string>

#include "tree.h"

class Solver {
public:
    virtual ~Solver() = default;

    // For the summary, e.g. "optimized DP".
    virtual std::string name() const = 0;

    // True if solve() always finds the minimum Phi.
    virtual bool isExact() const = 0;

    // Runs the method and returns the Phi it reports.
    virtual int64 solve(const Tree& tree, int totalLines) = 0;

    // The lines picked by the last solve(). Split from solve() so main can
    // time the DP traceback on its own. `tree` must be the one passed to
    // that solve().
    virtual Selection pickedLines(const Tree& tree) const = 0;
};
