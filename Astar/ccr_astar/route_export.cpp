#include "route_export.h"

#include <fstream>
#include <iostream>

using namespace std;

void exportPathNodesToCSV(
    const RoadGraph& graph,
    const vector<NodeID>& path,
    const string& filename
) {
    ofstream file(filename);

    if (!file.is_open()) {
        cerr << "Cannot open file: " << filename << '\n';
        return;
    }

    file << "Sequence,NodeID,Latitude,Longitude\n";
    for (size_t i = 0; i < path.size(); i++) {
        NodeID id = path[i];
        auto it = graph.nodes.find(id);
        if (it == graph.nodes.end())
            continue;

        file << i << ","
             << id << ","
             << it->second.lat << ","
             << it->second.lon << "\n";
    }
    file.close();
    cout << "Exported " << path.size() << " nodes to " << filename << '\n';
}