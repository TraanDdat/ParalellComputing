
#ifndef CCR_LL_H
#define CCR_LL_H

#include <memory>
#include <mutex>
#include <functional>
#include <cstddef>

template <typename T>
class ConcurrentSortedLinkedList {

private:
    struct Node {
        std::shared_ptr<T> data;
        std::unique_ptr<Node> next;

        explicit Node(const std::shared_ptr<T>& value)
            : data(value), next(nullptr) {}
    };

    std::unique_ptr<Node> head;
    mutable std::mutex mutex;

    // Calculate weighted priority of an element
    std::function<double(const std::shared_ptr<T>&)> getPriority;

public:

    explicit ConcurrentSortedLinkedList(
        std::function<double(const std::shared_ptr<T>&)> priorityFunction
    )
        : head(nullptr),
          getPriority(std::move(priorityFunction)) {}

    // Insert in ascending priority order
    void insert(const std::shared_ptr<T>& value) {

        if (!value)
            return;

        std::lock_guard<std::mutex> lock(mutex);

        auto newNode = std::make_unique<Node>(value);

        double newPriority = getPriority(value);

        // Insert at head if list is empty
        // or new priority is smaller than head priority
        if (!head ||
            newPriority < getPriority(head->data)) {

            newNode->next = std::move(head);
            head = std::move(newNode);
            return;
        }

        Node* current = head.get();

        // Find correct insertion position
        while (current->next &&
               getPriority(current->next->data) <= newPriority) {

            current = current->next.get();
        }

        newNode->next = std::move(current->next);
        current->next = std::move(newNode);
    }

    // Remove and return the element with minimum priority
    bool removeMin(std::shared_ptr<T>& result) {

        std::lock_guard<std::mutex> lock(mutex);

        if (!head)
            return false;

        result = head->data;

        head = std::move(head->next);

        return true;
    }

    // Check whether the list is empty
    bool empty() const {

        std::lock_guard<std::mutex> lock(mutex);

        return head == nullptr;
    }

    // Return number of elements
    std::size_t size() const {

        std::lock_guard<std::mutex> lock(mutex);

        std::size_t count = 0;

        Node* current = head.get();

        while (current) {
            count++;
            current = current->next.get();
        }

        return count;
    }
};

#endif
