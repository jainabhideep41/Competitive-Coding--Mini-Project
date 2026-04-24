// ─────────────────────────────────────────────────────────────────────────────
//  test_algorithms.cpp  |  Unit tests for BFS and DFS (no SFML needed)
//
//  Build & run:
//    cmake --build build
//    .\bin\test_algorithms.exe
// ─────────────────────────────────────────────────────────────────────────────
#include "pathfinding.h"
#include <iostream>
#include <cassert>
#include <vector>

// ── Small helper to build a test graph ───────────────────────────────────────
//
//  Graph layout (undirected):
//
//   0 -- 1 -- 2
//   |         |
//   3 -- 4 -- 5
//
//  Shortest path 0→5: 0→1→2→5  (3 hops, also 0→3→4→5)
//  DFS path 0→5: depends on adjacency order (could be longer)
//
static Graph buildTestGraph() {
    Graph g;
    g.addNode(0, 0.000, 0.000);
    g.addNode(1, 0.000, 0.001);
    g.addNode(2, 0.000, 0.002);
    g.addNode(3, 0.001, 0.000);
    g.addNode(4, 0.001, 0.001);
    g.addNode(5, 0.001, 0.002);

    g.addEdge(0, 1);
    g.addEdge(1, 2);
    g.addEdge(2, 5);
    g.addEdge(0, 3);
    g.addEdge(3, 4);
    g.addEdge(4, 5);
    return g;
}

// ── Helper: check that path starts at src and ends at dst ────────────────────
static bool validPath(const std::vector<int>& path, int src, int dst) {
    if (path.empty()) return false;
    return path.front() == src && path.back() == dst;
}

// ── Helper: verify path is connected in graph ────────────────────────────────
static bool pathConnected(const Graph& g, const std::vector<int>& path) {
    for (int i = 0; i + 1 < (int)path.size(); ++i) {
        int u = path[i], v = path[i + 1];
        bool found = false;
        for (const auto& e : g.adj[u])
            if (e.to == v) { found = true; break; }
        if (!found) return false;
    }
    return true;
}

int main() {
    std::cout << "\n=== Algorithm Unit Tests ===\n\n";
    bool allPassed = true;

    Graph g = buildTestGraph();

    // ── Test 1: BFS finds correct shortest path ────────────────────────────
    {
        auto r = bfs(g, 0, 5);
        bool ok = r.found &&
                  validPath(r.path, 0, 5) &&
                  pathConnected(g, r.path) &&
                  (int)r.path.size() - 1 == 3 && // 3 hops is the shortest
                  r.nodesVisited > 0;
        std::cout << "[Test 1] BFS shortest path (0→5): "
                  << (ok ? "PASS ✓" : "FAIL ✗") << "\n";
        if (ok) {
            std::cout << "         Path: ";
            for (int n : r.path) std::cout << n << " ";
            std::cout << "\n         Hops: " << (int)r.path.size()-1
                      << "  Nodes visited: " << r.nodesVisited
                      << "  Distance: " << r.totalDist << " km\n";
        }
        if (!ok) allPassed = false;
    }

    // ── Test 2: DFS finds a valid path ────────────────────────────────────
    {
        auto r = dfs(g, 0, 5);
        bool ok = r.found &&
                  validPath(r.path, 0, 5) &&
                  pathConnected(g, r.path) &&
                  r.nodesVisited > 0;
        std::cout << "[Test 2] DFS valid path (0→5):    "
                  << (ok ? "PASS ✓" : "FAIL ✗") << "\n";
        if (ok) {
            std::cout << "         Path: ";
            for (int n : r.path) std::cout << n << " ";
            std::cout << "\n         Hops: " << (int)r.path.size()-1
                      << "  Nodes visited: " << r.nodesVisited
                      << "  Distance: " << r.totalDist << " km\n";
        }
        if (!ok) allPassed = false;
    }

    // ── Test 3: BFS == DFS for same source/destination ──────────────────
    {
        auto rb = bfs(g, 0, 0);
        auto rd = dfs(g, 0, 0);
        bool ok = rb.found && rd.found &&
                  rb.path.size() == 1 && rd.path.size() == 1;
        std::cout << "[Test 3] src == dst (0→0):         "
                  << (ok ? "PASS ✓" : "FAIL ✗") << "\n";
        if (!ok) allPassed = false;
    }

    // ── Test 4: No-path case (disconnected graph) ─────────────────────────
    {
        Graph g2;
        g2.addNode(0, 0.0, 0.0);
        g2.addNode(1, 0.0, 0.1);
        // No edges added → 0 and 1 are disconnected
        auto rb = bfs(g2, 0, 1);
        auto rd = dfs(g2, 0, 1);
        bool ok = !rb.found && !rd.found;
        std::cout << "[Test 4] No path (disconnected):   "
                  << (ok ? "PASS ✓" : "FAIL ✗") << "\n";
        if (!ok) allPassed = false;
    }

    // ── Test 5: BFS visits fewer or equal nodes than DFS (not always
    //           true but true for our specific test graph 0→5)
    {
        auto rb = bfs(g, 0, 5);
        auto rd = dfs(g, 0, 5);
        // BFS finds the shortest; in graphs where dst is far, DFS
        // typically visits more nodes.
        bool ok = rb.found && rd.found &&
                  (int)rb.path.size() - 1 <= (int)rd.path.size() - 1;
        std::cout << "[Test 5] BFS path ≤ DFS path hops: "
                  << (ok ? "PASS ✓" : "FAIL ✗") << "\n";
        std::cout << "         BFS hops: " << (int)rb.path.size()-1
                  << "  DFS hops: " << (int)rd.path.size()-1 << "\n";
        if (!ok) allPassed = false;
    }

    std::cout << "\n";
    if (allPassed) {
        std::cout << "All tests PASSED! ✓\n";
        return 0;
    } else {
        std::cout << "Some tests FAILED. ✗\n";
        return 1;
    }
}
