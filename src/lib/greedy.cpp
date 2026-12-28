#include "greedy.h"

#include <functional>
#include <queue>
#include <tuple>

int64 Greedy::phiChange(const Tree& tree, int v) {
    int64 childrenPhi = 0;
    for (int child : tree.children(v)) childrenPhi += tree.weight(child) * tree.weight(child);
    return childrenPhi - tree.weight(v) * tree.weight(v);
}

int64 Greedy::solve(const Tree& tree, int totalLines) {
    picked_.assign(tree.size(), false);
    picked_[tree.root()] = true;
    int remainingLines = totalLines - 1;  // the root's own line is used

    // (phi change, lines needed, node): smallest first.
    using Candidate = std::tuple<int64, int, int>;
    std::priority_queue<Candidate, std::vector<Candidate>, std::greater<Candidate>> candidates;
    auto addCandidate = [&](int v) {
        int childCount = (int)tree.children(v).size();
        if (childCount > 0) candidates.push({phiChange(tree, v), childCount, v});
    };
    addCandidate(tree.root());

    while (!candidates.empty()) {
        auto [change, linesNeeded, v] = candidates.top();
        candidates.pop();
        if (linesNeeded > remainingLines) continue;  // will never fit
        remainingLines -= linesNeeded;
        for (int child : tree.children(v)) {
            picked_[child] = true;
            addCandidate(child);
        }
    }
    return tree.phi(picked_);
}
