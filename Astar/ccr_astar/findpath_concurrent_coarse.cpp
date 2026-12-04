
#include "findpath.h"

#include <iostream>
#include <unordered_map>
#include <vector>
#include <cmath>
#include <algorithm>
#include <limits>
#include <memory>
#include <thread>
#include <mutex>
#include <atomic>
#include "coarsegrainedset.h"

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
static double calculatePriority(const CostVector& f) {
    const double W_DISTANCE = 0.5;
    const double W_TIME = 0.5;

    return W_DISTANCE * (f.distance / 1000.0)
         + W_TIME * (f.travelTime / 60.0);
}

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
// Concurrent A*
// ==========================================
AStarResult findPathConcurrentCoarse(
    const RoadGraph& graph,
    NodeID start,
    NodeID goal,
    unsigned int numThreads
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
    unordered_map<NodeID, vector<shared_ptr<SearchNode>>> labels;
    CoarseGrainedOpenList<SearchNode> openList
    (
        [](const shared_ptr<SearchNode>& node) 
        {
            return calculatePriority(node->f);
        }
    );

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
    openList.add(initial);

    // Concurrent Multi-objective A*
    // Coarse-grained synchronization
    mutex stateMutex;
    atomic<size_t> outstanding{1};
    atomic<size_t> expandedNodes{0};

    unsigned int workerCount = max(1u, numThreads);

    auto worker = [&]() {
        while (true) 
        {
            shared_ptr<SearchNode> current;
            if (!openList.removeMin(current)) {
                // No queued label. Exit only when no worker has work queued
                // or in progress; otherwise another worker may insert labels
                if (outstanding.load(memory_order_acquire) == 0)
                    break;
                this_thread::yield();
                continue;
            }
            bool shouldExpand = false;
            {
                lock_guard<mutex> lock(stateMutex);

                if (current->active && current->id != goal)
                    shouldExpand = true;
            }
            if (shouldExpand) 
            {
                expandedNodes.fetch_add(1, memory_order_relaxed);
                auto it = graph.adjacency.find(current->id);
                if (it != graph.adjacency.end()) {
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
                        bool accepted = false;

                        // Calculate heuristic outside the critical section.
                        HeuristicEstimate h =
                            heuristic(graph, neighbor, goal, traffic);

                        CostVector f{
                            tentativeG.distance + h.expected.distance,
                            tentativeG.travelTime + h.expected.travelTime
                        };

                        #if USE_UNCERTAINTY
                            f.travelTime += h.uncertainty.travelTime;
                        #endif

                        // Create the new label outside the critical section.
                        auto newLabel = make_shared<SearchNode>();
                        newLabel->id = neighbor;
                        newLabel->g = tentativeG;
                        newLabel->f = f;
                        newLabel->parent = current;

                        {
                            // Coarse-grained lock protects the complete
                            // Pareto-label check/update transaction.
                            lock_guard<mutex> lock(stateMutex);

                            auto& neighborLabels = labels[neighbor];

                            bool dominated = false;
                            for (const auto& oldLabel : neighborLabels)
                            {
                                if (!oldLabel->active)
                                    continue;
                                if (dominatesOrEquals(oldLabel->g, tentativeG)) {
                                    dominated = true;
                                    break;
                                }
                            }

                            if (!dominated) {
                                // Deactivate labels dominated by the new one.
                                for (const auto& oldLabel : neighborLabels)
                                {
                                    if (oldLabel->active &&
                                        dominates(tentativeG, oldLabel->g)) {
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

                                neighborLabels.push_back(newLabel);

                                // Count the new task before publishing it to
                                // the Open List, preventing premature shutdown.
                                outstanding.fetch_add(1, memory_order_release);
                                accepted = true;
                            }
                        }
                        if (accepted)
                        {
                            openList.add(newLabel);
                        }

                    }
                }
            }
            outstanding.fetch_sub(1, memory_order_acq_rel);
        }
    };
    vector<thread> workers;
    workers.reserve(workerCount);
    for (unsigned int i = 0; i < workerCount; ++i)
    {
        workers.emplace_back(worker);
    }
    for (auto& thread : workers)
    {
        thread.join();
    }
    result.expanded_nodes = expandedNodes.load(memory_order_relaxed);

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