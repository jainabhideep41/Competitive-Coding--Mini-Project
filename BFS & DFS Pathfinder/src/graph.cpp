// ─────────────────────────────────────────────────────────────────────────────
//  graph.cpp  |  Graph data structure implementation
// ─────────────────────────────────────────────────────────────────────────────
#include "graph.h"
#include <stdexcept>
#include <algorithm>

// ── Haversine formula ─────────────────────────────────────────────────────────
// Returns the great-circle distance between two lat/lon points in kilometres.
double Graph::haversine(double lat1, double lon1, double lat2, double lon2) {
    constexpr double R = 6371.0; // Earth radius in km
    constexpr double PI = 3.14159265358979323846;
    auto toRad = [&](double deg) { return deg * PI / 180.0; };

    double dLat = toRad(lat2 - lat1);
    double dLon = toRad(lon2 - lon1);
    double a = std::sin(dLat / 2) * std::sin(dLat / 2)
             + std::cos(toRad(lat1)) * std::cos(toRad(lat2))
             * std::sin(dLon / 2) * std::sin(dLon / 2);
    return R * 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
}

// ── Node management ───────────────────────────────────────────────────────────
void Graph::addNode(long long id, double lat, double lon, const std::string& name) {
    if (nodeIndex.count(id)) return; // already present
    int idx = static_cast<int>(nodes.size());
    nodeIndex[id] = idx;
    Node n;
    n.id   = id;
    n.lat  = lat;
    n.lon  = lon;
    n.name = name;
    nodes.push_back(n);
    adj.emplace_back(); // empty adjacency list for this node
}

// ── Edge management ───────────────────────────────────────────────────────────
bool Graph::addEdge(long long fromId, long long toId) {
    auto itA = nodeIndex.find(fromId);
    auto itB = nodeIndex.find(toId);
    if (itA == nodeIndex.end() || itB == nodeIndex.end()) return false;

    int a = itA->second;
    int b = itB->second;
    double dist = haversine(nodes[a].lat, nodes[a].lon,
                            nodes[b].lat, nodes[b].lon);

    // Check for duplicate edge before inserting
    for (const auto& e : adj[a]) if (e.to == b) return true;

    adj[a].push_back({b, dist});
    adj[b].push_back({a, dist}); // undirected
    return true;
}

// ── Distance helper ───────────────────────────────────────────────────────────
double Graph::distance(int i, int j) const {
    return haversine(nodes[i].lat, nodes[i].lon,
                     nodes[j].lat, nodes[j].lon);
}

// ── Bounding box ──────────────────────────────────────────────────────────────
void Graph::bounds(double& minLat, double& maxLat,
                   double& minLon, double& maxLon) const {
    minLat = minLon =  1e18;
    maxLat = maxLon = -1e18;
    for (const auto& n : nodes) {
        minLat = std::min(minLat, n.lat);
        maxLat = std::max(maxLat, n.lat);
        minLon = std::min(minLon, n.lon);
        maxLon = std::max(maxLon, n.lon);
    }
}
