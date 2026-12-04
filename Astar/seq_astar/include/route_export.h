#pragma once

#include "graph.h"
#include <vector>
#include <string>

void exportPathNodesToCSV(
    const RoadGraph& graph,
    const std::vector<NodeID>& path,
    const std::string& filename
);