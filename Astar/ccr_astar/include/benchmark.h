#ifndef ASTAR_BENCHMARK_H
#define ASTAR_BENCHMARK_H

#include "graph.h"
#include "findpath.h"
#include <string>

using namespace std;

AStarResult runAStarBenchmark(
    const RoadGraph& graph,
    NodeID start,
    NodeID goal,
    const string& scenario
);

#endif