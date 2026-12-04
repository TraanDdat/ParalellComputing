
#include <iostream>
#include <thread>
#include <vector>
#include <chrono>
#include <random>
#include <cstdlib>
#include <fstream>
#include <filesystem>

#include "CoarseGrainedSet.h"
#include "FineGrainedSet.h"

using namespace std;
using namespace chrono;

// for throughput benchmark
constexpr int OPERATIONS_PER_THREAD = 100000;

// for add/remove/contains operation
constexpr int TOTAL_OPERATIONS = 10;
constexpr int INITIAL_SIZE = 20;

// for mixed operations
constexpr int MIXED_OPERATIONS_PER_THREAD = 100000;
constexpr int VALUE_RANGE = 200;

template <typename Set>
double benchmark_throughput(int numThreads, const string& name) {
    Set set;

    // Init the set before benchmark
    for (int i = 0; i < INITIAL_SIZE; i++) {
        set.add(i);
    }

    // Init worker thread vector
    vector<thread> workers;

    // benchmark : measure the throughput of concurrent set operations
    auto start = high_resolution_clock::now();
    for (int t = 0; t < numThreads; t++) {
        workers.emplace_back([&set, t]() {
            for (int i = 0; i < OPERATIONS_PER_THREAD; i++) {
                int rdOp = i % 3;
                int rdVal = (t * OPERATIONS_PER_THREAD + i) % (INITIAL_SIZE * 2);
                if (rdOp == 0) {
                    set.contains(rdVal);
                }
                else if (rdOp == 1) {
                    set.add(rdVal);
                }
                else {
                    set.remove(rdVal);
                }
            }
        });
    }
    for (auto& worker : workers) {
        worker.join();
    }
    auto end = high_resolution_clock::now();
    // benchmark : measure the throughput of concurrent set operations

    double elapsed = duration<double>(end - start).count();
    long long totalOperations = 1LL * numThreads * OPERATIONS_PER_THREAD;
    double throughput = totalOperations / elapsed;
    cout << name
         << " | Threads: " << numThreads
         << " | Time: " << elapsed << " s"
         << " | Throughput: " << throughput
         << " ops/sec" << endl;

    return throughput;
}

template <typename Set>
int benchmark_correctness_addOp(int numThreads, const string& name) {
    Set set;
    atomic<int> value{1};
    atomic<int> successCnt{0};
    atomic<int> failCnt{0};

    // assert that total operation should < INITIAL_SIZE to avoid duplicates
    static_assert(TOTAL_OPERATIONS < INITIAL_SIZE, "TOTAL_OPERATIONS should be less than INITIAL_SIZE to avoid duplicates");

    // Init with even numbers
    for (int i = 0; i < INITIAL_SIZE; i++) {
        set.add(i * 2);
    }

    set.display();

    auto start = high_resolution_clock::now();
    for (int i = 0; i < TOTAL_OPERATIONS; i++) {
        int rdVal = value.fetch_add(2);
        vector<thread> workers;
        for (int t = 0; t < numThreads; t++) {
            workers.emplace_back([&set, &successCnt, &failCnt, rdVal]() {
                if (set.add(rdVal)) {
                    successCnt.fetch_add(1);
                } else {
                    failCnt.fetch_add(1);
                }
            });
        }
        for (auto& worker : workers) {
            worker.join();
        }
    }
    auto end = high_resolution_clock::now();

    double elapsed = duration<double>(end - start).count();
    bool correctness = 
        set.size() == INITIAL_SIZE + TOTAL_OPERATIONS &&
        !set.contains(TOTAL_OPERATIONS*2 + 1) &&
        successCnt == TOTAL_OPERATIONS &&
        failCnt == TOTAL_OPERATIONS*(numThreads - 1);

    set.display();

    cout << name
         << " | Threads: " << numThreads
         << " | Time: " << elapsed << " s"
         << " | Successful Adds: " << successCnt
         << " | Failed Adds: " << failCnt
         << " | Correctness: " << (correctness ? "PASS" : "FAIL")
         << endl;

    return correctness ? 1 : 0;
}

template <typename Set>
int benchmark_correctness_removeOp(int numThreads, const string& name) {
    Set set;
    atomic<int> successCnt{0};
    atomic<int> failCnt{0};

    // Init with even numbers
    for (int i = 0; i < INITIAL_SIZE; i++) {
        set.add(i);
    }

    set.display();

    // Generate unique random values to remove
    vector<int> values;
    for (int i = 0; i < INITIAL_SIZE; i++) {
        values.push_back(i);
    }

    random_device rd;
    mt19937 gen(rd());
    shuffle(values.begin(), values.end(), gen);

    auto start = high_resolution_clock::now();
    for (int i = 0; i < TOTAL_OPERATIONS; i++) {
        int rdVal = values[i];
        vector<thread> workers;
        for (int t = 0; t < numThreads; t++) {
            workers.emplace_back([&set, &successCnt, &failCnt, rdVal]() {
                if (set.remove(rdVal)) {
                    successCnt.fetch_add(1);
                } else {
                    failCnt.fetch_add(1);
                }
            });
        }
        for (auto& worker : workers) {
            worker.join();
        }
    }
    auto end = high_resolution_clock::now();

    double elapsed = duration<double>(end - start).count();
    bool correctness =
        set.size() == INITIAL_SIZE - TOTAL_OPERATIONS &&
        successCnt == TOTAL_OPERATIONS &&
        failCnt == TOTAL_OPERATIONS*(numThreads - 1);

    set.display();

    cout << name
         << " | Threads: " << numThreads
         << " | Time: " << elapsed << " s"
         << " | Successful Removes: " << successCnt
         << " | Failed Removes: " << failCnt
         << " | Correctness: " << (correctness ? "PASS" : "FAIL")
         << endl;

    return correctness ? 1 : 0;
}

template <typename Set>
int benchmark_correctness_containsOp(int numThreads, const string& name) {
    Set set;
    atomic<int> successCnt{0};
    atomic<int> failCnt{0};

    // Init with even numbers
    for (int i = 0; i < INITIAL_SIZE; i++) {
        set.add(i);
    }

    set.display();

    // Generate unique random values to check
    vector<int> values;
    for (int i = 0; i < INITIAL_SIZE; i++) {
        values.push_back(i);
    }

    random_device rd;
    mt19937 gen(rd());
    shuffle(values.begin(), values.end(), gen);

    auto start = high_resolution_clock::now();
    for (int i = 0; i < TOTAL_OPERATIONS; i++) {
        int rdVal = values[i];
        vector<thread> workers;
        for (int t = 0; t < numThreads; t++) {
            workers.emplace_back([&set, &successCnt, &failCnt, rdVal]() {
                if (set.contains(rdVal)) {
                    successCnt.fetch_add(1);
                }
                else {
                    failCnt.fetch_add(1);
                }
            });
        }
        for (auto& worker : workers) {
            worker.join();
        }
    }
    auto end = high_resolution_clock::now();

    double elapsed = duration<double>(end - start).count();
    bool correctness =
        set.size() == INITIAL_SIZE &&
        successCnt == TOTAL_OPERATIONS*numThreads &&
        failCnt == 0;

    set.display();

    cout << name
         << " | Threads: " << numThreads
         << " | Time: " << elapsed << " s"
         << " | Successful Contains: " << successCnt
         << " | Failed Contains: " << failCnt
         << " | Correctness: " << (correctness ? "PASS" : "FAIL")
         << endl;

    return correctness ? 1 : 0;
}

template <typename Set>
int benchmark_correctness_mixedOp(int numThreads, const string& name) {
    Set set;

    // Initialize Set
    for (int i = 0; i < INITIAL_SIZE; i++) {
        set.add(i);
    }

    vector<thread> workers;

    auto start = high_resolution_clock::now();
    for (int t = 0; t < numThreads; t++) {
        workers.emplace_back([&set, t]() {
            // Each thread has its own random generator
            mt19937 gen(12345 + t);
            for (int i = 0; i < MIXED_OPERATIONS_PER_THREAD; i++) {
                int rdOp = gen() % 3;
                int rdVal = gen() % VALUE_RANGE;
                if (rdOp == 0) {
                    set.add(rdVal);
                }
                else if (rdOp == 1) {
                    set.remove(rdVal);
                }
                else {
                    set.contains(rdVal);
                }
            }
        });
    }
    for (auto& worker : workers) {
        worker.join();
    }
    auto end = high_resolution_clock::now();

    double elapsed = duration<double>(end - start).count();

    // Validate after all threads have stopped
    int actualCount = 0;
    bool structureValid = set.validate(actualCount);
    bool sizeValid = actualCount == set.size();
    bool correctness = structureValid && sizeValid;

    cout << name
         << " | Threads: " << numThreads
         << " | Operations: "
         << 1LL * numThreads * MIXED_OPERATIONS_PER_THREAD
         << " | Final Size: " << actualCount
         << " | Time: " << elapsed << " s"
         << " | Correctness: " << (correctness ? "PASS" : "FAIL")
         << endl;

    return correctness ? 1 : 0;
}

void testing_bm_throughput(const vector<int>& threadCounts) {
    cout << "[START] [THROUGHPUT] COARSE-GRAINED BENCHMARK\n";
    for (int n : threadCounts) {
        benchmark_throughput<CoarseGrainedSet>(n, "Coarse");
    }
    cout << "[END] [THROUGHPUT] COARSE-GRAINED BENCHMARK\n";

    cout << "\n[START] [THROUGHPUT] FINE-GRAINED BENCHMARK\n";
    for (int n : threadCounts) {
        benchmark_throughput<FineGrainedSet>(n, "Fine");
    }
    cout << "[END] [THROUGHPUT] FINE-GRAINED BENCHMARK\n";
}

void testing_bm_correctness_addOp(const vector<int>& threadCounts) {
    vector<int> coarseResults;
    vector<int> fineResults;
    
    cout << "[START] [CORRECTNESS] ADD OPERATION BENCHMARK\n";
    for (int n : threadCounts) {
        coarseResults.push_back(benchmark_correctness_addOp<CoarseGrainedSet>(n, "Coarse"));
    }
    cout << "[END] [CORRECTNESS] ADD OPERATION BENCHMARK\n";

    cout << "[START] [CORRECTNESS] ADD OPERATION BENCHMARK (FINE-GRAINED)\n";
    for (int n : threadCounts) {
        fineResults.push_back(benchmark_correctness_addOp<FineGrainedSet>(n, "Fine"));
    }
    cout << "[END] [CORRECTNESS] ADD OPERATION BENCHMARK (FINE-GRAINED)\n";
}

void testing_bm_correctness_removeOp(const vector<int>& threadCounts) {
    vector<int> coarseResults;
    vector<int> fineResults;
    
    cout << "[START] [CORRECTNESS] REMOVE OPERATION BENCHMARK\n";
    for (int n : threadCounts) {
        coarseResults.push_back(benchmark_correctness_removeOp<CoarseGrainedSet>(n, "Coarse"));
    }
    cout << "[END] [CORRECTNESS] REMOVE OPERATION BENCHMARK\n";

    cout << "[START] [CORRECTNESS] REMOVE OPERATION BENCHMARK (FINE-GRAINED)\n";
    for (int n : threadCounts) {
        fineResults.push_back(benchmark_correctness_removeOp<FineGrainedSet>(n, "Fine"));
    }
    cout << "[END] [CORRECTNESS] REMOVE OPERATION BENCHMARK (FINE-GRAINED)\n";
}

void testing_bm_correctness_containsOp(const vector<int>& threadCounts) {
    vector<int> coarseResults;
    vector<int> fineResults;
    
    cout << "[START] [CORRECTNESS] CONTAINS OPERATION BENCHMARK\n";
    for (int n : threadCounts) {
        coarseResults.push_back(benchmark_correctness_containsOp<CoarseGrainedSet>(n, "Coarse"));
    }
    cout << "[END] [CORRECTNESS] CONTAINS OPERATION BENCHMARK\n";

    cout << "[START] [CORRECTNESS] CONTAINS OPERATION BENCHMARK (FINE-GRAINED)\n";
    for (int n : threadCounts) {
        fineResults.push_back(benchmark_correctness_containsOp<FineGrainedSet>(n, "Fine"));
    }
    cout << "[END] [CORRECTNESS] CONTAINS OPERATION BENCHMARK (FINE-GRAINED)\n";
}

void testing_bm_correctness_mixedOp(const vector<int>& threadCounts) {
    cout << "[START] [CORRECTNESS] MIXED OPERATIONS BENCHMARK\n";
    for (int n : threadCounts) {
        benchmark_correctness_mixedOp<CoarseGrainedSet>(n, "Coarse");
    }
    cout << "[END] [CORRECTNESS] MIXED OPERATIONS BENCHMARK\n";

    cout << "\n[START] [CORRECTNESS] MIXED OPERATIONS BENCHMARK (FINE-GRAINED)\n";
    for (int n : threadCounts) {
        benchmark_correctness_mixedOp<FineGrainedSet>(n, "Fine");
    }
    cout << "[END] [CORRECTNESS] MIXED OPERATIONS BENCHMARK (FINE-GRAINED)\n";
}

int main() {
    vector<int> threadCounts = {1, 2, 4, 8, 16, 32};

    // testing throughput of concurrent set operations
    testing_bm_throughput(threadCounts);

    // testing correctness of add operation
    testing_bm_correctness_addOp(threadCounts);

    // testing correctness of remove operation
    testing_bm_correctness_removeOp(threadCounts);

    // testing correctness of contains operation
    testing_bm_correctness_containsOp(threadCounts);

    // testing correctness of mixed operations
    testing_bm_correctness_mixedOp(threadCounts);
    
    return 0;
}