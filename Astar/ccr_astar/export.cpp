
#include <fstream>
#include <iomanip>
#include <iostream>
#include "graph.h"

using namespace std;

void exportPathToHTML(
    const RoadGraph& graph,
    const vector<NodeID>& path,
    const string& filename
) {
    if (path.empty()) {
        cerr << "Cannot export: empty path.\n";
        return;
    }

    ofstream file(filename);

    if (!file.is_open()) {
        cerr << "Cannot create HTML: " << filename << "\n";
        return;
    }

    // Calculate map center
    double centerLat = 0.0;
    double centerLon = 0.0;

    for (NodeID id : path) {
        const auto& coord = graph.nodes.at(id);
        centerLat += coord.lat;
        centerLon += coord.lon;
    }

    centerLat /= path.size();
    centerLon /= path.size();

    file << fixed << setprecision(8);

    file << R"(
<!DOCTYPE html>
<html>
<head>
    <meta charset="utf-8">
    <title>A* Road Route</title>

    <link rel="stylesheet"
          href="https://unpkg.com/leaflet@1.9.4/dist/leaflet.css"/>

    <script src="https://unpkg.com/leaflet@1.9.4/dist/leaflet.js"></script>

    <style>
        body {
            margin: 0;
            font-family: Arial, sans-serif;
        }

        #map {
            width: 100%;
            height: 100vh;
        }
    </style>
</head>

<body>
<div id="map"></div>

<script>
)";

    file << "const map = L.map('map').setView(["
         << centerLat << ", " << centerLon << "], 16);\n";

    file << R"(
L.tileLayer('https://tile.openstreetmap.org/{z}/{x}/{y}.png', {
    maxZoom: 19,
    attribution: '&copy; OpenStreetMap contributors'
}).addTo(map);
)";

    // Export route coordinates
    file << "\nconst route = [\n";

    for (NodeID id : path) {
        const auto& coord = graph.nodes.at(id);

        file << "    ["
             << coord.lat << ", "
             << coord.lon << "],\n";
    }

    file << "];\n";

    // Draw route
    file << R"(
const polyline = L.polyline(route, {
    color: 'blue',
    weight: 5,
    opacity: 0.85
}).addTo(map);

// Start marker
L.marker(route[0])
    .addTo(map)
    .bindPopup('Start');

// Goal marker
L.marker(route[route.length - 1])
    .addTo(map)
    .bindPopup('Goal');

// Fit map to route
map.fitBounds(polyline.getBounds(), {
    padding: [30, 30]
});
</script>
</body>
</html>
)";

    file.close();

    cout << "HTML exported: " << filename << "\n";
}

void exportTwoPathsToHTML(
    const RoadGraph& graph,
    const vector<NodeID>& normalPath,
    const vector<NodeID>& trafficPath,
    const string& filename
) {
    if (normalPath.empty() && trafficPath.empty()) {
        cerr << "Cannot export: both paths are empty.\n";
        return;
    }

    ofstream file(filename);

    if (!file.is_open()) {
        cerr << "Cannot create HTML: " << filename << "\n";
        return;
    }

    // Calculate map center using both paths
    double centerLat = 0.0;
    double centerLon = 0.0;
    size_t count = 0;

    auto calculateCenter = [&](const vector<NodeID>& path) {
        for (NodeID id : path) {
            const auto& coord = graph.nodes.at(id);
            centerLat += coord.lat;
            centerLon += coord.lon;
            count++;
        }
    };

    calculateCenter(normalPath);
    calculateCenter(trafficPath);

    centerLat /= count;
    centerLon /= count;

    file << fixed << setprecision(8);

    file << R"(
<!DOCTYPE html>
<html>
<head>
    <meta charset="utf-8">
    <title>A* Route Comparison</title>

    <link rel="stylesheet"
          href="https://unpkg.com/leaflet@1.9.4/dist/leaflet.css"/>

    <script src="https://unpkg.com/leaflet@1.9.4/dist/leaflet.js"></script>

    <style>
        body {
            margin: 0;
            font-family: Arial, sans-serif;
        }

        #map {
            width: 100%;
            height: 100vh;
        }

        .legend {
            background: white;
            padding: 10px;
            line-height: 25px;
            border-radius: 5px;
        }

        .blue {
            color: blue;
            font-weight: bold;
        }

        .red {
            color: red;
            font-weight: bold;
        }
    </style>
</head>

<body>
<div id="map"></div>

<script>
)";

    file << "const map = L.map('map').setView(["
         << centerLat << ", " << centerLon << "], 16);\n";

    file << R"(
L.tileLayer('https://tile.openstreetmap.org/{z}/{x}/{y}.png', {
    maxZoom: 19,
    attribution: '&copy; OpenStreetMap contributors'
}).addTo(map);

const allBounds = [];
)";

    // Export Normal route
    if (!normalPath.empty()) {
        file << "\nconst normalRoute = [\n";

        for (NodeID id : normalPath) {
            const auto& coord = graph.nodes.at(id);

            file << "    ["
                 << coord.lat << ", "
                 << coord.lon << "],\n";
        }

        file << R"(];

const normalLine = L.polyline(normalRoute, {
    color: 'blue',
    weight: 5,
    opacity: 0.85
}).addTo(map);

allBounds.push(...normalRoute);
)";
    }

    // Export Heavy Traffic route
    if (!trafficPath.empty()) {
        file << "\nconst trafficRoute = [\n";

        for (NodeID id : trafficPath) {
            const auto& coord = graph.nodes.at(id);

            file << "    ["
                 << coord.lat << ", "
                 << coord.lon << "],\n";
        }

        file << R"(];

const trafficLine = L.polyline(trafficRoute, {
    color: 'red',
    weight: 5,
    opacity: 0.85
}).addTo(map);

allBounds.push(...trafficRoute);
)";
    }

    // Start and Goal markers
    const vector<NodeID>& markerPath =
        !normalPath.empty() ? normalPath : trafficPath;

    const auto& startCoord = graph.nodes.at(markerPath.front());
    const auto& goalCoord = graph.nodes.at(markerPath.back());

    file << "\nL.marker(["
         << startCoord.lat << ", " << startCoord.lon
         << "]).addTo(map).bindPopup('Start');\n";

    file << "\nL.marker(["
         << goalCoord.lat << ", " << goalCoord.lon
         << "]).addTo(map).bindPopup('Goal');\n";

    file << R"(
const legend = L.control({ position: 'topright' });

legend.onAdd = function () {
    const div = L.DomUtil.create('div', 'legend');
    div.innerHTML = `
        <div class="blue">━━ Normal Traffic</div>
        <div class="red">━━ Heavy Traffic</div>
    `;
    return div;
};

legend.addTo(map);

// Fit map to both routes
map.fitBounds(L.latLngBounds(allBounds), {
    padding: [30, 30]
});

</script>
</body>
</html>
)";

    file.close();

    cout << "HTML exported: " << filename << "\n";
}