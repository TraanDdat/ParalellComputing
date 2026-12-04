
#ifndef OSM_LOADER_H
#define OSM_LOADER_H

#include "graph.h"
#include <string>

RoadGraph loadRoadGraph(
    const std::string& filename
);

#endif
