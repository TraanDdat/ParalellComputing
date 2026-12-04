
#define NOMINMAX

#include "traffic_api.h"

#include <windows.h>
#include <winhttp.h>

#include <nlohmann/json.hpp>
#include <cmath>
#include <algorithm>
#include <limits>
#include <iostream>
#include <sstream>
#include <string>

using namespace std;
using json = nlohmann::json;

bool getTrafficSegment(
    const string& apiKey,
    double latitude,
    double longitude,
    TrafficSegmentData& result,
    string& error
) {
    HINTERNET session = nullptr;
    HINTERNET connection = nullptr;
    HINTERNET request = nullptr;

    auto cleanup = [&]() {
        if (request) WinHttpCloseHandle(request);
        if (connection) WinHttpCloseHandle(connection);
        if (session) WinHttpCloseHandle(session);
    };

    // Build request URL
    ostringstream query;

    query << "/traffic/services/4/flowSegmentData/"
          << "absolute/10/json"
          << "?key=" << apiKey
          << "&point=" << latitude << "," << longitude
          << "&unit=kmph";

    string pathString = query.str();
    wstring path(pathString.begin(), pathString.end());

    // Open WinHTTP session
    session = WinHttpOpen(
        L"TomTomTrafficClient",
        WINHTTP_ACCESS_TYPE_NAMED_PROXY,
        L"10.187.197.9:8080",
        WINHTTP_NO_PROXY_BYPASS,
        0
    );

    if (!session) {
        error = "WinHttpOpen failed";
        cleanup();
        return false;
    }

    // Connect to TomTom
    connection = WinHttpConnect(
        session,
        L"api.tomtom.com",
        INTERNET_DEFAULT_HTTPS_PORT,
        0
    );

    DWORD securityProtocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;

    if (!WinHttpSetOption(
        session,
        WINHTTP_OPTION_SECURE_PROTOCOLS,
        &securityProtocols,
        sizeof(securityProtocols)
    )) {
        error = "WinHttpSetOption TLS failed: " + std::to_string(GetLastError());
        cleanup();
        return false;
    }

    if (!connection) {
        error = "WinHttpConnect failed";
        cleanup();
        return false;
    }

    // Create HTTPS GET request
    request = WinHttpOpenRequest(
        connection,
        L"GET",
        path.c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE
    );

    if (!request) {
        error = "WinHttpOpenRequest failed";
        cleanup();
        return false;
    }

    // Send request
    if (!WinHttpSendRequest(
        request,
        WINHTTP_NO_ADDITIONAL_HEADERS,
        0,
        WINHTTP_NO_REQUEST_DATA,
        0,
        0,
        0
    )) {
        DWORD errorCode = GetLastError();

        error = "WinHttpSendRequest failed. Error code: " + std::to_string(errorCode);

        // Cleanup hRequest, hConnect, hSession.
        cleanup();
        return false;
    }

    // Receive response
    if (!WinHttpReceiveResponse(request, nullptr)) {
        error = "WinHttpReceiveResponse failed";
        cleanup();
        return false;
    }

    // Check HTTP status code
    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);

    if (!WinHttpQueryHeaders(
            request,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,
            &statusCode,
            &statusSize,
            WINHTTP_NO_HEADER_INDEX
        )) {
        error = "Cannot read HTTP status";
        cleanup();
        return false;
    }

    if (statusCode != 200) {
        error = "TomTom HTTP error: " + to_string(statusCode);
        cleanup();
        return false;
    }

    // Read response body
    string response;
    DWORD available = 0;
    do {
        available = 0;
        if (!WinHttpQueryDataAvailable(request, &available)) {
            error = "WinHttpQueryDataAvailable failed";
            cleanup();
            return false;
        }
        if (available == 0)
            break;

        string buffer(available, '\0');
        DWORD downloaded = 0;
        if (!WinHttpReadData(
                request,
                buffer.data(),
                available,
                &downloaded
            )) {
            error = "WinHttpReadData failed";
            cleanup();
            return false;
        }
        response.append(buffer.data(), downloaded);
    } while (available > 0);
    cleanup();

    // Parse JSON
    try {
        json data = json::parse(response);
        const auto& segment = data.at("flowSegmentData");
        result.currentSpeed = segment.at("currentSpeed").get<double>();
        result.freeFlowSpeed = segment.at("freeFlowSpeed").get<double>();
        result.currentTravelTime = segment.at("currentTravelTime").get<double>();
        result.freeFlowTravelTime = segment.at("freeFlowTravelTime").get<double>();
        result.confidence = segment.at("confidence").get<double>();
        result.roadClosure = segment.at("roadClosure").get<bool>();

        // Parse coordinates
        result.coordinates.clear();
        const auto& coords = segment.at("coordinates").at("coordinate");
        for (const auto& point : coords) {
            Coordinate coord;
            coord.lat = point.at("latitude").get<double>();
            coord.lon = point.at("longitude").get<double>();
            result.coordinates.push_back(coord);
        }
    } catch (const exception& e) {
        error = string("JSON parsing failed: ") + e.what();
        return false;
    }
    return true;
}

static double distanceMeters(
    const Coordinate& a,
    const Coordinate& b
) {
    constexpr double R = 6371000.0;
    double lat1 = a.lat * PI / 180.0;
    double lat2 = b.lat * PI / 180.0;
    double dLat = lat2 - lat1;
    double dLon = (b.lon - a.lon) * PI / 180.0;
    double h = sin(dLat / 2) * sin(dLat / 2)
        + cos(lat1) * cos(lat2)
        * sin(dLon / 2) * sin(dLon / 2);
    return 2.0 * R * atan2(sqrt(h), sqrt(1.0 - h));
}

static double pointToSegmentDistance(
    const Coordinate& p,
    const Coordinate& a,
    const Coordinate& b
) {
    double refLat = p.lat * PI / 180.0;
    double scaleX = 111320.0 * cos(refLat);
    double scaleY = 110540.0;
    double px = p.lon * scaleX;
    double py = p.lat * scaleY;
    double ax = a.lon * scaleX;
    double ay = a.lat * scaleY;
    double bx = b.lon * scaleX;
    double by = b.lat * scaleY;
    double dx = bx - ax;
    double dy = by - ay;
    double len2 = dx * dx + dy * dy;
    double t = 0.0;
    if (len2 > 0.0) {
        t = ((px - ax) * dx + (py - ay) * dy) / len2;
        t = std::clamp(t, 0.0, 1.0);
    }
    double closestX = ax + t * dx;
    double closestY = ay + t * dy;
    return hypot(px - closestX, py - closestY);
}

static double distanceToTomTomSegment(
    const Coordinate& point,
    const std::vector<Coordinate>& coordinates
) {
    if (coordinates.empty()) {
        return std::numeric_limits<double>::max();
    }
    if (coordinates.size() == 1) {
        return distanceMeters(point, coordinates.front());
    }
    double minDistance = std::numeric_limits<double>::max();
    for (size_t i = 0; i + 1 < coordinates.size(); i++) {
        double d = pointToSegmentDistance(
            point,
            coordinates[i],
            coordinates[i + 1]
        );
        minDistance = std::min(minDistance, d);
    }
    return minDistance;
}

// ==========================================
// Distance from point to route polyline
// ==========================================
static double distanceToRoute(
    const Coordinate& point,
    const std::vector<Coordinate>& routeCoordinates
) {
    if (routeCoordinates.empty())
        return std::numeric_limits<double>::max();

    if (routeCoordinates.size() == 1)
        return distanceMeters(point, routeCoordinates.front());

    double minDistance = std::numeric_limits<double>::max();

    for (size_t i = 0; i + 1 < routeCoordinates.size(); i++) {
        double d = pointToSegmentDistance(
            point,
            routeCoordinates[i],
            routeCoordinates[i + 1]
        );
        minDistance = std::min(minDistance, d);
    }

    return minDistance;
}

// ==========================================
// Sample OSM nodes within route corridor
// ==========================================
static std::vector<Coordinate> sampleTrafficCorridor(
    const RoadGraph& graph,
    const std::vector<NodeID>& route,
    size_t maxQueries,
    double corridorRadiusMeters = 500.0,
    double minSampleSpacingMeters = 400.0
) {
    std::vector<Coordinate> samples;

    if (route.empty() || maxQueries == 0)
        return samples;

    // Build route polyline
    std::vector<Coordinate> routeCoordinates;

    for (NodeID id : route) {
        auto it = graph.nodes.find(id);
        if (it != graph.nodes.end()) routeCoordinates.push_back(it->second);
    }

    if (routeCoordinates.empty())
        return samples;

    // Collect candidate nodes inside corridor
    std::vector<Coordinate> candidates;

    for (const auto& [id, coord] : graph.nodes) {
        double distance = distanceToRoute(
            coord,
            routeCoordinates
        );
        if (distance <= corridorRadiusMeters)
            candidates.push_back(coord);
    }

    if (candidates.empty())
        return samples;

    // Sort candidates by proximity to route
    sort(
        candidates.begin(),
        candidates.end(),
        [&](const Coordinate& a, const Coordinate& b) {
            return distanceToRoute(a, routeCoordinates)
                 < distanceToRoute(b, routeCoordinates);
        }
    );

    // Spatially distribute API sample points
    for (const auto& candidate : candidates) {
        bool tooClose = false;
        for (const auto& selected : samples) {
            if (distanceMeters(candidate, selected)
                < minSampleSpacingMeters) {
                tooClose = true;
                break;
            }
        }
        if (tooClose)
            continue;

        samples.push_back(candidate);
        if (samples.size() >= maxQueries)
            break;
    }
    return samples;
}

size_t updateGraphWithTomTomTraffic(
    RoadGraph& graph,
    const std::vector<NodeID>& route,
    const std::string& apiKey,
    std::string& error,
    size_t maxQueries,
    double matchThresholdMeters
) {
    std::vector<Coordinate> samples = sampleTrafficCorridor(
        graph,
        route,
        maxQueries,
        500.0,   // Corridor radius: 500 meters
        400.0    // Minimum distance between sample points
    );
    size_t updatedEdges = 0;
    for (const auto& point : samples) {
        TrafficSegmentData traffic;
        std::string apiError;
        bool success = getTrafficSegment(
            apiKey,
            point.lat,
            point.lon,
            traffic,
            apiError
        );
        if (!success) {
            error += "API error at "
                + std::to_string(point.lat) + ", "
                + std::to_string(point.lon) + ": "
                + apiError + "\n";
            continue;
        }

        if (traffic.currentSpeed <= 0.0 ||
            traffic.coordinates.size() < 2 ||
            traffic.confidence < 0.5) {
            continue;
        }

        // TomTom speed: km/h -> m/s
        double currentSpeedMs = traffic.currentSpeed / 3.6;
        for (auto& [from, edges] : graph.adjacency) {
            auto fromIt = graph.nodes.find(from);
            if (fromIt == graph.nodes.end()) {
                continue;
            }
            for (auto& edge : edges) 
            {
                auto toIt = graph.nodes.find(edge.to);
                if (toIt == graph.nodes.end()) {
                    continue;
                }

                Coordinate midpoint {
                    (fromIt->second.lat + toIt->second.lat) / 2.0,
                    (fromIt->second.lon + toIt->second.lon) / 2.0
                };

                double distance = distanceToTomTomSegment(
                    midpoint,
                    traffic.coordinates
                );

                if (distance <= matchThresholdMeters) {
                    if (traffic.roadClosure) {
                        continue;
                    }

                    // TomTom current speed (m/s)
                    edge.currentSpeed = currentSpeedMs;

                    // Recalculate travel time
                    edge.travelTime = edge.distance / currentSpeedMs;

                    // Calculate traffic factor
                    edge.trafficFactor =
                        edge.speed > 0.0
                        ? edge.currentSpeed / edge.speed
                        : 1.0;

                    updatedEdges++;
                }
            }
        }
        std::cout << "TomTom: "
                  << point.lat << ", " << point.lon
                  << " | Speed: " << traffic.currentSpeed
                  << " km/h"
                  << " | Confidence: " << traffic.confidence
                  << '\n';
    }

    return updatedEdges;
}