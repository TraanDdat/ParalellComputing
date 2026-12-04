#include "findpath.h"

#include <iostream>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <cmath>
#include <algorithm>

using namespace std;

// ==========================================
// A* Search Node
// ==========================================
struct SearchNode {
    NodeID id;
    double g;
    double f;
};

struct Compare {
    bool operator()(const SearchNode& a,
                    const SearchNode& b) const {
        return a.f > b.f;
    }
};

// ==========================================
// Haversine Heuristic
// ==========================================
static double heuristic(const RoadGraph& graph,
                 NodeID from,
                 NodeID goal) {
    const auto& a = graph.nodes.at(from);
    const auto& b = graph.nodes.at(goal);
    const double PI = 3.14159265358979323846;
    const double R = 6371000.0;
    double lat1 = a.lat * PI / 180.0;
    double lat2 = b.lat * PI / 180.0;
    double dlat = (b.lat - a.lat) * PI / 180.0;
    double dlon = (b.lon - a.lon) * PI / 180.0;
    double h = sin(dlat / 2) * sin(dlat / 2) +
               cos(lat1) * cos(lat2) *
               sin(dlon / 2) * sin(dlon / 2);
    return 2.0 * R * asin(sqrt(h));
}

// ==========================================
// Sequential A*
// ==========================================
AStarResult findPath(const RoadGraph& graph,
                     NodeID start,
                     NodeID goal) {
    AStarResult result;
    if (!graph.nodes.count(start) ||
        !graph.nodes.count(goal)) {
        cerr << "Start or Goal node does not exist.\n";
        return result;
    }
    if (start == goal) {
        result.found = true;
        result.path.push_back(start);
        return result;
    }
    priority_queue<
        SearchNode,
        vector<SearchNode>,
        Compare
    > openList;
    unordered_map<NodeID, double> gScore;
    unordered_map<NodeID, NodeID> cameFrom;
    unordered_set<NodeID> closed;
    gScore[start] = 0.0;
    openList.push({
        start,
        0.0,
        heuristic(graph, start, goal)
    });
    while (!openList.empty()) {
        SearchNode current = openList.top();
        openList.pop();
        // Ignore outdated queue entries
        auto scoreIt = gScore.find(current.id);
        if (scoreIt == gScore.end() ||
            current.g > scoreIt->second) {
            continue;
        }

        if (current.id == goal) {
            result.found = true;
            result.total_distance = current.g;
            NodeID node = goal;
            result.path.push_back(node);
            while (node != start) {
                node = cameFrom.at(node);
                result.path.push_back(node);
            }
            reverse(result.path.begin(), result.path.end());
            return result;
        }
        if (!closed.insert(current.id).second)
            continue;

        result.expanded_nodes++;
        auto it = graph.adjacency.find(current.id);
        if (it == graph.adjacency.end())
            continue;

        for (const Edge& edge : it->second) {
            NodeID neighbor = edge.to;
            double tentativeG = current.g + edge.distance;
            auto scoreIt = gScore.find(neighbor);
            if (scoreIt == gScore.end() || tentativeG < scoreIt->second) 
            {
                gScore[neighbor] = tentativeG;
                cameFrom[neighbor] = current.id;
                // Reopen if a better path is discovered
                closed.erase(neighbor);
                double h = heuristic(
                    graph, neighbor, goal
                );
                openList.push({
                    neighbor,
                    tentativeG,
                    tentativeG + h
                });
            }
        }
    }
    return result;
}

NodeID findNearestNode(
    const RoadGraph& graph,
    double lat,
    double lon
) {
    NodeID nearest = -1;
    double minDistance = 1e18;
    for (const auto& [id, coord] : graph.nodes) {
        double dLat = coord.lat - lat;
        double dLon = coord.lon - lon;
        double distance = dLat * dLat + dLon * dLon;
        if (distance < minDistance) {
            minDistance = distance;
            nearest = id;
        }
    }
    return nearest;
}