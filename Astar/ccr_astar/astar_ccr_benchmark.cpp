#include <iostream>
#include <chrono>
#include <string>
#include <cstdlib>
#include <cmath>
#include "graph.h"
#include "osm_loader.h"
#include "findpath.h"
#include "benchmark.h"
#include "html_export.h"
#include "http_server.h"
#include "traffic_api.h"
#include "route_export.h"

using namespace std;

int main() {
    const string filename = "C:\\workspace\\04_LEARNING\\miniproject\\ParalellComputing\\Astar\\osm\\Saigon.osm.pbf";

    // Load OSM and build graph
    cout << "\nLoading OSM graph...\n";
    RoadGraph graph = loadRoadGraph(filename);
    cout << "Graph loaded successfully.\n";

    // Select Start and Goal
    NodeID start = findNearestNode(graph, 10.80144, 106.71132);
    NodeID goal = findNearestNode(graph, 10.823100, 106.629700);
    if (start < 0 || goal < 0) 
    {
        cerr << "Cannot find Start or Goal node.\n";
        return 1;
    }
    cout << "\nStart: " << start << '\n';
    cout << "Goal : " << goal << '\n';

    // normal route - osm base speed
    cout << "\n========== NORMAL ROUTE ==========\n";
    updateTraffic(graph, 1.0);
    AStarResult normalResult = runAStarBenchmark(graph, start, goal, "normal");
    if (!normalResult.found) 
    {
        cerr << "No normal path found!\n";
        return 1;
    }
    cout << "Distance: " << normalResult.total_distance << " m\n";
    cout << "Travel time: " << normalResult.total_travel_time << " s\n";
    cout << "Expanded nodes: " << normalResult.expanded_nodes << '\n';

    // get tomtom api key
    const char* key = "PRbz0LUvgfTSGkyg770UfYGmhg55FpGw";
    if (key == nullptr || *key == '\0') 
    {
        cerr << "\nMissing TOMTOM_API_KEY environment variable.\n";
        return 1;
    }
    string apiKey(key);
    string trafficError;

    // update osm graph with tomtom traffic
    cout << "\n========== TOMTOM TRAFFIC UPDATE ==========\n";
    size_t updatedEdges = updateGraphWithTomTomTraffic(
        graph,
        normalResult.path,
        apiKey,
        trafficError,
        50,       // Maximum API sampling points
        50.0      // Edge matching distance
    );

    if (!trafficError.empty()) 
    {
        cerr << "TomTom error:\n" << trafficError << '\n';
    }

    size_t changedEdges = 0;
    for (const auto& [node, edges] : graph.adjacency) {
        for (const auto& edge : edges) {
            if (std::abs(edge.currentSpeed - edge.speed) > 0.001) {
                changedEdges++;
            }
        }
    }
    cout << "Updated OSM edges: " << updatedEdges << '\n';
    cout << "Edges with changed speed: " << changedEdges << '\n';

    // traffic-real route
    cout << "\n========== traffic-real route ==========\n";
    AStarResult trafficResult = runAStarBenchmark(graph, start, goal, "traffic");
    if (!trafficResult.found) 
    {
        cerr << "No traffic-aware path found!\n";
        return 1;
    }

    cout << "Distance: " << trafficResult.total_distance << " m\n";
    cout << "Travel time: " << trafficResult.total_travel_time << " s\n";
    cout << "Expanded nodes: " << trafficResult.expanded_nodes << '\n';

    // compare both routes
    cout << "\n========== TRAFFIC COMPARISON ==========\n";
    cout << "Normal distance: " << normalResult.total_distance << " m\n";
    cout << "Traffic distance: " << trafficResult.total_distance << " m\n";
    cout << "Distance difference: " << trafficResult.total_distance - normalResult.total_distance << " m\n";
    cout << "\nNormal travel time: " << normalResult.total_travel_time << " s\n";
    cout << "Traffic travel time: " << trafficResult.total_travel_time << " s\n";
    cout << "Travel time difference: " << trafficResult.total_travel_time - normalResult.total_travel_time << " s\n";

    // export two routes to html
    exportTwoPathsToHTML(
        graph,
        normalResult.path,
        trafficResult.path,
        "out/astar_route.html"
    );
    exportPathNodesToCSV(
        graph,
        normalResult.path,
        "out/normal_route_nodes.csv"
    );
    exportPathNodesToCSV(
        graph,
        trafficResult.path,
        "out/traffic_route_nodes.csv"
    );
    cout << "\nHTML exported successfully!\n";

    // start http server
    startHttpServer();
    return 0;
}