// ─────────────────────────────────────────────────────────────────────────────
//  map_parser.cpp  |  Lightweight OSM XML parser (no external lib needed)
//
//  Parses the XML line by line. Extracts:
//    <node id="..." lat="..." lon="..."/>  → graph node
//    <way ...> <nd ref="..."/> ... <tag k="highway" .../> </way>  → graph edges
// ─────────────────────────────────────────────────────────────────────────────
#include "map_parser.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <cmath>

// ── Helper: extract attribute value from an XML line ─────────────────────────
// Handles both double-quoted and single-quoted attributes.
static std::string extractAttr(const std::string& line, const std::string& attr) {
    // Try double quotes
    std::string searchDQ = attr + "=\"";
    auto pos = line.find(searchDQ);
    if (pos != std::string::npos) {
        pos += searchDQ.size();
        auto end = line.find('"', pos);
        if (end != std::string::npos) return line.substr(pos, end - pos);
    }
    // Try single quotes
    std::string searchSQ = attr + "='";
    pos = line.find(searchSQ);
    if (pos != std::string::npos) {
        pos += searchSQ.size();
        auto end = line.find('\'', pos);
        if (end != std::string::npos) return line.substr(pos, end - pos);
    }
    return "";
}

static bool contains(const std::string& line, const std::string& sub) {
    return line.find(sub) != std::string::npos;
}

// ── Main parser ───────────────────────────────────────────────────────────────
bool parseOSM(const std::string& filename, Graph& g) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "[Parser] Cannot open: " << filename << "\n";
        return false;
    }

    std::string line;
    bool inWay       = false;
    bool isHighway   = false;
    std::vector<long long> wayRefs; // node refs of current way

    bool inNode      = false;
    POI currentPoi;

    int nodeCount = 0;
    int wayCount  = 0;
    int poiCount  = 0;

    while (std::getline(file, line)) {
        // ── <node ... /> or <node ...> ──────────────────────────────────────
        if (!inWay && !inNode && contains(line, "<node")) {
            std::string sid  = extractAttr(line, "id");
            std::string slat = extractAttr(line, "lat");
            std::string slon = extractAttr(line, "lon");
            if (!sid.empty() && !slat.empty() && !slon.empty()) {
                try {
                    long long id = std::stoll(sid);
                    double lat   = std::stod(slat);
                    double lon   = std::stod(slon);
                    g.addNode(id, lat, lon);
                    ++nodeCount;

                    if (!contains(line, "/>")) {
                        inNode = true;
                        currentPoi = {"", lat, lon, 0.f, 0.f};
                    }
                } catch (...) {}
            }
            continue;
        }

        if (inNode) {
            if (contains(line, "<tag")) {
                std::string k = extractAttr(line, "k");
                if (k == "name") {
                    currentPoi.name = extractAttr(line, "v");
                }
            }
            if (contains(line, "</node>")) {
                if (!currentPoi.name.empty()) {
                    g.pois.push_back(currentPoi);
                    ++poiCount;
                }
                inNode = false;
            }
            continue;
        }

        // ── <way ...> ─────────────────────────────────────────────────────────
        if (contains(line, "<way")) {
            inWay     = true;
            isHighway = false;
            wayRefs.clear();
            continue;
        }

        // ── Inside a <way> ────────────────────────────────────────────────────
        if (inWay) {
            // <nd ref="..."/>
            if (contains(line, "<nd")) {
                std::string ref = extractAttr(line, "ref");
                if (!ref.empty()) {
                    try { wayRefs.push_back(std::stoll(ref)); } catch (...) {}
                }
                continue;
            }
            // <tag k="highway" .../>  → this way is a road
            if (contains(line, "k=\"highway\"") || contains(line, "k='highway'")) {
                isHighway = true;
                continue;
            }
            // </way>  → finalize way
            if (contains(line, "</way>")) {
                if (isHighway && wayRefs.size() >= 2) {
                    for (size_t i = 0; i + 1 < wayRefs.size(); ++i)
                        g.addEdge(wayRefs[i], wayRefs[i + 1]);
                    ++wayCount;
                }
                inWay = false;
                wayRefs.clear();
            }
        }
    }

    // Remove nodes that have no edges (isolated geometry points)
    // (Optional: keep all nodes so map looks complete)

    // (Optional: keep all nodes so map looks complete)

    std::cout << "[Parser] Nodes: " << g.size()
              << "  POIs: " << g.pois.size()
              << "  Highway ways: " << wayCount << "\n";

    return g.size() > 0;
}

// ── Demo graph: 8×8 grid (no OSM file needed) ─────────────────────────────────
void buildDemoGraph(Graph& g) {
    // Simulate a small area around Connaught Place (lat/lon grid)
    const int ROWS = 8, COLS = 8;
    const double LAT_STEP = 0.001; // ~111 m per step
    const double LON_STEP = 0.001;
    const double BASE_LAT = 28.630;
    const double BASE_LON = 77.215;

    // Create nodes
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            long long id = r * COLS + c;
            double lat = BASE_LAT + r * LAT_STEP;
            double lon = BASE_LON + c * LON_STEP;
            g.addNode(id, lat, lon);
        }
    }

    // Create grid edges (horizontal + vertical)
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            long long id = r * COLS + c;
            if (c + 1 < COLS) g.addEdge(id, id + 1);           // right
            if (r + 1 < ROWS) g.addEdge(id, id + COLS);        // up
        }
    }

    // Remove a few edges to make it more maze-like
    g.addEdge(0*COLS+2, 0*COLS+3); // already there; just a marker
    // Block some paths to force interesting routes
    // (edge removal is tricky post-facto; the grid is fine as-is for demo)

    std::cout << "[Demo] Built " << g.size() << "-node grid graph.\n";
}
