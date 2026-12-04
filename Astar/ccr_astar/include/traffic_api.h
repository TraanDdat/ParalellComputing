
#ifndef TRAFFIC_API_H
#define TRAFFIC_API_H

#include <string>
#include <vector>
#include <cstddef>
#include "graph.h"

const double PI = 3.14159265358979323846;

struct TrafficSegmentData {
    double currentSpeed = 0.0;       // km/h
    double freeFlowSpeed = 0.0;      // km/h

    double currentTravelTime = 0.0;  // seconds
    double freeFlowTravelTime = 0.0; // seconds

    double confidence = 0.0;
    bool roadClosure = false;

    std::vector<Coordinate> coordinates;
};

bool getTrafficSegment(
    const std::string& apiKey,
    double latitude,
    double longitude,
    TrafficSegmentData& result,
    std::string& error
);

size_t updateGraphWithTomTomTraffic(
    RoadGraph& graph,
    const std::vector<NodeID>& route,
    const std::string& apiKey,
    std::string& error,
    size_t maxQueries = 20,
    double matchThresholdMeters = 30.0
);

#endif
