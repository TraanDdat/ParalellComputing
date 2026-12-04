#include "benchmark.h"
#include "findpath.h"
#include "html_export.h"
#include "route_export.h"

#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <functional>
#include <fstream>
#include <filesystem>

using namespace std;
using namespace chrono;

// ==========================================
// Benchmark Configuration
// ==========================================
constexpr int WARMUP_RUNS = 1;
constexpr int BENCHMARK_RUNS = 2;

const vector<unsigned int> THREAD_COUNTS = {
    1, 2, 4, 8, 16
};

constexpr double EPSILON = 1e-6;

// ==========================================
// Benchmark Result
// ==========================================
struct BenchmarkRecord {
    string implementation;
    unsigned int threads = 1;
    double executionTimeMs = 0.0;
    double distance = 0.0;
    double travelTime = 0.0;
    double speedup = 0.0;
    double efficiency = 0.0;
    size_t expandedNodes = 0;
    bool found = false;
    bool validPath = false;
    bool qualityMatch = false;
};

string getCsvFilename(
    const string& scenario,
    const string& implementation,
    unsigned int threads
) {
    string filename = "out/benchmark/";

    filename += scenario + "_";
    filename += implementation;

    if (implementation != "sequential") {
        filename += "_" + to_string(threads) + "_threads";
    }

    filename += ".csv";
    return filename;
}

void writeCsvHeader(ofstream& file) {
    file << "Run,ExecutionTimeMs,Speedup,Efficiency,"
         << "Distance,TravelTime,ExpandedNodes,"
         << "Found,ValidPath,QualityMatch\n";
}

void writeCsvRow(
    ofstream& file,
    int run,
    double executionTime,
    unsigned int threads,
    double sequentialTime,
    const AStarResult& result,
    bool validPath,
    bool qualityMatch
) {
    double speedup = executionTime > 0.0
        ? sequentialTime / executionTime : 0.0;

    double efficiency = threads > 0
        ? speedup / threads : 0.0;

    file << run << ","
         << executionTime << ","
         << speedup << ","
         << efficiency << ","
         << result.total_distance << ","
         << result.total_travel_time << ","
         << result.expanded_nodes << ","
         << (result.found ? "PASS" : "FAIL") << ","
         << (validPath ? "PASS" : "FAIL") << ","
         << (qualityMatch ? "PASS" : "FAIL")
         << '\n';
}

// ==========================================
// Utility: Median
// ==========================================
double calculateMedian(vector<double> values) {
    if (values.empty()) return 0.0;

    sort(values.begin(), values.end());
    size_t n = values.size();
    if (n % 2 == 1) return values[n / 2];
    return (values[n / 2 - 1] + values[n / 2]) / 2.0;
}

// ==========================================
// Validate Path
// ==========================================
bool validatePath(
    const RoadGraph& graph,
    const AStarResult& result,
    NodeID start,
    NodeID goal
) {
    if (!result.found || result.path.empty())
        return false;

    if (result.path.front() != start ||
        result.path.back() != goal) {
        return false;
    }

    for (size_t i = 0; i + 1 < result.path.size(); i++) {
        NodeID from = result.path[i];
        NodeID to = result.path[i + 1];
        auto it = graph.adjacency.find(from);
        if (it == graph.adjacency.end()) return false;
        bool edgeExists = false;
        for (const Edge& edge : it->second) 
        {
            if (edge.to == to) 
            {
                edgeExists = true;
                break;
            }
        }
        if (!edgeExists) return false;
    }
    return true;
}

// ==========================================
// Compare Solution Quality
// ==========================================
bool approximatelyEqual(double a, double b) {
    double scale = max({1.0, abs(a), abs(b)});
    return abs(a - b) <= EPSILON * scale;
}

bool compareQuality(
    const AStarResult& reference,
    const AStarResult& candidate
) {
    if (reference.found != candidate.found) return false;

    if (!reference.found) return true;

    bool distanceMatch = approximatelyEqual(
        reference.total_distance,
        candidate.total_distance
    );

    bool timeMatch = approximatelyEqual(
        reference.total_travel_time,
        candidate.total_travel_time
    );

    return distanceMatch && timeMatch;
}

// ==========================================
// Execute One Benchmark
// ==========================================
BenchmarkRecord benchmarkImplementation(
    const string& scenario,
    const string& name,
    unsigned int numThreads,
    const RoadGraph& graph,
    NodeID start,
    NodeID goal,
    const AStarResult& reference,
    double sequentialTime,
    const function<AStarResult()>& search
) {
    BenchmarkRecord record;
    record.implementation = name;
    record.threads = numThreads;
    vector<double> executionTimes;
    AStarResult lastResult;
    bool allPathsValid = true;
    bool allQualityMatch = true;
    cout << "\n[" << name << "] " << numThreads << " threads: Starting...\n";
    cout.flush();
    for (int i = 0; i < WARMUP_RUNS; i++) {
        cout << "[" << name << "] "
             << numThreads << " threads: Warmup "
             << i + 1 << "/" << WARMUP_RUNS << '\n';
        cout.flush();
        search();
    }

    filesystem::create_directories("out/benchmark");
    string filename = getCsvFilename(
        scenario,
        name,
        numThreads
    );
    ofstream csv(filename);
    if (!csv.is_open()) {
        cerr << "Cannot open CSV: " << filename << '\n';
        return record;
    }
    writeCsvHeader(csv);
    for (int i = 0; i < BENCHMARK_RUNS; i++) {
        cout << "[" << name << "] "
             << numThreads << " threads: Run "
             << i + 1 << "/" << BENCHMARK_RUNS
             << " running...\n";
        cout.flush();
        auto begin = steady_clock::now();
        AStarResult currentResult = search();
        auto end = steady_clock::now();

        double elapsed = duration<double, milli>(
            end - begin
        ).count();
        bool valid = validatePath(
            graph,
            currentResult,
            start,
            goal
        );
        bool quality = compareQuality(
            reference,
            currentResult
        );
        executionTimes.push_back(elapsed);

        allPathsValid &= valid;
        allQualityMatch &= quality;
        writeCsvRow(
            csv,
            i + 1,
            elapsed,
            numThreads,
            sequentialTime,
            currentResult,
            valid,
            quality
        );
        csv.flush();
        cout << "[" << name << "] "
             << numThreads << " threads: Run "
             << i + 1 << " completed in "
             << fixed << setprecision(3)
             << elapsed << " ms"
             << " | Expanded: "
             << currentResult.expanded_nodes
             << " | Found: "
             << (currentResult.found ? "PASS" : "FAIL")
             << '\n';
        cout.flush();
        lastResult = move(currentResult);
    }
    // EXPORT ROUTE COMPARISON TO HTML
    if (reference.found && lastResult.found) {
        string htmlFilename = "out/benchmark/";

        htmlFilename += scenario + "_";
        htmlFilename += name;

        if (name != "sequential") {
            htmlFilename += "_" + to_string(numThreads) + "_threads";
        }

        htmlFilename += ".html";

        exportTwoPathsToHTML(
            graph,
            reference.path,
            lastResult.path,
            htmlFilename
        );

        exportPathNodesToCSV(
            graph,
            lastResult.path,
            "out/benchmark/" + scenario + "_" +
            name + "_" + to_string(numThreads) +
            "_threads_route_nodes.csv"
        );

        cout << "[" << name << "] HTML exported: " << htmlFilename << '\n';
        cout << "[" << name << "] Route nodes CSV exported.\n";
    }
    record.executionTimeMs = calculateMedian(executionTimes);
    record.found = lastResult.found;
    record.validPath = allPathsValid;
    record.qualityMatch = allQualityMatch;
    record.distance = lastResult.total_distance;
    record.travelTime = lastResult.total_travel_time;
    record.expandedNodes = lastResult.expanded_nodes;
    return record;
}

// ==========================================
// Print Benchmark Result
// ==========================================
void printRecord(
    const BenchmarkRecord& record,
    double sequentialTime
) {
    double speedup = 0.0;
    double efficiency = 0.0;
    if (record.executionTimeMs > 0.0) 
    {
        speedup = sequentialTime / record.executionTimeMs;
        efficiency = speedup / record.threads;
    }
    cout << left
         << setw(12) << record.implementation
         << setw(10) << record.threads
         << right
         << setw(14) << fixed << setprecision(3)
         << record.executionTimeMs
         << setw(12) << setprecision(3)
         << speedup
         << setw(12) << setprecision(3)
         << efficiency
         << setw(15) << setprecision(2)
         << record.distance
         << setw(15) << setprecision(2)
         << record.travelTime
         << setw(15)
         << record.expandedNodes
         << setw(10)
         << (record.validPath ? "PASS" : "FAIL")
         << setw(12)
         << (record.qualityMatch ? "PASS" : "FAIL")
         << '\n';
}

// ==========================================
// Run Complete A* Benchmark
// ==========================================
AStarResult runAStarBenchmark(
    const RoadGraph& graph,
    NodeID start,
    NodeID goal,
    const string& scenario
) {
    cout << "\n==========================================\n";
    cout << "       PARALLEL A* BENCHMARK\n";
    cout << "==========================================\n";
    cout << "Start node: " << start << '\n';
    cout << "Goal node : " << goal << '\n';

    filesystem::create_directories("out/benchmark");
    string sequentialFilename = getCsvFilename(
        scenario,
        "sequential",
        1
    );
    ofstream sequentialCsv(sequentialFilename);
    if (!sequentialCsv.is_open()) {
        cerr << "Cannot open CSV: " << sequentialFilename << '\n';
        return AStarResult{};
    }
    writeCsvHeader(sequentialCsv);

    // Sequential baseline
    // cout << "\nRunning Sequential A* baseline...\n";

    auto begin = steady_clock::now();
    AStarResult sequentialResult = findPathSequential(
        graph,
        start,
        goal
    );
    auto end = steady_clock::now();

    double sequentialTime = duration<double, milli>(
        end - begin
    ).count();

    bool sequentialValid = validatePath(
        graph,
        sequentialResult,
        start,
        goal
    );

    writeCsvRow(
        sequentialCsv,
        1,
        sequentialTime,
        1,
        sequentialTime,
        sequentialResult,
        sequentialValid,
        true
    );

    sequentialCsv.flush();
    sequentialCsv.close();

    if (!sequentialResult.found) {
        cout << "Sequential A* could not find a path.\n";
        cout << "Benchmark aborted.\n";
        return sequentialResult;
    }

    cout << "Sequential execution time: " << sequentialTime << " ms\n";
    cout << "Sequential distance: " << sequentialResult.total_distance << " m\n";
    cout << "Sequential travel time: " << sequentialResult.total_travel_time << " s\n";
    cout << "Sequential path validation: " << (sequentialValid ? "PASS" : "FAIL") << '\n';

    if (!sequentialValid) {
        cout << "Invalid sequential reference path. Benchmark aborted.\n";
        return sequentialResult;
    }

    //  Print table header
    cout << "\n==========================================\n";
    cout << "           PERFORMANCE RESULTS\n";
    cout << "==========================================\n";
    cout << left
         << setw(12) << "Algorithm"
         << setw(10) << "Threads"
         << right
         << setw(14) << "Time(ms)"
         << setw(12) << "Speedup"
         << setw(12) << "Efficiency"
         << setw(15) << "Distance(m)"
         << setw(15) << "Time(s)"
         << setw(15) << "Expanded"
         << setw(10) << "Path"
         << setw(12) << "Quality"
         << '\n';

    cout << string(127, '-') << '\n';

    // Sequential baseline row
    BenchmarkRecord baseline;
    baseline.implementation = "Sequential";
    baseline.threads = 1;
    baseline.executionTimeMs = sequentialTime;
    baseline.distance = sequentialResult.total_distance;
    baseline.travelTime = sequentialResult.total_travel_time;
    baseline.expandedNodes = sequentialResult.expanded_nodes;
    baseline.found = sequentialResult.found;
    baseline.validPath = sequentialValid;
    baseline.qualityMatch = true;
    printRecord(baseline, sequentialTime);

    exportPathNodesToCSV(
        graph,
        sequentialResult.path,
        "out/benchmark/" + scenario + "_sequential_route_nodes.csv"
    );
    cout << "[sequential] Route nodes CSV exported.\n";

    // Concurrent Coarse-Grained A*
    cout << string(127, '-') << '\n';
    for (unsigned int threads : THREAD_COUNTS) {
        auto record = benchmarkImplementation(
            scenario,
            "coarse",
            threads,
            graph,
            start,
            goal,
            sequentialResult,
            sequentialTime,
            [&]() {
                return findPathConcurrentCoarse(
                    graph,
                    start,
                    goal,
                    threads
                );
            }
        );
        printRecord(record, sequentialTime);
    }

    // Concurrent Fine-Grained A*
    // cout << string(127, '-') << '\n';
    // for (unsigned int threads : THREAD_COUNTS) 
    // {
    //     auto record = benchmarkImplementation(
    //         scenario,
    //         "fine",
    //         threads,
    //         graph,
    //         start,
    //         goal,
    //         sequentialResult,
    //         sequentialTime,
    //         [&]() {
    //             return findPathConcurrentFine(
    //                 graph,
    //                 start,
    //                 goal,
    //                 threads
    //             );
    //         }
    //     );
    //     printRecord(record, sequentialTime);
    // }
    // cout << string(127, '-') << '\n';
    // cout << "\nBenchmark completed.\n";

    return sequentialResult;
}