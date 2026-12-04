#include "osm_loader.h"

#include <iostream>
#include <string>
#include <vector>
#include <unordered_set>
#include <cmath>
#include <osmium/io/reader.hpp>
#include <osmium/io/pbf_input.hpp>
#include <osmium/handler.hpp>
#include <osmium/visitor.hpp>
#include <algorithm>
#include <cctype>
#include <stdexcept>

using namespace std;

struct WayData {
    std::vector<NodeID> refs;
    bool oneway = false;
    bool reverse = false;
    double speedKmh = 30.0;
};

// -----------------------------
// Highway filter
// -----------------------------
bool isRoadHighway(const char* highway) {
    if (!highway) return false;

    const std::string type = highway;

    return type == "motorway" ||
           type == "trunk" ||
           type == "primary" ||
           type == "secondary" ||
           type == "tertiary" ||
           type == "residential" ||
           type == "unclassified" ||
           type == "service";
}

// -----------------------------
// Haversine distance
// -----------------------------
double haversine(
    const Coordinate& a,
    const Coordinate& b
) {
    constexpr double R = 6371000.0;
    constexpr double PI = 3.14159265358979323846;
    double lat1 = a.lat * PI / 180.0;
    double lat2 = b.lat * PI / 180.0;
    double dlat = (b.lat - a.lat) * PI / 180.0;
    double dlon = (b.lon - a.lon) * PI / 180.0;
    double h =
        std::sin(dlat / 2) * std::sin(dlat / 2) +
        std::cos(lat1) * std::cos(lat2) *
        std::sin(dlon / 2) * std::sin(dlon / 2);
    return 2.0 * R * std::asin(std::sqrt(h));
}

double parseMaxSpeed(const char* maxspeed, double defaultSpeed) {
    if (!maxspeed) return defaultSpeed;

    string value = maxspeed;

    // Remove leading/trailing spaces
    value.erase(0, value.find_first_not_of(" \t"));
    value.erase(value.find_last_not_of(" \t") + 1);
    try 
    {
        double speed = stod(value);
        if (value.find("mph") != string::npos) 
        {
            speed *= 1.609344;
        }
        if (speed > 0.0) 
        {
            return speed;
        }
    }
    catch (const exception&) 
    {
        // Use default speed for unsupported values
    }
    return defaultSpeed;
}

// -----------------------------
// Pass 1: Read highway Ways
// -----------------------------
class WayHandler : public osmium::handler::Handler {
public:
    std::vector<WayData> ways;
    std::unordered_set<NodeID> needed_nodes;

    void way(const osmium::Way& way) {
        const char* highway = way.tags().get_value_by_key("highway");
        if (!isRoadHighway(highway)) {
            return;
        }

        WayData data;
        for (const auto& node_ref : way.nodes()) 
        {
            NodeID id = node_ref.ref();
            data.refs.push_back(id);
            needed_nodes.insert(id);
        }

        if (data.refs.size() < 2) 
        {
            return;
        }

        const char* oneway = way.tags().get_value_by_key("oneway");
        const char* junction = way.tags().get_value_by_key("junction");
        const char* maxspeed = way.tags().get_value_by_key("maxspeed");
        data.speedKmh = parseMaxSpeed(maxspeed, 30.0); // Default speed
        if (oneway) 
        {
            std::string value = oneway;
            data.oneway =
                value == "yes" ||
                value == "1" ||
                value == "true";
            data.reverse = value == "-1";
        }
        if (junction &&
            std::string(junction) == "roundabout" &&
            (!oneway || std::string(oneway) != "no")) 
        {
            data.oneway = true;
        }
        ways.push_back(std::move(data));
    }
};

// -----------------------------
// Pass 2: Read required Nodes
// -----------------------------
class NodeHandler : public osmium::handler::Handler {
public:
    const std::unordered_set<NodeID>& needed_nodes;
    RoadGraph& graph;

    NodeHandler(
        const std::unordered_set<NodeID>& needed,
        RoadGraph& g
    ) : needed_nodes(needed), graph(g) {}

    void node(const osmium::Node& node) 
    {
        NodeID id = node.id();
        if (needed_nodes.find(id) == needed_nodes.end()) 
        {
            return;
        }
        if (!node.location().valid()) 
        {
            return;
        }
        graph.nodes[id] = 
        {
            node.location().lat(),
            node.location().lon()
        };
    }
};

// -----------------------------
// Build adjacency list
// -----------------------------
void addEdge(
    RoadGraph& graph,
    NodeID from,
    NodeID to,
    double distance,
    double speedKmh
) {
    if (speedKmh <= 0.0 || distance < 0.0) 
    {
        return;
    }
    double speedMs = speedKmh / 3.6;
    double travelTime = distance / speedMs;
    graph.adjacency[from].push_back({
        to,
        distance,
        speedMs,
        speedMs,
        1.0,
        travelTime
    });
    graph.adjacency.try_emplace(to);
    graph.edge_count++;
}

void buildGraph(
    const std::vector<WayData>& ways,
    RoadGraph& graph
) {
    for (const auto& way : ways) {
        for (size_t i = 0; i + 1 < way.refs.size(); i++) {
            NodeID from = way.refs[i];
            NodeID to = way.refs[i + 1];
            auto a = graph.nodes.find(from);
            auto b = graph.nodes.find(to);
            if (a == graph.nodes.end() || b == graph.nodes.end()) 
            {
                continue;
            }
            double distance = haversine(a->second, b->second);
            if (way.reverse) 
            {
                addEdge(graph, to, from, distance, way.speedKmh);
            }
            else if (way.oneway) 
            {
                addEdge(graph, from, to, distance, way.speedKmh);
            }
            else 
            {
                addEdge(graph, from, to, distance, way.speedKmh);
                addEdge(graph, to, from, distance, way.speedKmh);
            }
        }
    }
}

RoadGraph loadRoadGraph(const string& filename) {
    cout << "Pass 1: Reading highway Ways...\n";
    osmium::io::Reader reader1{osmium::io::File{filename}};
    WayHandler way_handler;
    osmium::apply(reader1, way_handler);
    reader1.close();
    cout << "Highway Ways: " << way_handler.ways.size() << '\n';
    cout << "Required Nodes: " << way_handler.needed_nodes.size() << '\n';
    cout << "\nPass 2: Reading Nodes...\n";

    RoadGraph graph;
    osmium::io::Reader reader2{osmium::io::File{filename}};

    NodeHandler node_handler{way_handler.needed_nodes, graph};
    osmium::apply(reader2, node_handler);
    reader2.close();

    cout << "Loaded Nodes: " << graph.nodes.size() << '\n';
    cout << "\nBuilding adjacency list...\n";

    buildGraph(way_handler.ways, graph); // Example speedKmh value

    cout << "Graph vertices: " << graph.adjacency.size() << '\n';
    cout << "Graph directed edges: " << graph.edge_count << '\n';

    return graph;
}

void updateTraffic(RoadGraph& graph, double trafficFactor)
{
    if (trafficFactor <= 0.0 || trafficFactor > 1.0)
        return;

    for (auto& [node, edges] : graph.adjacency)
    {
        for (auto& edge : edges)
        {
            edge.trafficFactor = trafficFactor;
            edge.currentSpeed = edge.speed * edge.trafficFactor;
            edge.travelTime = edge.distance / edge.currentSpeed;
        }
    }
}