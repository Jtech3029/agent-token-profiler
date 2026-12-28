# Agent Token Usage Profiler

An AI agent's execution trace is a tree: a task, its subtasks, their tool
calls, and a token count on every leaf. A real trace has thousands of lines,
which is too many to read. This tool condenses one into a breakdown of at most
`k` lines that shows where the tokens went.

**[Try it in your browser](https://jtech3029.github.io/agent-token-profiler/)**: drag a slider for `k` and watch the
breakdown open up where the tokens are.

```
$ ./token_profiler 8 < traces/trace1.txt
[-] fix failing test in auth module
  [ ] review authentication flow
  [-] check cache behavior
    [ ] review authentication flow
    [ ] trace session behavior
  [ ] trace session behavior
  [ ] trace session behavior
```

## The problem

- `s(v)`: a leaf's token count, or for an internal node the sum of the token
  counts below it.
- A shown line is either *expanded* `[-]` (all of its children are shown) or
  collapsed `[ ]` (everything below it is hidden).
- **Phi** = the sum of `s(v)^2` over the collapsed lines that are shown.

Choose which lines to expand so that at most `k` lines are shown (the root
counts) and Phi is as small as possible. Squaring penalizes big collapsed
lines, so the minimum spreads the tokens as evenly as it can over the lines
shown: the breakdown expands wherever the tokens are concentrated.

## The algorithm

A dynamic program over the tree, where `f(v, b)` is the minimum Phi for
`v`'s subtree using at most `b` lines below `v`. The recurrence is in
[`src/lib/dp.h`](src/lib/dp.h); the proof that it is optimal is in
[`writeup/dp_writeup.pdf`](writeup/dp_writeup.pdf).

- **Raw DP, O(m k^2)**: every node keeps a table of `k` entries and every
  merge of a child tries every way to split the budget.
- **Optimized DP, O(m k)**: a subtree with `d` nodes below its root can never
  use more than `d` lines, so its table is capped at `min(k, d + 1)` entries.
  The standard tree-knapsack argument then bounds the total work by O(m k).

Both give the same answer; the raw one is kept (`--raw`) to cross-check the
optimized one. There is also a greedy heuristic (`--greedy`), which is fast
but not always optimal.

Solve time on the included traces (`--compare`, `g++ -O2`, one laptop run):

| trace  | nodes (m) | k   | raw DP    | optimized DP |
|--------|-----------|-----|-----------|--------------|
| trace1 | 807       | 500 | 316 ms    | 1.8 ms       |
| trace2 | 1,045     | 500 | 387 ms    | 2.1 ms       |
| trace3 | 52,173    | 500 | 22,011 ms | 148 ms       |
| trace4 | 66,291    | 500 | 27,572 ms | 164 ms       |

## Build

With CMake (3.16+; Release by default):

```
cmake -S . -B build
cmake --build build
./build/token_profiler 16 < traces/trace1.txt
```

Or directly:

```
g++ -O2 -std=c++17 -o token_profiler src/main.cpp src/lib/*.cpp
```

## Run

```
./token_profiler k [--raw | --greedy] [--compare] [--profile] < trace.txt
```

| flag        | meaning                                                         |
|-------------|-----------------------------------------------------------------|
| *(none)*    | optimized DP (exact)                                            |
| `--raw`     | raw O(m k^2) DP (exact)                                         |
| `--greedy`  | greedy heuristic (not exact)                                    |
| `--compare` | also run a second method: raw vs optimized, greedy vs optimized |
| `--profile` | per-node DP timing on stderr (DP modes only)                    |

**stdout** shows the picked lines in the input's format. In DP modes each line
ends with `{dp T us}`, the DP time for that node's subtree. The output can be
fed back in as input. **stderr** shows the method, the number of lines picked,
Phi and timings.

Exit codes: `0` ok, `1` bad usage or input, `2` the picked lines don't give
the reported Phi, `3` `--compare` found a disagreement.

## Input format

```
[-] fix failing test in auth module
  [-] review authentication flow
    [ ] check test setup 32
    [ ] run regression test 53
```

Nesting comes from indentation. A leaf's token count is the number at the end
of its line. Numbers on internal lines are ignored, as are checkboxes. The
input must have exactly one top-level line, the root.

## Layout

```
src/
  main.cpp          command-line entry point: flags, timing, summary, --compare
  lib/
    tree.h/.cpp     class Tree: parsing, s(v), Phi of a set of lines, printing
    solver.h        class Solver: interface every method implements
    dp.h/.cpp       class Dp : Solver, the optimized DP; the raw DP is kept as
                    [[deprecated]] methods, used only by --raw to cross-check
    greedy.h/.cpp   class Greedy : Solver, heuristic (O(m log m))
writeup/            dp_writeup.tex / .pdf: recurrence, runtime, correctness proof
docs/               the interactive page (GitHub Pages); a JavaScript port of the DP
traces/             sample traces; optimal/ has reference breakdowns for
                    trace1 and trace2 at k = 16, 64, 256
```

Built for Princeton's COS 330. The sample traces and reference breakdowns were
provided by the course.
