// ─────────────────────────────────────────────────────────────────────────────
//  renderer.cpp  |  SFML interactive visualizer – BFS & DFS on real map data
//
//  Controls:
//    Click node          → select source (green), then destination (red)
//    S / F               → search place by name
//    B                   → run BFS, animate
//    D                   → run DFS, animate
//    R                   → reset (clear selection)
//    + / -               → increase / decrease animation speed
//    Scroll wheel        → zoom in / out (centred on mouse)
//    Space + left drag   → pan the map (laptop-friendly)
//    Middle-click drag   → pan the map
//    Arrow keys          → pan the map
//    F11                 → toggle fullscreen
//    Esc                 → quit
// ─────────────────────────────────────────────────────────────────────────────
#include "renderer.h"
#include <cmath>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <algorithm>

// ─────────────────────────────────────────────────────────────────────────────
//  Constructor
// ─────────────────────────────────────────────────────────────────────────────
Renderer::Renderer(Graph& graph, int width, int height)
    : g(graph), winW(width), winH(height) {}

// ─────────────────────────────────────────────────────────────────────────────
//  Map projection  lat/lon → screen pixel
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::projectNodes() {
    if (g.empty()) return;

    double minLat, maxLat, minLon, maxLon;
    g.bounds(minLat, maxLat, minLon, maxLon);

    double latRange = maxLat - minLat;
    double lonRange = maxLon - minLon;
    if (latRange < 1e-12) latRange = 1e-12;
    if (lonRange < 1e-12) lonRange = 1e-12;

    // Maintain aspect ratio so the map isn't stretched
    float padding = 60.f;
    float availW  = winW - 2.f * padding;
    float availH  = winH - 2.f * padding - 80.f;

    float scaleX = availW / (float)lonRange;
    float scaleY = availH / (float)latRange;
    float scale  = std::min(scaleX, scaleY);

    float mapW = (float)lonRange * scale;
    float mapH = (float)latRange * scale;
    float offX = padding + (availW - mapW) / 2.f;
    float offY = padding + (availH - mapH) / 2.f;

    for (auto& node : g.nodes) {
        node.x = offX + (float)((node.lon - minLon) / lonRange * mapW);
        node.y = offY + mapH - (float)((node.lat - minLat) / latRange * mapH);
    }
    for (auto& poi : g.pois) {
        poi.x = offX + (float)((poi.lon - minLon) / lonRange * mapW);
        poi.y = offY + mapH - (float)((poi.lat - minLat) / latRange * mapH);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Pre-build edge vertex array (drawn every frame cheaply)
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::buildEdgeArray() {
    edgeVA.clear();
    edgeVA.setPrimitiveType(sf::Lines);

    for (int u = 0; u < g.size(); ++u) {
        for (const auto& e : g.adj[u]) {
            if (e.to > u) {
                sf::Vertex a, b;
                a.position = {g.nodes[u].x, g.nodes[u].y};
                b.position = {g.nodes[e.to].x, g.nodes[e.to].y};
                a.color = b.color = colEdge();
                edgeVA.append(a);
                edgeVA.append(b);
            }
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Convert window pixel → world coord (accounts for current view/zoom/pan)
// ─────────────────────────────────────────────────────────────────────────────
sf::Vector2f Renderer::windowToWorld(sf::RenderWindow& win, int px, int py) const {
    return win.mapPixelToCoords(sf::Vector2i(px, py), mapView);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Find nearest node to a mouse click (in world coords)
// ─────────────────────────────────────────────────────────────────────────────
int Renderer::findNearestNode(float mx, float my, bool enforceThreshold) const {
    int   best  = -1;
    float bestD = 1e30f;
    for (int i = 0; i < g.size(); ++i) {
        if (g.adj[i].empty()) continue; // Ignore isolated points

        float dx = g.nodes[i].x - mx;
        float dy = g.nodes[i].y - my;
        float d  = dx * dx + dy * dy;
        if (d < bestD) { bestD = d; best = i; }
    }
    if (!enforceThreshold) return best;
    
    // Accept click within 20 px (in world space; scales with zoom)
    float threshold = 20.f * zoomLevel;
    return (std::sqrt(bestD) < threshold) ? best : -1;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Resolve a human-readable name for a node index
//  Priority: node.name → nearest POI within 300 m → fallback text
// ─────────────────────────────────────────────────────────────────────────────
std::string Renderer::resolveNodeName(int nodeIdx) const {
    if (nodeIdx < 0 || nodeIdx >= g.size()) return "Unknown";

    // 1. Check if graph node itself has a name
    if (!g.nodes[nodeIdx].name.empty())
        return g.nodes[nodeIdx].name;

    // 2. Find nearest POI using Haversine distance on lat/lon
    double nodeLat = g.nodes[nodeIdx].lat;
    double nodeLon = g.nodes[nodeIdx].lon;

    double bestDist = 1e18;
    int    bestPOI  = -1;

    for (int i = 0; i < (int)g.pois.size(); ++i) {
        double d = Graph::haversine(nodeLat, nodeLon,
                                     g.pois[i].lat, g.pois[i].lon);
        if (d < bestDist) {
            bestDist = d;
            bestPOI  = i;
        }
    }

    // 3. Accept POI if within approximately 300 metres (0.3 km)
    if (bestPOI >= 0 && bestDist <= 0.3)
        return g.pois[bestPOI].name;

    return "Unnamed road node";
}

// ─────────────────────────────────────────────────────────────────────────────
//  Start algorithm, record results for animation
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::startAlgorithm(bool useBFS) {
    isBFS      = useBFS;
    animStep   = 0;
    lastResult = useBFS ? bfs(g, srcIdx, dstIdx) : dfs(g, srcIdx, dstIdx);
    state      = AppState::ANIMATING;
    animClock.restart();

    std::cout << "[" << (useBFS ? "BFS" : "DFS") << "] "
              << "Nodes visited: " << lastResult.nodesVisited
              << "  Path hops: "   << (lastResult.found ? (int)lastResult.path.size()-1 : 0)
              << "  Distance: "    << std::fixed << std::setprecision(3)
              << lastResult.totalDist << " km\n";
}

// ─────────────────────────────────────────────────────────────────────────────
//  Update animation step
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::update() {
    if (state != AppState::ANIMATING) return;

    if (animClock.getElapsedTime().asMilliseconds() >= 30) {
        animStep += animSpeed;
        animClock.restart();
        if (animStep >= (int)lastResult.visitOrder.size()) {
            animStep = (int)lastResult.visitOrder.size();
            state    = AppState::DONE;
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Draw helpers
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::drawNode(sf::RenderWindow& win, int idx, sf::Color col, float r) {
    sf::CircleShape c(r);
    c.setFillColor(col);
    c.setPosition(g.nodes[idx].x - r, g.nodes[idx].y - r);
    win.draw(c);
}

void Renderer::drawNodeHighlight(sf::RenderWindow& win, int idx, sf::Color col, float r) {
    sf::CircleShape ring(r + 3.f);
    ring.setFillColor(sf::Color::Transparent);
    ring.setOutlineThickness(2.f);
    ring.setOutlineColor(col);
    ring.setPosition(g.nodes[idx].x - (r + 3.f), g.nodes[idx].y - (r + 3.f));
    win.draw(ring);
    drawNode(win, idx, col, r);
}

// ─────────────────────────────────────────────────────────────────────────────
//  World-space labels beside source/destination markers
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::drawWorldLabels(sf::RenderWindow& win) {
    if (!fontOK) return;

    auto drawLabel = [&](int nodeIdx, const std::string& name, sf::Color col) {
        if (nodeIdx < 0 || name.empty()) return;

        sf::Text label;
        label.setFont(font);
        label.setString(name);
        label.setCharacterSize(11);
        label.setScale(zoomLevel, zoomLevel);
        label.setFillColor(col);

        float offsetX = 12.f * zoomLevel;
        float offsetY = -8.f * zoomLevel;
        label.setPosition(g.nodes[nodeIdx].x + offsetX,
                          g.nodes[nodeIdx].y + offsetY);

        // Small dark background behind label for readability
        sf::FloatRect bounds = label.getGlobalBounds();
        sf::RectangleShape bg({bounds.width + 6.f * zoomLevel,
                               bounds.height + 4.f * zoomLevel});
        bg.setFillColor(sf::Color(10, 10, 20, 180));
        bg.setPosition(bounds.left - 3.f * zoomLevel,
                       bounds.top  - 2.f * zoomLevel);
        win.draw(bg);
        win.draw(label);
    };

    drawLabel(srcIdx, srcName, sf::Color(0, 255, 127, 220));
    drawLabel(dstIdx, dstName, sf::Color(255, 68, 68, 220));
}

// ─────────────────────────────────────────────────────────────────────────────
//  HUD info panel (always drawn in screen/UI space, unaffected by map zoom)
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::drawHUD(sf::RenderWindow& win) {
    // Switch to default (unzoomed) view for HUD
    sf::View uiView = win.getDefaultView();
    win.setView(uiView);

    // ── Text helper ───────────────────────────────────────────────────────────
    auto mkText = [&](const std::string& s, float x, float y, unsigned sz,
                      sf::Color col = sf::Color::White) {
        sf::Text t;
        t.setFont(font);
        t.setString(s);
        t.setCharacterSize(sz);
        t.setFillColor(col);
        t.setPosition(x, y);
        win.draw(t);
    };

    // ── Pre-compute panel height based on current state ───────────────────────
    float panelH = 45.f;  // title + separator

    // State-specific section
    if (state == AppState::ANIMATING || state == AppState::DONE) {
        panelH += 48.f;   // algorithm name + explored count
        if (state == AppState::DONE)
            panelH += lastResult.found ? 50.f : 25.f;
        panelH += 20.f;   // speed line
    } else {
        panelH += 25.f;   // single status line
    }

    // Source/destination name lines
    if (srcIdx >= 0) panelH += 20.f;
    if (dstIdx >= 0) panelH += 20.f;

    // Controls section + stats + padding
    panelH += 110.f;

    // ── Background panel ──────────────────────────────────────────────────────
    sf::RectangleShape panel({340.f, panelH});
    panel.setFillColor(sf::Color(10, 10, 20, 210));
    panel.setOutlineColor(sf::Color(80, 80, 120));
    panel.setOutlineThickness(1.f);
    panel.setPosition(10.f, 10.f);
    win.draw(panel);

    // ── Title ─────────────────────────────────────────────────────────────────
    float y = 15.f;
    mkText("BFS & DFS Map Pathfinder", 18.f, y, 16, sf::Color(180, 200, 255));
    y += 24.f;

    // ── Separator (drawn rectangle – no Unicode encoding artifacts) ───────────
    sf::RectangleShape sep({310.f, 1.f});
    sep.setFillColor(sf::Color(60, 70, 100));
    sep.setPosition(18.f, y);
    win.draw(sep);
    y += 10.f;

    // ── State-specific content ────────────────────────────────────────────────
    switch (state) {
    case AppState::IDLE:
        mkText("Click a node to set SOURCE", 18.f, y, 13, sf::Color(0, 255, 127));
        y += 20.f;
        break;
    case AppState::SOURCE_SELECTED:
        mkText("Source set! Click DESTINATION", 18.f, y, 13, sf::Color(255, 180, 0));
        y += 20.f;
        break;
    case AppState::READY:
        mkText("Ready! Press B for BFS, D for DFS", 18.f, y, 13, sf::Color(0, 229, 255));
        y += 20.f;
        break;
    case AppState::ANIMATING:
    case AppState::DONE: {
        std::string algo = isBFS ? "BFS (Breadth-First)" : "DFS (Depth-First)";
        sf::Color   ac   = isBFS ? colPathBFS() : colPathDFS();
        mkText("Algorithm: " + algo, 18.f, y, 13, ac);
        y += 22.f;

        std::ostringstream ss;
        ss << "Nodes explored: " << std::min(animStep, lastResult.nodesVisited)
           << " / " << lastResult.nodesVisited;
        mkText(ss.str(), 18.f, y, 13);
        y += 22.f;

        if (state == AppState::DONE) {
            if (lastResult.found) {
                std::ostringstream ps;
                ps << "Path hops: " << (int)lastResult.path.size()-1;
                mkText(ps.str(), 18.f, y, 13, sf::Color(255, 230, 100));
                y += 22.f;

                std::ostringstream ds;
                ds << "Distance: " << std::fixed << std::setprecision(3)
                   << lastResult.totalDist << " km";
                mkText(ds.str(), 18.f, y, 13, sf::Color(255, 230, 100));
                y += 22.f;
            } else {
                mkText("No path found!", 18.f, y, 13, sf::Color(255, 80, 80));
                y += 22.f;
            }
        }

        std::ostringstream speedSS;
        speedSS << "Speed: " << animSpeed << "x   (+/- to adjust)";
        mkText(speedSS.str(), 18.f, y, 11, sf::Color(100, 120, 160));
        y += 18.f;
        break;
    }
    }

    // ── Selected source / destination names ───────────────────────────────────
    if (srcIdx >= 0 && !srcName.empty()) {
        mkText("Source: " + srcName, 18.f, y, 12, colSrc());
        y += 18.f;
    }
    if (dstIdx >= 0 && !dstName.empty()) {
        mkText("Dest: " + dstName, 18.f, y, 12, colDst());
        y += 18.f;
    }

    // ── Controls separator ────────────────────────────────────────────────────
    y += 4.f;
    sf::RectangleShape sep2({310.f, 1.f});
    sep2.setFillColor(sf::Color(60, 70, 100));
    sep2.setPosition(18.f, y);
    win.draw(sep2);
    y += 8.f;

    // ── Controls help ─────────────────────────────────────────────────────────
    mkText("Click: Source / Destination", 18.f, y, 11, sf::Color(140, 140, 160));
    y += 16.f;
    mkText("S: Search   B: BFS   D: DFS", 18.f, y, 11, sf::Color(140, 140, 160));
    y += 16.f;
    mkText("R: Reset   F11: Fullscreen", 18.f, y, 11, sf::Color(140, 140, 160));
    y += 16.f;
    mkText("Scroll: Zoom   Space+Drag: Pan", 18.f, y, 11, sf::Color(140, 140, 160));
    y += 16.f;

    // ── Graph stats ───────────────────────────────────────────────────────────
    std::ostringstream gs;
    gs << "Map: " << g.size() << " nodes, " << g.pois.size() << " POIs, "
       << edgeVA.getVertexCount()/2 << " edges";
    mkText(gs.str(), 18.f, y, 11, sf::Color(90, 100, 130));

    // ── Search overlay (centred on screen) ────────────────────────────────────
    if (isSearching) {
        float viewW = uiView.getSize().x;
        float sw = 500.f;
        float sx = viewW / 2.f - sw / 2.f;

        sf::RectangleShape sBox({sw, 220.f});
        sBox.setFillColor(sf::Color(20, 20, 30, 245));
        sBox.setOutlineColor(sf::Color(100, 150, 255));
        sBox.setOutlineThickness(2.f);
        sBox.setPosition(sx, 50.f);
        win.draw(sBox);

        mkText("Search Place (Enter to select, Esc to cancel):",
               sx + 20.f, 60.f, 14, sf::Color(180, 200, 255));
        mkText("> " + searchQuery + "_", sx + 20.f, 85.f, 16, sf::Color::White);

        float sy = 120.f;
        for (int i = 0; i < (int)searchResults.size(); ++i) {
            int poiIdx = searchResults[i];
            std::string name = g.pois[poiIdx].name;
            sf::Color c = (i == searchSelectedIndex)
                            ? sf::Color(0, 255, 127)
                            : sf::Color(200, 200, 200);
            mkText((i == searchSelectedIndex ? "-> " : "   ") + name,
                   sx + 20.f, sy, 14, c);
            sy += 20.f;
        }
        if (searchResults.empty() && !searchQuery.empty()) {
            mkText("No matches found.", sx + 20.f, sy, 14, sf::Color(150, 150, 150));
        }
    }

    // Restore map view after drawing HUD
    win.setView(mapView);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Render one frame
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::render(sf::RenderWindow& win) {
    win.clear(colBG());

    // All map drawing uses mapView (zoomed/panned)
    win.setView(mapView);

    // 1. Draw all road edges
    win.draw(edgeVA);

    // 2. Overlay visited nodes (animated)
    // Scale radius by zoomLevel so circles stay the same visual size at any zoom
    float vr = 3.f * zoomLevel;
    sf::Color visitCol = isBFS ? colVisitBFS() : colVisitDFS();
    int limit = std::min(animStep, (int)lastResult.visitOrder.size());
    for (int i = 0; i < limit; ++i) {
        drawNode(win, lastResult.visitOrder[i], visitCol, vr);
    }

    // 3. Draw final path
    if ((state == AppState::DONE || state == AppState::ANIMATING) && lastResult.found) {
        if (state == AppState::DONE) {
            sf::Color pathCol = isBFS ? colPathBFS() : colPathDFS();
            sf::VertexArray pathVA(sf::Lines);
            for (int i = 0; i + 1 < (int)lastResult.path.size(); ++i) {
                int u = lastResult.path[i], v = lastResult.path[i+1];
                sf::Vertex a, b;
                a.position = {g.nodes[u].x, g.nodes[u].y};
                b.position = {g.nodes[v].x, g.nodes[v].y};
                a.color = b.color = pathCol;
                pathVA.append(a); pathVA.append(b);
            }
            win.draw(pathVA);

            for (int idx : lastResult.path)
                drawNode(win, idx, pathCol, 4.f * zoomLevel);
        }
    }

    // 4. Source and destination highlights
    float hr = (NODE_RADIUS + 2.f) * zoomLevel;
    if (srcIdx >= 0) drawNodeHighlight(win, srcIdx, colSrc(), hr);
    if (dstIdx >= 0) drawNodeHighlight(win, dstIdx, colDst(), hr);

    // 5. World-space labels beside the markers (drawn in mapView)
    drawWorldLabels(win);

    // 6. HUD (switches to UI view internally, then restores mapView)
    if (fontOK) drawHUD(win);
    else win.setView(mapView);

    win.display();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Event handling
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::handleClick(sf::RenderWindow& win, float mx, float my) {
    int node = findNearestNode(mx, my);
    if (node < 0) return;

    if (state == AppState::IDLE || state == AppState::DONE) {
        srcIdx = node;
        dstIdx = -1;
        srcName = resolveNodeName(srcIdx);
        dstName.clear();
        state  = AppState::SOURCE_SELECTED;
        lastResult = PathResult{};
        animStep   = 0;
    } else if (state == AppState::SOURCE_SELECTED) {
        if (node == srcIdx) return;
        dstIdx = node;
        dstName = resolveNodeName(dstIdx);
        state  = AppState::READY;
    } else if (state == AppState::READY) {
        dstIdx = node;
        dstName = resolveNodeName(dstIdx);
    }
}

void Renderer::handleKey(sf::Keyboard::Key key) {
    if (isSearching) {
        if (key == sf::Keyboard::Escape) {
            isSearching = false;
        } else if (key == sf::Keyboard::Up) {
            if (searchSelectedIndex > 0) searchSelectedIndex--;
        } else if (key == sf::Keyboard::Down) {
            if (searchSelectedIndex + 1 < (int)searchResults.size()) searchSelectedIndex++;
        } else if (key == sf::Keyboard::Enter) {
            if (!searchResults.empty() && searchSelectedIndex < (int)searchResults.size()) {
                int bestPoiIdx = searchResults[searchSelectedIndex];
                std::string poiName = g.pois[bestPoiIdx].name;
                int node = findNearestNode(g.pois[bestPoiIdx].x, g.pois[bestPoiIdx].y, false);
                if (node >= 0) {
                    if (state == AppState::IDLE || state == AppState::DONE) {
                        srcIdx = node;
                        dstIdx = -1;
                        srcName = poiName;
                        dstName.clear();
                        state  = AppState::SOURCE_SELECTED;
                        lastResult = PathResult{};
                        animStep   = 0;
                    } else if (state == AppState::SOURCE_SELECTED) {
                        if (node != srcIdx) {
                            dstIdx = node;
                            dstName = poiName;
                            state  = AppState::READY;
                        }
                    } else if (state == AppState::READY) {
                        dstIdx = node;
                        dstName = poiName;
                    }
                }
            }
            isSearching = false;
        }
        return; // Block other keys while searching
    }

    switch (key) {
    case sf::Keyboard::B:
        if (state == AppState::READY || state == AppState::ANIMATING || state == AppState::DONE)
            startAlgorithm(true);
        break;
    case sf::Keyboard::D:
        if (state == AppState::READY || state == AppState::ANIMATING || state == AppState::DONE)
            startAlgorithm(false);
        break;
    case sf::Keyboard::R:
        srcIdx = dstIdx = -1;
        srcName.clear();
        dstName.clear();
        searchQuery.clear();
        searchResults.clear();
        searchSelectedIndex = 0;
        state  = AppState::IDLE;
        lastResult = PathResult{};
        animStep   = 0;
        break;
    case sf::Keyboard::Add:
    case sf::Keyboard::Equal:
        animSpeed = std::min(animSpeed + 1, 50);
        break;
    case sf::Keyboard::Subtract:
    case sf::Keyboard::Hyphen:
        animSpeed = std::max(animSpeed - 1, 1);
        break;
    case sf::Keyboard::S:
    case sf::Keyboard::F:
        if (!isSearching) {
            isSearching = true;
            ignoreNextText = true;
            searchQuery = "";
            searchResults.clear();
            searchSelectedIndex = 0;
        }
        break;
    case sf::Keyboard::F11:
        fullscreenToggled = true;
        break;
    // Arrow keys for panning (WASD avoided – D=DFS, B=BFS, R=Reset)
    case sf::Keyboard::Left:  mapView.move(-20.f * zoomLevel, 0); break;
    case sf::Keyboard::Right: mapView.move( 20.f * zoomLevel, 0); break;
    case sf::Keyboard::Up:    mapView.move(0, -20.f * zoomLevel); break;
    case sf::Keyboard::Down:  mapView.move(0,  20.f * zoomLevel); break;
    default: break;
    }
}

void Renderer::handleEvents(sf::RenderWindow& win) {
    sf::Event ev;
    while (win.pollEvent(ev)) {
        switch (ev.type) {

        case sf::Event::Closed:
            win.close();
            break;

        // ── Key pressed ───────────────────────────────────────────────────────
        case sf::Event::KeyPressed:
            if (ev.key.code == sf::Keyboard::Space && !isSearching) {
                spaceHeld = true;
            } else if (!isSearching && ev.key.code == sf::Keyboard::Escape) {
                win.close();
            } else {
                handleKey(ev.key.code);
            }
            break;

        // ── Key released ──────────────────────────────────────────────────────
        case sf::Event::KeyReleased:
            if (ev.key.code == sf::Keyboard::Space) {
                spaceHeld = false;
                if (spaceWasDragging) {
                    isPanning = false;
                    spaceWasDragging = false;
                }
            }
            break;

        // ── Text input (for search overlay) ───────────────────────────────────
        case sf::Event::TextEntered:
            if (isSearching) {
                if (ignoreNextText) {
                    ignoreNextText = false;
                    break;
                }
                if (ev.text.unicode == '\b') { // Backspace
                    if (!searchQuery.empty()) {
                        searchQuery.pop_back();
                        updateSearchResults();
                    }
                } else if (ev.text.unicode < 128 && ev.text.unicode >= 32) {
                    searchQuery += static_cast<char>(ev.text.unicode);
                    updateSearchResults();
                }
            }
            break;

        // ── Mouse wheel → zoom centred on cursor ──────────────────────────────
        case sf::Event::MouseWheelScrolled: {
            if (ev.mouseWheelScroll.wheel == sf::Mouse::VerticalWheel) {
                float factor = (ev.mouseWheelScroll.delta > 0) ? 0.85f : 1.0f / 0.85f;
                // Clamp zoom: max 10x in, max 1x out (fit view)
                float newZoom = zoomLevel * factor;
                if (newZoom < 0.05f) newZoom = 0.05f;
                if (newZoom > 1.5f)  newZoom = 1.5f;
                factor    = newZoom / zoomLevel;
                zoomLevel = newZoom;

                // Zoom centred on mouse position
                sf::Vector2f before = win.mapPixelToCoords(
                    sf::Vector2i(ev.mouseWheelScroll.x, ev.mouseWheelScroll.y), mapView);
                mapView.zoom(factor);
                sf::Vector2f after = win.mapPixelToCoords(
                    sf::Vector2i(ev.mouseWheelScroll.x, ev.mouseWheelScroll.y), mapView);
                mapView.move(before - after); // recentre on cursor
            }
            break;
        }

        // ── Mouse press ───────────────────────────────────────────────────────
        case sf::Event::MouseButtonPressed:
            if (ev.mouseButton.button == sf::Mouse::Middle) {
                // Middle-click drag → pan
                isPanning    = true;
                lastMousePos = sf::Vector2i(ev.mouseButton.x, ev.mouseButton.y);
            } else if (ev.mouseButton.button == sf::Mouse::Left) {
                if (spaceHeld) {
                    // Space + Left click → pan (laptop-friendly)
                    isPanning        = true;
                    spaceWasDragging = true;
                    lastMousePos     = sf::Vector2i(ev.mouseButton.x, ev.mouseButton.y);
                } else {
                    // Normal left click → select source/destination node
                    sf::Vector2f world = windowToWorld(win, ev.mouseButton.x, ev.mouseButton.y);
                    handleClick(win, world.x, world.y);
                }
            }
            break;

        // ── Mouse release ─────────────────────────────────────────────────────
        case sf::Event::MouseButtonReleased:
            if (ev.mouseButton.button == sf::Mouse::Middle) {
                isPanning = false;
            } else if (ev.mouseButton.button == sf::Mouse::Left && spaceWasDragging) {
                isPanning = false;
            }
            break;

        // ── Mouse move → pan if dragging ──────────────────────────────────────
        case sf::Event::MouseMoved:
            if (isPanning) {
                sf::Vector2i cur(ev.mouseMove.x, ev.mouseMove.y);
                sf::Vector2f delta(
                    (float)(lastMousePos.x - cur.x) * zoomLevel,
                    (float)(lastMousePos.y - cur.y) * zoomLevel
                );
                mapView.move(delta);
                lastMousePos = cur;
            }
            break;

        default: break;
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Main render loop
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::run() {
    // Load font once (class member – survives window recreation on F11)
    fontOK = font.loadFromFile("assets/arial.ttf")           ||
             font.loadFromFile("C:/Windows/Fonts/arial.ttf") ||
             font.loadFromFile("C:/Windows/Fonts/Arial.ttf") ||
             font.loadFromFile("C:/Windows/Fonts/calibri.ttf");
    if (!fontOK)
        std::cerr << "[Warning] Font not loaded - HUD text disabled.\n";

    projectNodes();
    buildEdgeArray();

    // Create initial windowed window
    sf::RenderWindow window(
        sf::VideoMode(winW, winH),
        "BFS & DFS Map Pathfinder  |  DAA Project",
        sf::Style::Titlebar | sf::Style::Close
    );
    window.setFramerateLimit(60);

    // Initialise map view to match the window exactly (zoom=1 = full fit)
    mapView = window.getDefaultView();

    std::cout << "\n=== Controls ===\n"
              << "  Click        : Select source then destination node\n"
              << "  S / F        : Search place by name\n"
              << "  B            : Run BFS\n"
              << "  D            : Run DFS\n"
              << "  Scroll wheel : Zoom in / out (centred on cursor)\n"
              << "  Space + Drag : Pan the map (laptop trackpad)\n"
              << "  Middle drag  : Pan the map\n"
              << "  Arrow keys   : Pan the map\n"
              << "  +/-          : Adjust animation speed\n"
              << "  R            : Reset\n"
              << "  F11          : Toggle fullscreen\n"
              << "  Esc          : Quit\n\n";

    while (window.isOpen()) {
        handleEvents(window);

        // ── Fullscreen toggle (SFML 2.x requires window recreation) ───────────
        if (fullscreenToggled) {
            fullscreenToggled = false;
            isFullscreen = !isFullscreen;

            // Remember current view centre so we can restore it
            sf::Vector2f centre = mapView.getCenter();

            // Stop any panning in progress
            isPanning = false;
            spaceWasDragging = false;

            if (isFullscreen) {
                window.create(sf::VideoMode::getDesktopMode(),
                              "BFS & DFS Map Pathfinder  |  DAA Project",
                              sf::Style::Fullscreen);
            } else {
                window.create(sf::VideoMode(winW, winH),
                              "BFS & DFS Map Pathfinder  |  DAA Project",
                              sf::Style::Titlebar | sf::Style::Close);
            }
            window.setFramerateLimit(60);

            // Reset view to new window size, reapply cumulative zoom and centre
            mapView = window.getDefaultView();
            mapView.zoom(zoomLevel);
            mapView.setCenter(centre);
        }

        update();
        render(window);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Search – improved result ranking (prefix matches first, deduplicated)
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::updateSearchResults() {
    searchResults.clear();
    if (searchQuery.empty()) return;

    std::string q = searchQuery;
    std::transform(q.begin(), q.end(), q.begin(), ::tolower);

    std::vector<int> prefixMatches;
    std::vector<int> substringMatches;

    for (int i = 0; i < (int)g.pois.size(); ++i) {
        std::string name = g.pois[i].name;
        std::transform(name.begin(), name.end(), name.begin(), ::tolower);

        // Helper: check if this POI name already appears in a list
        auto isDup = [&](const std::vector<int>& list) {
            for (int idx : list)
                if (g.pois[idx].name == g.pois[i].name) return true;
            return false;
        };

        size_t pos = name.find(q);
        if (pos == 0) {
            // Prefix match (highest priority)
            if (!isDup(prefixMatches))
                prefixMatches.push_back(i);
        } else if (pos != std::string::npos) {
            // Substring match
            if (!isDup(substringMatches) && !isDup(prefixMatches))
                substringMatches.push_back(i);
        }
    }

    // Prefix matches first, then substring matches – max 5
    for (int idx : prefixMatches) {
        searchResults.push_back(idx);
        if (searchResults.size() >= 5) break;
    }
    if (searchResults.size() < 5) {
        for (int idx : substringMatches) {
            searchResults.push_back(idx);
            if (searchResults.size() >= 5) break;
        }
    }
    searchSelectedIndex = 0;
}
