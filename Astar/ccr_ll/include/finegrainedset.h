
#include <mutex>
using namespace std;

class FineGrainedSet {
private:
    struct Node 
    {
        int value;
        Node* next;
        mutex mtx;
        Node(int v) : value(v), next(nullptr) {}
    };
    Node* head;
    Node* tail;

public:
    // construction
    FineGrainedSet() {
        head = new Node(0);
        tail = new Node(0);
        head->next = tail;
    }

    // destruction
    ~FineGrainedSet() {
        Node* curr = head;
        while (curr != nullptr) 
        {
            Node* temp = curr;
            curr = curr->next;
            delete temp;
        }
    }

    bool add(int value) {
        Node* pred = head;
        unique_lock<mutex> predLock(pred->mtx);
        Node* curr = pred->next;
        unique_lock<mutex> currLock(curr->mtx);
        while (curr != tail && curr->value < value) 
        {
            predLock.unlock();
            pred = curr;
            predLock = move(currLock);
            curr = curr->next;
            currLock = unique_lock<mutex>(curr->mtx);
        }

        if (curr != tail && curr->value == value)
            return false;

        Node* node = new Node(value);
        node->next = curr;
        pred->next = node;
        return true;
    }

    bool remove(int value) {
        Node* pred = head;
        unique_lock<mutex> predLock(pred->mtx);
        Node* curr = pred->next;
        unique_lock<mutex> currLock(curr->mtx);

        while (curr != tail && curr->value < value) 
        {
            predLock.unlock();
            pred = curr;
            predLock = move(currLock);
            curr = curr->next;
            currLock = unique_lock<mutex>(curr->mtx);
        }

        if (curr == tail || curr->value != value) return false;

        pred->next = curr->next;

        // No other thread can acquire curr while pred is locked.
        currLock.unlock();
        delete curr;

        // inject heap-use-after-free
        // cout << curr->value << " removed" << endl;

        return true;
    }

    bool contains(int value) {
        Node* pred = head;
        unique_lock<mutex> predLock(pred->mtx);
        Node* curr = pred->next;
        unique_lock<mutex> currLock(curr->mtx);

        while (curr != tail && curr->value < value) 
        {
            predLock.unlock();
            pred = curr;
            predLock = move(currLock);
            curr = curr->next;
            currLock = unique_lock<mutex>(curr->mtx);
        }
        return curr != tail && curr->value == value;
    }

    void display() {
        Node* curr = head;
        unique_lock<mutex> currLock(curr->mtx);

        cout << "HEAD -> ";
        while (curr != tail) 
        {
            Node* next = curr->next;
            unique_lock<mutex> nextLock(next->mtx);
            if (curr != head) cout << curr->value << " -> ";
            currLock.unlock();
            curr = next;
            currLock = move(nextLock);
        }
        cout << "TAIL" << endl;
    }

    int size() {
        int count = 0;
        unique_lock<mutex> predLock(head->mtx);
        Node* pred = head;
        Node* curr = pred->next;
        unique_lock<mutex> currLock(curr->mtx);
        while (curr != tail) 
        {
            count++;
            predLock.unlock();
            pred = curr;
            predLock = move(currLock);
            curr = curr->next;
            currLock = unique_lock<mutex>(curr->mtx);
        }
        return count;
    }

    bool validate(int& actualCount) {
        actualCount = 0;
        Node* curr = head->next;
        int prev = 0;
        bool first = true;

        while (curr != tail) 
        {
            // Check sorted order and duplicate value
            if (!first && curr->value <= prev) { return false; }
            prev = curr->value;
            first = false;
            actualCount++;
            curr = curr->next;
        }
        return true;
    }
};
