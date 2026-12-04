
#ifndef FINDPATH_H
#define FINDPATH_H

#include "graph.h"
#include <vector>
#include <cstddef>

struct AStarPathResult {
    std::vector<NodeID> path;
    double total_distance = 0.0;
    double total_travel_time = 0.0;
};

struct AStarResult {
    bool found = false;
    std::vector<NodeID> path;
    double total_distance = 0.0;
    double total_travel_time = 0.0;
    size_t expanded_nodes = 0;
    std::vector<AStarPathResult> pareto_paths;
};

NodeID findNearestNode(
    const RoadGraph& graph,
    double lat,
    double lon
);

AStarResult findPathConcurrentFine(
    const RoadGraph& graph,
    NodeID start,
    NodeID goal,
    unsigned int numThreads
);

AStarResult findPathConcurrentCoarse(
    const RoadGraph& graph,
    NodeID start,
    NodeID goal,
    unsigned int numThreads
);

AStarResult findPathSequential(
    const RoadGraph& graph,
    NodeID start,
    NodeID goal
);

#ifndef USE_UNCERTAINTY
#define USE_UNCERTAINTY 1
#endif

#endif
