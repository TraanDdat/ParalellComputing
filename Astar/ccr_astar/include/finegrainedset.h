
#ifndef FINE_GRAINED_OPEN_LIST_H
#define FINE_GRAINED_OPEN_LIST_H

#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <atomic>
#include <utility>

using namespace std;

template <typename T>
class FineGrainedOpenList {
private:
    struct Node {
        shared_ptr<T> value;
        double priority;
        atomic<shared_ptr<Node>> next;
        mutex mtx;
        atomic<bool> deleted{false};
        explicit Node(
            const shared_ptr<T>& v = nullptr,
            double p = 0.0
        )
            : value(v),
              priority(p),
              next(nullptr) {}
    };

    shared_ptr<Node> head;
    shared_ptr<Node> tail;

    function<double(const shared_ptr<T>&)> priorityOf;

public:
    explicit FineGrainedOpenList(
        function<double(const shared_ptr<T>&)> priorityFunction
    )
        : priorityOf(move(priorityFunction)) {
        head = make_shared<Node>();
        tail = make_shared<Node>();

        head->next.store(tail, memory_order_release);
    }

    ~FineGrainedOpenList() {
        auto current = head;
        while (current) {
            auto next = current->next.exchange(
                nullptr,
                memory_order_acq_rel
            );
            current = move(next);
        }
        head.reset();
        tail.reset();
    }

    FineGrainedOpenList(const FineGrainedOpenList&) = delete;
    FineGrainedOpenList& operator=(
        const FineGrainedOpenList&
    ) = delete;

    void add(const shared_ptr<T>& value) {
        if (!value)
            return;

        const double newPriority = priorityOf(value);

        auto node = make_shared<Node>(
            value,
            newPriority
        );

        while (true) {
            auto pred = head;
            auto curr = pred->next.load(
                memory_order_acquire
            );
            while (curr != tail &&
                   curr->priority <= newPriority) {
                pred = curr;
                curr = curr->next.load(
                    memory_order_acquire
                );
            }
            unique_lock<mutex> predLock(pred->mtx);
            unique_lock<mutex> currLock(curr->mtx);
            if (pred->deleted.load(memory_order_acquire) ||
                curr->deleted.load(memory_order_acquire) ||
                pred->next.load(memory_order_acquire) != curr) {

                continue;
            }
            node->next.store(
                curr,
                memory_order_release
            );
            pred->next.store(
                node,
                memory_order_release
            );
            return;
        }
    }

    bool removeMin(shared_ptr<T>& result) {
        unique_lock<mutex> headLock(head->mtx);
        auto curr = head->next.load(
            memory_order_acquire
        );
        if (curr == tail) {
            result.reset();
            return false;
        }
        unique_lock<mutex> currLock(curr->mtx);
        if (head->next.load(memory_order_acquire) != curr ||
            curr->deleted.load(memory_order_acquire)) {
            result.reset();
            return false;
        }
        result = curr->value;
        curr->deleted.store(
            true,
            memory_order_release
        );
        auto next = curr->next.load(
            memory_order_acquire
        );
        head->next.store(
            next,
            memory_order_release
        );
        return true;
    }

    bool empty() {
        return head->next.load(
            memory_order_acquire
        ) == tail;
    }

    size_t size() {
        size_t count = 0;

        auto curr = head->next.load(
            memory_order_acquire
        );

        while (curr != tail) {
            if (!curr->deleted.load(memory_order_acquire))
                ++count;
            curr = curr->next.load(
                memory_order_acquire
            );
        }
        return count;
    }
};

#endif
