// ─────────────────────────────────────────────────────────────────────────────
//  dfs.cpp  |  Depth-First Search pathfinding on the road graph
//
//  DFS finds A valid path, but NOT necessarily the shortest one.
//  Uses an iterative approach (avoids call-stack overflow on big graphs).
//  Time complexity:  O(V + E)
//  Space complexity: O(V)
//
//  Visual difference from BFS:
//    BFS fans out level by level (concentric rings from source).
//    DFS dives deep along one branch first (long snake-like paths).
// ─────────────────────────────────────────────────────────────────────────────
#include "pathfinding.h"
#include <stack>
#include <vector>
#include <algorithm>

PathResult dfs(const Graph& g, int src, int dst) {
    PathResult result;
    int n = g.size();
    if (src < 0 || dst < 0 || src >= n || dst >= n) return result;

    if (src == dst) {
        result.found = true;
        result.path      = {src};
        result.visitOrder = {src};
        result.nodesVisited = 1;
        return result;
    }

    // We use an iterative DFS that truly mimics recursive DFS:
    // Keep a stack of node indices.
    // For each top-of-stack node, find its FIRST unvisited neighbor,
    // push it, and repeat.  If no unvisited neighbors remain, pop (backtrack).
    // This gives the correct DFS visit order + enables clean parent tracking.

    std::vector<bool> visited(n, false);
    std::vector<int>  parent(n, -1);
    std::vector<int>  edgeIdx(n, 0); // which adjacency edge to try next

    std::stack<int> stk;

    visited[src] = true;
    stk.push(src);
    result.visitOrder.push_back(src);

    while (!stk.empty()) {
        int curr = stk.top();

        if (curr == dst) {
            result.found = true;
            break;
        }

        // Find next unvisited neighbor
        bool pushed = false;
        while (edgeIdx[curr] < (int)g.adj[curr].size()) {
            int neighbor = g.adj[curr][edgeIdx[curr]].to;
            edgeIdx[curr]++;

            if (!visited[neighbor]) {
                visited[neighbor] = true;
                parent[neighbor]  = curr;
                stk.push(neighbor);
                result.visitOrder.push_back(neighbor);
                pushed = true;
                break; // jump back to top of while(!stk.empty())
            }
        }

        // No unvisited neighbors → backtrack
        if (!pushed) stk.pop();
    }

    // ── Reconstruct path src → dst ────────────────────────────────────────────
    if (result.found) {
        int cur = dst;
        while (cur != -1) {
            result.path.push_back(cur);
            cur = parent[cur];
        }
        std::reverse(result.path.begin(), result.path.end());
        result.totalDist = pathDistance(g, result.path);
    }

    result.nodesVisited = static_cast<int>(result.visitOrder.size());
    return result;
}
