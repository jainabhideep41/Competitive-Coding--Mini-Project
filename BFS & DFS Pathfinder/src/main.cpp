// ─────────────────────────────────────────────────────────────────────────────
//  main.cpp  |  Entry point for the DAA BFS & DFS Map Pathfinder
// ─────────────────────────────────────────────────────────────────────────────
#include "map_parser.h"
#include "renderer.h"
#include <iostream>
#include <string>
#include <windows.h>   // for GetModuleFileNameW

// Returns the directory containing the running .exe  (e.g. "C:\...\bin\")
static std::string exeDir() {
    char buf[MAX_PATH];
    GetModuleFileNameA(nullptr, buf, MAX_PATH);
    std::string path(buf);
    auto pos = path.rfind('\\');
    return (pos != std::string::npos) ? path.substr(0, pos + 1) : "";
}

int main(int argc, char* argv[]) {
    std::cout << "╔══════════════════════════════════════════╗\n";
    std::cout << "║    BFS & DFS Map Pathfinder  (DAA)       ║\n";
    std::cout << "╚══════════════════════════════════════════╝\n\n";

    Graph g;

    // Check for --demo flag or missing map file → use built-in grid graph
    bool demoMode = (argc > 1 && std::string(argv[1]) == "--demo");

    if (!demoMode) {
        // Resolve path relative to the .exe so it works from any working dir
        std::string mapFile = exeDir() + "..\\data\\map.osm";
        if (argc > 1 && std::string(argv[1]) != "--demo") mapFile = argv[1];

        std::cout << "[Main] Loading map: " << mapFile << "\n";
        bool ok = parseOSM(mapFile, g);

        if (!ok || g.empty()) {
            std::cout << "[Main] Map not found or empty – switching to Demo mode.\n";
            std::cout << "       Run 'download_map.bat' to get the real Connaught Place map.\n\n";
            demoMode = true;
        }
    }

    if (demoMode) {
        std::cout << "[Main] Building 8×8 demo grid graph...\n";
        buildDemoGraph(g);
    }

    if (g.empty()) {
        std::cerr << "[Main] ERROR: Graph is empty. Nothing to display.\n";
        return 1;
    }

    std::cout << "[Main] Graph ready: " << g.size() << " nodes.\n";
    std::cout << "[Main] Launching visualizer window...\n\n";

    Renderer renderer(g, 1280, 720);
    renderer.run();

    return 0;
}
