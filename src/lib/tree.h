// The checklist tree: parsing, subtree weights, Phi of a set of picked lines,
// and printing the picked lines. Shared by every solver.
//
// Input: an indented checklist, one node per line, e.g.
//   [-] fix failing test in auth module
//     [-] review authentication flow
//       [ ] check test setup 32
//       [ ] run regression test 53
// - Nesting is by indentation (any consistent number of leading spaces).
// - A leaf's value is the number at the end of its line.
// - The weight s(v) of an internal node is the sum of the leaf values in its
//   subtree (numbers on internal lines are ignored).
// - A leading checkbox ([-], [ ], [x]) and a trailing {dp ... us} tag are
//   ignored, so the program's own output can be read back in.
#pragma once

#include <istream>
#include <ostream>
#include <string>
#include <vector>

using int64 = long long;

// Which lines are shown: picked[v] is true if node v's line is picked.
using Selection = std::vector<bool>;

struct TreeNode {
    std::string label;           // line text without indentation or checkbox
    std::string originalIndent;  // leading whitespace exactly as in the input
    int depth = 0;
    bool hasLeafValue = false;
    int64 leafValue = 0;
    std::vector<int> children;
};

// An immutable tree. Nodes are numbered in input order, which is pre-order.
// The post-order and the weights s(v) are computed once, when parsing.
class Tree {
public:
    // Throws std::invalid_argument on empty input or more than one top-level
    // node. Warns on stderr about leaves with no number (their value is 0).
    static Tree parse(std::istream& input);

    int root() const { return root_; }
    int size() const { return (int)nodes_.size(); }
    const TreeNode& node(int v) const { return nodes_[v]; }
    const std::vector<int>& children(int v) const { return nodes_[v].children; }

    // Every child appears before its parent.
    const std::vector<int>& postOrder() const { return postOrder_; }

    // s(v): a leaf's own number; an internal node's sum of the leaf numbers below it.
    int64 weight(int v) const { return weight_[v]; }

    // Phi of a selection: each picked node with no picked children is one
    // piece, and it contributes s(v)^2.
    int64 phi(const Selection& picked) const;

    // A picked node is expanded when its children are picked.
    bool isExpanded(const Selection& picked, int v) const;

    // Writes the picked lines in the input's own format (original indentation
    // and text). Checkbox: [-] expanded, [ ] not. If `subtreeTime` is given,
    // each line ends with {dp T us}: the DP time for that node's subtree.
    void print(std::ostream& out, const Selection& picked,
               const std::vector<double>* subtreeTime = nullptr) const;

private:
    Tree() = default;  // built only by parse()

    std::vector<TreeNode> nodes_;
    int root_ = -1;
    std::vector<int> postOrder_;
    std::vector<int64> weight_;
};
