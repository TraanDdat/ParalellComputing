
#ifndef GRAPH_H
#define GRAPH_H

#include <cstdint>
#include <vector>
#include <unordered_map>

using NodeID = int64_t;

struct Coordinate {
    double lat;
    double lon;
};

struct Edge {
    NodeID to;
    double distance;
    double speed;          // Base speed (m/s)
    double currentSpeed;   // Current speed (m/s)
    double trafficFactor = 1.0;
    double travelTime;
};

struct RoadGraph {
    std::unordered_map<NodeID, Coordinate> nodes;

    std::unordered_map<
        NodeID,
        std::vector<Edge>
    > adjacency;

    size_t edge_count = 0;
};

void updateTraffic(RoadGraph& graph, double trafficFactor);

#endif
