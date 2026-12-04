
#ifndef COARSE_GRAINED_OPEN_LIST_H
#define COARSE_GRAINED_OPEN_LIST_H

#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <utility>
#include <vector>

// Coarse-grained Open List using a binary heap.
// One mutex protects every priority queue operation.
// Equal priorities are allowed.
template <typename T>
class CoarseGrainedOpenList {
private:
    struct Node {
        std::shared_ptr<T> value;
        double priority;

        Node(
            const std::shared_ptr<T>& v,
            double p
        )
            : value(v), priority(p) {}
    };

    struct Compare {
        bool operator()(
            const Node& a,
            const Node& b
        ) const {
            return a.priority > b.priority;
        }
    };

    std::priority_queue<
        Node,
        std::vector<Node>,
        Compare
    > openList;

    mutable std::mutex m;
    std::function<double(const std::shared_ptr<T>&)> priorityOf;

public:
    explicit CoarseGrainedOpenList(
        std::function<double(const std::shared_ptr<T>&)> priorityFunction)
        : priorityOf(std::move(priorityFunction)) {}

    CoarseGrainedOpenList(const CoarseGrainedOpenList&) = delete;
    CoarseGrainedOpenList& operator=(const CoarseGrainedOpenList&) = delete;

    void add(const std::shared_ptr<T>& value) {
        if (!value)
            return;

        const double newPriority = priorityOf(value);

        std::lock_guard<std::mutex> lock(m);

        openList.push(Node{value, newPriority});
    }

    bool removeMin(std::shared_ptr<T>& result) {
        std::lock_guard<std::mutex> lock(m);

        if (openList.empty()) {
            result.reset();
            return false;
        }

        result = openList.top().value;
        openList.pop();

        return true;
    }

    bool empty() const {
        std::lock_guard<std::mutex> lock(m);
        return openList.empty();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(m);
        return openList.size();
    }
};

#endif
