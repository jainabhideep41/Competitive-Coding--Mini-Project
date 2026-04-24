// ─────────────────────────────────────────────────────────────────────────────
//  bfs.cpp  |  Breadth-First Search pathfinding on the road graph
//
//  BFS guarantees the SHORTEST path in terms of number of hops (edges).
//  Time complexity:  O(V + E)
//  Space complexity: O(V)
// ─────────────────────────────────────────────────────────────────────────────
#include "pathfinding.h"
#include <queue>
#include <vector>
#include <algorithm>

// ── Shared path-distance utility ──────────────────────────────────────────────
double pathDistance(const Graph& g, const std::vector<int>& path) {
    double total = 0.0;
    for (int i = 0; i + 1 < (int)path.size(); ++i) {
        int u = path[i], v = path[i + 1];
        for (const auto& e : g.adj[u]) {
            if (e.to == v) { total += e.weight; break; }
        }
    }
    return total;
}

// ── BFS ───────────────────────────────────────────────────────────────────────
PathResult bfs(const Graph& g, int src, int dst) {
    PathResult result;
    int n = g.size();
    if (src < 0 || dst < 0 || src >= n || dst >= n) return result;

    if (src == dst) {
        result.found = true;
        result.path  = {src};
        result.visitOrder = {src};
        result.nodesVisited = 1;
        return result;
    }

    std::vector<bool> visited(n, false);
    std::vector<int>  parent(n, -1);
    std::queue<int>   q;

    visited[src] = true;
    q.push(src);
    result.visitOrder.push_back(src);

    while (!q.empty()) {
        int curr = q.front();
        q.pop();

        if (curr == dst) {
            result.found = true;
            break;
        }

        bool foundDst = false;
        for (const auto& edge : g.adj[curr]) {
            if (!visited[edge.to]) {
                visited[edge.to] = true;
                parent[edge.to]  = curr;
                q.push(edge.to);
                result.visitOrder.push_back(edge.to);

                if (edge.to == dst) {
                    foundDst = true;
                    break;
                }
            }
        }
        if (foundDst) {
            result.found = true;
            break;
        }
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
