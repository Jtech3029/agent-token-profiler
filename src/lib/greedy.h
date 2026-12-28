// Greedy heuristic for line placement. Not exact; --compare checks it against
// the DP.
//
// Starts with only the root's line. A node that is shown but not expanded is
// a candidate: expanding it costs c(v) lines and changes its part of Phi from
// s(v)^2 to the sum of s(u)^2 over its children (one level of look-ahead
// only). Each step expands the affordable candidate that leaves Phi lowest
// (ties: fewer lines, then input order) and makes its children candidates. It
// keeps going even when the best step gains nothing, because that can open up
// gains further down (a single-child chain, for example), and stops when no
// candidate fits in the remaining lines.
//
// The remaining budget only shrinks, so a candidate that does not fit now
// never will; a priority queue lets each be looked at once: O(m log m).
#pragma once

#include <string>

#include "solver.h"

class Greedy : public Solver {
public:
    std::string name() const override { return "greedy"; }
    bool isExact() const override { return false; }

    // Picks the lines; returns their Phi.
    int64 solve(const Tree& tree, int totalLines) override;

    // The lines solve() picked (already known, no extra work).
    Selection pickedLines(const Tree& /*tree*/) const override { return picked_; }

private:
    // Change in Phi from expanding v (<= 0 when splitting helps).
    static int64 phiChange(const Tree& tree, int v);

    Selection picked_;
};
