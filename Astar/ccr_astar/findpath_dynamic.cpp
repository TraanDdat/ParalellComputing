#include "findpath.h"
#include <iostream>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <cmath>
#include <algorithm>
#include <limits>
#include <memory>

using namespace std;

// ==========================================
// Cost and Search Structures
// ==========================================
struct CostVector {
    double distance;
    double travelTime;
};

struct SearchNode {
    NodeID id;
    CostVector g;
    CostVector f;

    shared_ptr<SearchNode> parent;
    bool active = true;
};

struct HeuristicEstimate {
    CostVector expected;
    CostVector uncertainty;
};

// ==========================================
// Priority Function
// ==========================================
const double W_DISTANCE = 0.5;
const double W_TIME = 0.5;

static double calculatePriority(const CostVector& f) {
    return W_DISTANCE * (f.distance / 1000.0)
         + W_TIME * (f.travelTime / 60.0);
}

struct Compare {
    bool operator()(
        const shared_ptr<SearchNode>& a,
        const shared_ptr<SearchNode>& b
    ) const {
        if (a->f.distance != b->f.distance)
            return a->f.distance > b->f.distance;
        return a->f.travelTime > b->f.travelTime;
    }
};

// ==========================================
// Dominance Check for Cost Vectors
// ==========================================
static bool dominates(
    const CostVector& a,
    const CostVector& b
) {
    constexpr double EPS = 1e-9;
    bool noWorse =
        a.distance <= b.distance + EPS &&
        a.travelTime <= b.travelTime + EPS;
    bool strictlyBetter =
        a.distance < b.distance - EPS ||
        a.travelTime < b.travelTime - EPS;
    return noWorse && strictlyBetter;
}

static bool dominatesOrEquals(
    const CostVector& a,
    const CostVector& b
) {
    constexpr double EPS = 1e-9;
    return a.distance <= b.distance + EPS &&
           a.travelTime <= b.travelTime + EPS;
}

// ==========================================
// Haversine Distance
// ==========================================
constexpr double EARTH_RADIUS_M = 6371000.0;
static double haversineDistance(
    const Coordinate& a,
    const Coordinate& b
) {
    constexpr double PI = 3.14159265358979323846;
    double lat1 = a.lat * PI / 180.0;
    double lat2 = b.lat * PI / 180.0;
    double dLat = (b.lat - a.lat) * PI / 180.0;
    double dLon = (b.lon - a.lon) * PI / 180.0;
    double h = sin(dLat / 2) * sin(dLat / 2)
             + cos(lat1) * cos(lat2)
             * sin(dLon / 2) * sin(dLon / 2);
    h = clamp(h, 0.0, 1.0);
    return 2.0 * EARTH_RADIUS_M * atan2(sqrt(h), sqrt(1.0 - h));
}

// ==========================================
// Dynamic Traffic Statistics
// ==========================================
struct TrafficStatistics {
    double meanSpeed = 0.0;
    double speedStdDev = 0.0;
};

static TrafficStatistics getTrafficStatistics(
    const RoadGraph& graph
) {
    TrafficStatistics stats;
    double sum = 0.0;
    double sumSquared = 0.0;
    size_t count = 0;
    for (const auto& [node, edges] : graph.adjacency) 
    {
        for (const auto& edge : edges) {
            if (edge.currentSpeed <= 0.0)
                continue;
            sum += edge.currentSpeed;
            sumSquared += edge.currentSpeed * edge.currentSpeed;
            count++;
        }
    }

    if (count == 0) return stats;
    stats.meanSpeed = sum / count;
    double variance =
        (sumSquared / count) -
        (stats.meanSpeed * stats.meanSpeed);
    stats.speedStdDev = sqrt(max(0.0, variance));
    return stats;
}

// ==========================================
// Dynamic and Uncertain Heuristic
// ==========================================
static HeuristicEstimate heuristic(
    const RoadGraph& graph,
    NodeID current,
    NodeID goal,
    const TrafficStatistics& traffic
) {
    double distance = haversineDistance(
        graph.nodes.at(current),
        graph.nodes.at(goal)
    );

    // Use current graph traffic state
    double estimatedSpeed = traffic.meanSpeed;
    if (estimatedSpeed <= 0.0)
        estimatedSpeed = 1.0;

    // Expected travel time
    double expectedTime = distance / estimatedSpeed;

    // Speed variation creates heuristic uncertainty
    double relativeUncertainty = traffic.speedStdDev / estimatedSpeed;
    double timeUncertainty = expectedTime * relativeUncertainty;

    return {
        {distance, expectedTime},
        {0.0, timeUncertainty}
    };
}

// ==========================================
// Sequential Multi-objective A*
// ==========================================
AStarResult findPathSequential(
    const RoadGraph& graph,
    NodeID start,
    NodeID goal
) {
    AStarResult result;
    if (!graph.nodes.count(start) ||
        !graph.nodes.count(goal)) {
        cerr << "Start or Goal node does not exist.\n";
        return result;
    }
    if (start == goal) {
        result.found = true;
        result.path.push_back(start);
        AStarPathResult solution;
        solution.path.push_back(start);
        result.pareto_paths.push_back(solution);
        return result;
    }

    // Dynamic traffic statistics
    const TrafficStatistics traffic = getTrafficStatistics(graph);

    // OPEN list and Pareto labels
    priority_queue<
        shared_ptr<SearchNode>,
        vector<shared_ptr<SearchNode>>,
        Compare
    > openList;

    unordered_map<
        NodeID,
        vector<shared_ptr<SearchNode>>
    > labels;

    // Initial node
    auto initial = make_shared<SearchNode>();
    initial->id = start;
    initial->g = {0.0, 0.0};
    HeuristicEstimate initialH = heuristic(graph, start, goal, traffic);
    initial->f = {
        initialH.expected.distance,
        initialH.expected.travelTime
    };

    #if USE_UNCERTAINTY
        initial->f.travelTime += initialH.uncertainty.travelTime;
    #endif

    labels[start].push_back(initial);
    openList.push(initial);

    // Sequential Multi-objective A*
    while (!openList.empty()) {
        auto current = openList.top();
        openList.pop();
        // Ignore labels removed by Pareto dominance
        if (!current->active)
            continue;

        // Goal reached
        if (current->id == goal) {
            continue;
        }
        result.expanded_nodes++;

        // Expand current node
        auto it = graph.adjacency.find(current->id);
        if (it == graph.adjacency.end())
            continue;
        for (const Edge& edge : it->second) {
            if (edge.distance < 0.0 ||
                edge.travelTime < 0.0 ||
                !graph.nodes.count(edge.to)) {
                continue;
            }
            NodeID neighbor = edge.to;
            CostVector tentativeG{
                current->g.distance + edge.distance,
                current->g.travelTime + edge.travelTime
            };
            auto& neighborLabels = labels[neighbor];

            // Check whether an existing label then dominates the new label
            bool dominated = false;
            for (const auto& oldLabel : neighborLabels) {
                if (!oldLabel->active) continue;
                if (dominatesOrEquals(oldLabel->g, tentativeG)) 
                {
                    dominated = true;
                    break;
                }
            }
            if (dominated)
                continue;

            // Remove labels dominated by new one
            for (const auto& oldLabel : neighborLabels) {
                if (oldLabel->active && dominates(tentativeG, oldLabel->g)) 
                {
                    oldLabel->active = false;
                }
            }
            neighborLabels.erase(
                remove_if(
                    neighborLabels.begin(),
                    neighborLabels.end(),
                    [](const auto& label) {
                        return !label->active;
                    }
                ),
                neighborLabels.end()
            );

            // Calculate vector heuristic
            HeuristicEstimate h =
                heuristic(graph, neighbor, goal, traffic);
            CostVector f{
                tentativeG.distance + h.expected.distance,
                tentativeG.travelTime + h.expected.travelTime
            };

            #if USE_UNCERTAINTY
                f.travelTime += h.uncertainty.travelTime;
            #endif

            // Create new label
            auto newLabel = make_shared<SearchNode>();
            newLabel->id = neighbor;
            newLabel->g = tentativeG;
            newLabel->f = f;
            newLabel->parent = current;
            neighborLabels.push_back(newLabel);
            openList.push(newLabel);
        }
    }

    // Build Pareto-optimal results
    auto goalIt = labels.find(goal);
    if (goalIt != labels.end()) {
        for (const auto& label : goalIt->second) {
            if (!label->active)
                continue;

            AStarPathResult solution;
            solution.total_distance = label->g.distance;
            solution.total_travel_time = label->g.travelTime;
            auto node = label;
            while (node != nullptr) {
                solution.path.push_back(node->id);
                node = node->parent;
            }
            reverse(
                solution.path.begin(),
                solution.path.end()
            );
            result.pareto_paths.push_back(solution);
        }
    }

    // Sort Pareto solutions by travel time
    sort(
        result.pareto_paths.begin(),
        result.pareto_paths.end(),
        [](const AStarPathResult& a,
        const AStarPathResult& b) {
            if (a.total_travel_time != b.total_travel_time)
                return a.total_travel_time < b.total_travel_time;
            return a.total_distance < b.total_distance;
        }
    );

    // Select fastest Pareto solution
    if (!result.pareto_paths.empty()) {
        result.found = true;
        const auto& best = result.pareto_paths.front();
        result.path = best.path;
        result.total_distance = best.total_distance;
        result.total_travel_time = best.total_travel_time;
    }

    return result;
}

// ==========================================
// Find Nearest Node
// ==========================================
NodeID findNearestNode(
    const RoadGraph& graph,
    double lat,
    double lon
) {
    NodeID nearest = -1;
    double minDistance = numeric_limits<double>::max();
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
