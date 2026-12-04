
#include <iostream>
#include <thread>
#include <vector>
#include <atomic>

#include "sortedset.h"
#include "coarsegrainedset.h"
#include "finegrainedset.h"

using namespace std;

template <typename Set>
void sequentialTest(const string& name) {
    Set set;

    cout << "\n[" << name << "] Sequential Test\n";
    cout << "Add 10: " << set.add(10) << endl;
    cout << "Add 20: " << set.add(20) << endl;
    cout << "Add 10 again: " << set.add(10) << endl;
    cout << "Contains 10: " << set.contains(10) << endl;
    cout << "Contains 30: " << set.contains(30) << endl;
    cout << "Remove 10: " << set.remove(10) << endl;
    cout << "Contains 10 after removal: "  << set.contains(10) << endl;
    set.display();
}

template <typename Set>
void concurrentTest(const string& name) {
    Set set;

    constexpr int THREADS = 4;
    constexpr int ELEMENTS = 1000;
    vector<thread> workers;
    cout << "\n[" << name << "] Concurrent Test\n";

    // Each thread inserts a separate range.
    for (int t = 0; t < THREADS; t++) {
        workers.emplace_back([&set, t]() {
            for (int i = 0; i < ELEMENTS; i++) {
                set.add(t * ELEMENTS + i);
            }
        });
    }
    for (auto& worker : workers)
        worker.join();

    // Verify all inserted elements.
    int passed = 0;
    for (int i = 0; i < THREADS * ELEMENTS; i++) {
        if (set.contains(i))
            passed++;
    }

    cout << "Expected elements: " << THREADS * ELEMENTS << endl;
    cout << "Found elements: " << passed << endl;
    cout << "Result: "  << (passed == THREADS * ELEMENTS ? "PASS" : "FAIL") << endl;
         
    set.display();
}


template <typename Set>
void stressTest(const string& name) {
    Set set;

    constexpr int THREADS = 8;
    constexpr int ITERATIONS = 10000;
    constexpr int KEYS_PER_THREAD = 1000;

    atomic<int> completed{0};
    atomic<int> addSuccess{0};
    atomic<int> containsSuccess{0};
    atomic<int> removeSuccess{0};

    vector<thread> workers;

    cout << "\n[" << name << "] Stress Test\n";

    // Each thread operates on its own key range.
    for (int t = 0; t < THREADS; t++) {
        workers.emplace_back(
            [&set, &completed, &addSuccess,
             &containsSuccess, &removeSuccess, t]() {

                for (int i = 0; i < ITERATIONS; i++) {

                    // Thread t owns keys:
                    // t*1000 to t*1000 + 999
                    int value = t * KEYS_PER_THREAD
                              + (i % KEYS_PER_THREAD);

                    if (set.add(value))
                        addSuccess++;

                    if (set.contains(value))
                        containsSuccess++;

                    // Remove even-numbered keys.
                    if (i % 2 == 0) {
                        if (set.remove(value))
                            removeSuccess++;
                    }

                    completed++;
                }
            }
        );
    }

    for (auto& worker : workers)
        worker.join();

    // Expected workload
    const int expectedIterations = THREADS * ITERATIONS;
    const int expectedAddCalls = expectedIterations;
    const int expectedContainsCalls = expectedIterations;
    const int expectedRemoveCalls = THREADS * (ITERATIONS / 2);

    // Expected successful operations
    const int expectedAddSuccess =
        THREADS * (KEYS_PER_THREAD / 2 * (ITERATIONS / KEYS_PER_THREAD)
                   + KEYS_PER_THREAD / 2);

    const int expectedContainsSuccess = expectedIterations;
    const int expectedRemoveSuccess = expectedRemoveCalls;

    // Verify the final set.
    int foundElements = 0;
    int mismatches = 0;

    const int totalKeys = THREADS * KEYS_PER_THREAD;

    for (int value = 0; value < totalKeys; value++) {

        // Expected final set contains odd offsets only.
        bool expectedPresent =
            (value % KEYS_PER_THREAD) % 2 == 1;

        bool actualPresent = set.contains(value);

        if (actualPresent)
            foundElements++;

        if (actualPresent != expectedPresent)
            mismatches++;
    }

    const int expectedFinalSize = totalKeys / 2;

    bool workloadPass =
        completed.load() == expectedIterations;

    bool operationPass =
        addSuccess.load() == expectedAddSuccess &&
        containsSuccess.load() == expectedContainsSuccess &&
        removeSuccess.load() == expectedRemoveSuccess;

    bool finalSetPass =
        foundElements == expectedFinalSize &&
        mismatches == 0;

    cout << "\n--- Workload Results ---\n";
    cout << "Expected iterations: " << expectedIterations << endl;
    cout << "Completed iterations: " << completed.load() << endl;
    cout << "Total Add calls: " << expectedAddCalls << endl;
    cout << "Total Contains calls: " << expectedContainsCalls << endl;
    cout << "Total Remove calls: " << expectedRemoveCalls << endl;
    cout << "Total method calls: " << expectedAddCalls
          + expectedContainsCalls
          + expectedRemoveCalls << endl;
    cout << "\n--- Successful Operations ---\n";
    cout << "Expected successful Add: " << expectedAddSuccess << endl;
    cout << "Actual successful Add: " << addSuccess.load() << endl;
    cout << "Expected successful Contains: " << expectedContainsSuccess << endl;
    cout << "Actual successful Contains: " << containsSuccess.load() << endl;
    cout << "Expected successful Remove: " << expectedRemoveSuccess << endl;
    cout << "Actual successful Remove: " << removeSuccess.load() << endl;
    cout << "\n--- Final Set Verification ---\n";
    cout << "Expected final set size: " << expectedFinalSize << endl;
    cout << "Actual found elements: " << foundElements << endl;
    cout << "Membership mismatches: " << mismatches << endl;
    cout << "Expected final set: all odd offsets " << "in each thread's key range" << endl;
    cout << "\n--- Overall Result ---\n";
    cout << "Workload completion: " << (workloadPass ? "PASS" : "FAIL") << endl;
    cout << "Operation verification: " << (operationPass ? "PASS" : "FAIL") << endl;
    cout << "Final set verification: " << (finalSetPass ? "PASS" : "FAIL") << endl;
    cout << "Overall status: " << (workloadPass && operationPass && finalSetPass
             ? "PASS" : "FAIL") << endl;
}


int main() {
    // Sequential tests
    sequentialTest<SortedSet>("Sequential");
    sequentialTest<CoarseGrainedSet>("Coarse-grained");
    sequentialTest<FineGrainedSet>("Fine-grained");

    // Concurrent tests
    concurrentTest<CoarseGrainedSet>("Coarse-grained");
    concurrentTest<FineGrainedSet>("Fine-grained");

    // Stress tests
    stressTest<CoarseGrainedSet>("Coarse-grained");
    stressTest<FineGrainedSet>("Fine-grained");

    return 0;
}
