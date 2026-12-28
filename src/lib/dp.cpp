#include "dp.h"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <numeric>
#include <sstream>
#include <utility>

int64 Dp::costAt(const std::vector<int64>& table, int budget) {
    return table[std::min(budget, (int)table.size() - 1)];
}

// ---------------------------------------------------------------- filling the tables

int64 Dp::solve(const Tree& tree, int totalLines) {
    totalLines_ = totalLines;
    const int nodeCount = tree.size();

    tables_ = DpTables();
    tables_.minCost.resize(nodeCount);
    tables_.splitAt.resize(nodeCount);
    tables_.mergeSteps.resize(nodeCount);
    tables_.nodeMicroseconds.assign(nodeCount, 0.0);
    descendants_.assign(nodeCount, 0);

    using Clock = std::chrono::steady_clock;
    for (int node : tree.postOrder()) {
        auto start = Clock::now();
        fillNodeTable(tree, node);
        tables_.nodeMicroseconds[node] =
            std::chrono::duration<double, std::micro>(Clock::now() - start).count();
    }
    return costAt(tables_.minCost[tree.root()], totalLines_ - 1);
}

// The raw DP's methods are deprecated; this is the one place that calls them.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

void Dp::fillNodeTable(const Tree& tree, int node) {
    const std::vector<int>& children = tree.children(node);
    int childCount = (int)children.size();
    for (int child : children) descendants_[node] += 1 + descendants_[child];
    int64 costWithoutSplitting = tree.weight(node) * tree.weight(node);  // s(v)^2

    int length = useRaw_ ? rawTableLength(descendants_[node])
                         : tableLength(descendants_[node]);

    std::vector<int64>& cost = tables_.minCost[node];
    std::vector<bool>& split = tables_.splitAt[node];
    cost.assign(length, costWithoutSplitting);  // leaf / budget < c(v)
    split.assign(length, false);
    if (childCount == 0) return;

    // g_0(b) = 0 for every b.
    std::vector<int64> childrenCost(useRaw_ ? rawInitialMergeLength() : initialMergeLength(), 0);
    for (int child : children) {
        const std::vector<int64>& childCost = tables_.minCost[child];
        tables_.mergeSteps[node].push_back(useRaw_ ? rawMergeChild(childrenCost, childCost)
                                                   : mergeChild(childrenCost, childCost));
        childrenCost = tables_.mergeSteps[node].back().cost;
    }

    // budget >= c(v): min(s(v)^2, g_d(budget - c(v))). Tie: stay whole.
    for (int budget = childCount; budget < length; budget++) {
        int64 costWithSplitting = costAt(childrenCost, budget - childCount);
        if (costWithSplitting < costWithoutSplitting) {
            cost[budget] = costWithSplitting;
            split[budget] = true;
        }
    }
}

#pragma GCC diagnostic pop

// ---------------------------------------------------------------- optimized DP

int Dp::tableLength(int descendants) const {
    // Size cap: at most `descendants` lines fit below this node.
    return std::min(totalLines_, descendants + 1);
}

MergeStep Dp::mergeChild(const std::vector<int64>& mergedSoFar,
                         const std::vector<int64>& childCost) const {
    int mergedLength =
        std::min(totalLines_, (int)mergedSoFar.size() + (int)childCost.size() - 1);
    MergeStep step;
    step.cost.assign(mergedLength, INFINITE_COST);
    step.childBudget.assign(mergedLength, 0);
    step.restBudget.assign(mergedLength, 0);

    const int childLength = (int)childCost.size();
    for (int restBudget = 0; restBudget < (int)mergedSoFar.size(); restBudget++) {
        for (int childBudget = 0; childBudget < childLength; childBudget++) {
            int budget = restBudget + childBudget;
            if (budget >= mergedLength) break;
            step.pairsTried++;
            int64 cost = mergedSoFar[restBudget] + childCost[childBudget];
            if (cost < step.cost[budget]) {
                step.cost[budget] = cost;
                step.childBudget[budget] = childBudget;
                step.restBudget[budget] = restBudget;
            }
        }
    }
    takeRunningMinimum(step);
    return step;
}

void Dp::takeRunningMinimum(MergeStep& step) {
    for (int budget = 1; budget < (int)step.cost.size(); budget++)
        if (step.cost[budget - 1] <= step.cost[budget]) {
            step.cost[budget] = step.cost[budget - 1];
            step.childBudget[budget] = step.childBudget[budget - 1];
            step.restBudget[budget] = step.restBudget[budget - 1];
        }
}

// ---------------------------------------------------------------- raw DP (deprecated)

MergeStep Dp::rawMergeChild(const std::vector<int64>& mergedSoFar,
                            const std::vector<int64>& childCost) const {
    const int budgetCount = totalLines_;
    MergeStep step;
    step.cost.assign(budgetCount, INFINITE_COST);
    step.childBudget.assign(budgetCount, 0);
    step.restBudget.assign(budgetCount, 0);
    for (int budget = 0; budget < budgetCount; budget++)
        for (int childBudget = 0; childBudget <= budget; childBudget++) {
            step.pairsTried++;
            int64 cost = mergedSoFar[budget - childBudget] + childCost[childBudget];
            if (cost < step.cost[budget]) {
                step.cost[budget] = cost;
                step.childBudget[budget] = childBudget;
                step.restBudget[budget] = budget - childBudget;
            }
        }
    return step;
}

// ---------------------------------------------------------------- after solve()

Selection Dp::pickedLines(const Tree& tree) const {
    Selection picked(tree.size(), false);
    picked[tree.root()] = true;  // the root's own line always counts

    std::vector<std::pair<int, int>> toExpand = {{tree.root(), totalLines_ - 1}};  // (node, budget)
    while (!toExpand.empty()) {
        auto [node, budget] = toExpand.back();
        toExpand.pop_back();
        // A budget past a capped table behaves like its last entry.
        budget = std::min(budget, (int)tables_.minCost[node].size() - 1);
        if (!tables_.splitAt[node][budget]) continue;  // subtree kept whole

        const std::vector<int>& children = tree.children(node);
        int childCount = (int)children.size();
        // Undo the merges from the last child back to the first.
        int remaining = budget - childCount;
        for (int t = childCount - 1; t >= 0; t--) {
            const MergeStep& step = tables_.mergeSteps[node][t];
            remaining = std::min(remaining, (int)step.cost.size() - 1);
            picked[children[t]] = true;
            toExpand.push_back({children[t], step.childBudget[remaining]});
            remaining = step.restBudget[remaining];
        }
    }
    return picked;
}

std::vector<double> Dp::subtreeMicroseconds(const Tree& tree) const {
    std::vector<double> subtreeTime(tree.size(), 0.0);
    for (int node : tree.postOrder()) {  // children are already summed
        subtreeTime[node] = tables_.nodeMicroseconds[node];
        for (int child : tree.children(node)) subtreeTime[node] += subtreeTime[child];
    }
    return subtreeTime;
}

void Dp::printProfile(std::ostream& out, const Tree& tree) const {
    const int nodeCount = tree.size();
    auto pairsTriedAt = [&](int node) {
        int64 pairs = 0;
        for (const MergeStep& step : tables_.mergeSteps[node]) pairs += step.pairsTried;
        return pairs;
    };
    auto describe = [&](int node) {
        std::ostringstream line;
        line << std::fixed << std::setprecision(2) << std::setw(10)
             << tables_.nodeMicroseconds[node] << " us"
             << "  children=" << std::setw(3) << tree.children(node).size()
             << "  table=" << std::setw(4) << tables_.minCost[node].size() << "/" << totalLines_
             << "  pairs=" << std::setw(8) << pairsTriedAt(node);
        return line.str();
    };

    // The raw merge tries b + 1 pairs for each budget b < k.
    int64 rawPairs = (int64)(nodeCount - 1) * totalLines_ * (totalLines_ + 1) / 2;
    double totalMicroseconds = 0;
    int64 totalPairs = 0;
    for (int node = 0; node < nodeCount; node++) {
        totalMicroseconds += tables_.nodeMicroseconds[node];
        totalPairs += pairsTriedAt(node);
    }

    out << "\nDP profile  (time to fill the node's table | its child count |\n"
           "             entries kept / k | budget pairs its merges tried)\n";
    const int maxListed = 200;
    if (nodeCount <= maxListed) {
        for (int node = 0; node < nodeCount; node++)  // input order = pre-order
            out << describe(node) << "  " << std::string(2 * tree.node(node).depth, ' ')
                << tree.node(node).label << "\n";
    } else {
        out << "(" << nodeCount << " nodes; showing only the slowest)\n";
    }

    std::vector<int> bySlowest(nodeCount);
    std::iota(bySlowest.begin(), bySlowest.end(), 0);
    std::sort(bySlowest.begin(), bySlowest.end(), [&](int a, int b) {
        return tables_.nodeMicroseconds[a] > tables_.nodeMicroseconds[b];
    });
    int shown = std::min(nodeCount, 10);
    out << "\nslowest " << shown << ":\n";
    for (int i = 0; i < shown; i++)
        out << describe(bySlowest[i]) << "  " << tree.node(bySlowest[i]).label << "\n";
    out << std::fixed << std::setprecision(2)
        << "\nsum over nodes: " << totalMicroseconds << " us, "
        << totalPairs << " budget pairs tried\n"
        << "raw DP would try: " << rawPairs << " pairs ("
        << (nodeCount - 1) << " merges x k(k+1)/2)\n";
}
