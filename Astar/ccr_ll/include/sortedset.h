
#ifndef SORTED_SET_H
#define SORTED_SET_H

#include <iostream>
#include <climits>
#include <cstddef>

using namespace std;

class SortedSet {
private:
    struct Node {
        int value;
        Node* next;
        explicit Node(int v)
            : value(v), next(nullptr) {}
    };

    Node* head;
    Node* tail;
    size_t count;

public:
    // Constructor
    SortedSet() : count(0) {
        head = new Node(INT_MIN);
        tail = new Node(INT_MAX);
        head->next = tail;
    }

    // Prevent copying to avoid shallow-copy and double-free errors
    SortedSet(const SortedSet&) = delete;
    SortedSet& operator=(const SortedSet&) = delete;

    // Destructor
    ~SortedSet() {
        Node* curr = head;
        while (curr != nullptr) {
            Node* temp = curr;
            curr = curr->next;
            delete temp;
        }
        head = nullptr;
        tail = nullptr;
        count = 0;
    }

    // Add a value while maintaining sorted order
    // Return false if the value already exists or is invalid
    bool add(int value) {
        if (value == INT_MIN || value == INT_MAX) {
            return false;
        }
        Node* pred = head;
        Node* curr = head->next;
        while (curr != tail && curr->value < value) {
            pred = curr;
            curr = curr->next;
        }

        // Duplicate check
        if (curr != tail && curr->value == value) {
            return false;
        }
        Node* node = new Node(value);
        node->next = curr;
        pred->next = node;
        count++;
        return true;
    }

    // Remove a value
    // Return false if the value does not exist
    bool remove(int value) {
        if (value == INT_MIN || value == INT_MAX) {
            return false;
        }
        Node* pred = head;
        Node* curr = head->next;
        while (curr != tail && curr->value < value) {
            pred = curr;
            curr = curr->next;
        }

        // Value not found
        if (curr == tail || curr->value != value) {
            return false;
        }
        pred->next = curr->next;
        delete curr;
        count--;
        return true;
    }

    // Check whether a value exists
    bool contains(int value) const {
        if (value == INT_MIN || value == INT_MAX) {
            return false;
        }
        Node* curr = head->next;
        while (curr != tail && curr->value < value) {
            curr = curr->next;
        }
        return curr != tail && curr->value == value;
    }

    // Return the number of elements
    size_t size() const {
        return count;
    }

    // Check whether the set is empty
    bool empty() const {
        return count == 0;
    }

    // Display all elements
    void display() const {
        Node* curr = head;
        cout << "HEAD -> ";
        curr = head->next;
        while (curr != tail) {
            cout << curr->value << " -> ";
            curr = curr->next;
        }
        cout << "TAIL" << endl;
    }

    // Validate sorted order, uniqueness and element count
    bool validate(int& actualCount) const {
        actualCount = 0;
        Node* curr = head->next;
        int prev = INT_MIN;
        while (curr != tail) {
            // Check sorted order and duplicate values
            if (curr->value <= prev) {
                return false;
            }

            // Sentinel values must not appear as data
            if (curr->value == INT_MIN ||
                curr->value == INT_MAX) {
                return false;
            }
            prev = curr->value;
            actualCount++;
            curr = curr->next;
        }

        // Check stored count against actual node count
        if (static_cast<size_t>(actualCount) != count) {
            return false;
        }
        return true;
    }
};

#endif
