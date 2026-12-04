#ifndef HTML_EXPORT_H
#define HTML_EXPORT_H

#include "graph.h"
#include <string>
#include <vector>

void exportPathToHTML(
    const RoadGraph& graph,
    const std::vector<NodeID>& path,
    const std::string& filename
);

void exportTwoPathsToHTML(
    const RoadGraph& graph,
    const std::vector<NodeID>& path1,
    const std::vector<NodeID>& path2,
    const std::string& filename
);

#endif