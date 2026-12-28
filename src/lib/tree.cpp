#include "tree.h"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace {

std::string trimWhitespace(const std::string& text) {
    size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    size_t last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

int countLeadingSpaces(const std::string& line) {
    int count = 0;
    while (count < (int)line.size() && (line[count] == ' ' || line[count] == '\t')) count++;
    return count;
}

// Removes a leading checkbox such as "[-]", "[ ]" or "[x]".
std::string stripCheckbox(const std::string& text) {
    if (text.size() >= 3 && text[0] == '[' && text[2] == ']')
        return trimWhitespace(text.substr(3));
    return text;
}

// Removes a trailing "{dp ... us}" timing tag left by an earlier run, so this
// program's output can be read back in as input.
std::string stripTimingTag(const std::string& text) {
    if (text.empty() || text.back() != '}') return text;
    size_t open = text.rfind("{dp ");
    if (open == std::string::npos) return text;
    return trimWhitespace(text.substr(0, open));
}

// Reads the number at the end of the label, if the last word is all digits.
bool readTrailingNumber(const std::string& label, int64& value) {
    size_t lastSpace = label.find_last_of(" \t");
    std::string lastWord =
        (lastSpace == std::string::npos) ? label : label.substr(lastSpace + 1);
    if (lastWord.empty() || !std::all_of(lastWord.begin(), lastWord.end(), ::isdigit))
        return false;
    value = std::stoll(lastWord);
    return true;
}

}  // namespace

// ---------------------------------------------------------------- parsing

Tree Tree::parse(std::istream& input) {
    Tree tree;
    std::vector<std::pair<int, int>> openAncestors;  // (indentation, node index)
    std::vector<int> topLevelNodes;
    std::string line;

    while (std::getline(input, line)) {
        std::string text = trimWhitespace(line);
        if (text.empty()) continue;
        int indentation = countLeadingSpaces(line);

        TreeNode node;
        node.label = stripTimingTag(stripCheckbox(text));
        node.originalIndent = line.substr(0, indentation);
        node.hasLeafValue = readTrailingNumber(node.label, node.leafValue);

        // Close every ancestor that is not strictly less indented than this line.
        while (!openAncestors.empty() && openAncestors.back().first >= indentation)
            openAncestors.pop_back();

        int nodeIndex = (int)tree.nodes_.size();
        node.depth = (int)openAncestors.size();
        tree.nodes_.push_back(node);

        if (openAncestors.empty()) topLevelNodes.push_back(nodeIndex);
        else tree.nodes_[openAncestors.back().second].children.push_back(nodeIndex);
        openAncestors.push_back({indentation, nodeIndex});
    }

    if (tree.nodes_.empty()) throw std::invalid_argument("empty input");
    if (topLevelNodes.size() != 1)
        throw std::invalid_argument("expected exactly one top-level node, got " +
                                    std::to_string(topLevelNodes.size()));
    tree.root_ = topLevelNodes[0];

    // Post-order, iteratively so deep trees cannot overflow the call stack:
    // build a pre-order with children pushed in order, then reverse it.
    tree.postOrder_.reserve(tree.nodes_.size());
    std::vector<int> toVisit = {tree.root_};
    while (!toVisit.empty()) {
        int v = toVisit.back();
        toVisit.pop_back();
        tree.postOrder_.push_back(v);
        for (int child : tree.nodes_[v].children) toVisit.push_back(child);
    }
    std::reverse(tree.postOrder_.begin(), tree.postOrder_.end());

    // Weights s(v), children before parents.
    tree.weight_.assign(tree.nodes_.size(), 0);
    for (int v : tree.postOrder_) {
        const TreeNode& current = tree.nodes_[v];
        if (current.children.empty()) {
            if (!current.hasLeafValue)
                std::cerr << "warning: leaf \"" << current.label
                          << "\" has no number, using 0\n";
            tree.weight_[v] = current.leafValue;
        } else {
            for (int child : current.children) tree.weight_[v] += tree.weight_[child];
        }
    }
    return tree;
}

// ---------------------------------------------------------------- selections

int64 Tree::phi(const Selection& picked) const {
    int64 total = 0;
    for (int v = 0; v < size(); v++) {
        if (!picked[v]) continue;
        bool hasPickedChild = false;
        for (int child : nodes_[v].children)
            if (picked[child]) hasPickedChild = true;
        if (!hasPickedChild) total += weight_[v] * weight_[v];
    }
    return total;
}

bool Tree::isExpanded(const Selection& picked, int v) const {
    if (!picked[v]) return false;
    for (int child : nodes_[v].children)
        if (picked[child]) return true;
    return false;
}

// Picked lines are exactly the visible ones: the root is always shown, and an
// expanded node shows its children.
void Tree::print(std::ostream& out, const Selection& picked,
                 const std::vector<double>* subtreeTime) const {
    for (int v = 0; v < size(); v++) {  // input order = pre-order
        if (!picked[v]) continue;
        out << nodes_[v].originalIndent << (isExpanded(picked, v) ? "[-] " : "[ ] ")
            << nodes_[v].label;
        if (subtreeTime)
            out << "  {dp " << std::fixed << std::setprecision(2) << (*subtreeTime)[v]
                << " us}";
        out << "\n";
    }
}
