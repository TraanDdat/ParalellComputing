
#include <mutex>
using namespace std;

class CoarseGrainedSet {
private:
    struct Node 
    {
        int value;
        Node* next;
        Node(int v) : value(v), next(nullptr) {}
    };
    Node* head;
    Node* tail;
    mutex m;

public:
    // construction
    CoarseGrainedSet() {
        head = new Node(0);
        tail = new Node(0);
        head->next = tail;
    }

    // destruction
    ~CoarseGrainedSet() {
        Node* curr = head;
        while (curr != nullptr) {
            Node* temp = curr;
            curr = curr->next;
            delete temp;
        }
    }

    bool add(int value) {
        lock_guard<mutex> lock(m);
        Node* pred = head;
        Node* curr = head->next;
        while (curr != tail && curr->value < value) {
            pred = curr;
            curr = curr->next;
        }
        if (curr != tail && curr->value == value)
            return false;
        Node* node = new Node(value);
        node->next = curr;
        pred->next = node;
        return true;
    }

    bool remove(int value) {
        lock_guard<mutex> lock(m);
        Node* pred = head;
        Node* curr = head->next;
        while (curr != tail && curr->value < value) 
        {
            pred = curr;
            curr = curr->next;
        }
        if (curr == tail || curr->value != value) return false;
        pred->next = curr->next;
        delete curr;
        return true;
    }

    bool contains(int value) {
        lock_guard<mutex> lock(m);
        Node* curr = head->next;
        while (curr != tail && curr->value < value) curr = curr->next;
        return curr != tail && curr->value == value;
    }

    void display() {
        lock_guard<mutex> lock(m);
        Node* curr = head->next;
        cout << "HEAD -> ";
        while (curr != tail) 
        {
            cout << curr->value << " -> ";
            curr = curr->next;
        }
        cout << "TAIL" << endl;
    }

    int size() {
        lock_guard<mutex> lock(m);
        int count = 0;
        Node* curr = head->next;
        while (curr != tail) 
        {
            count++;
            curr = curr->next;
        }
        return count;
    }    

    bool validate(int& actualCount) {
        actualCount = 0;
        Node* curr = head->next;
        int prev = 0;
        bool first = true;
        while (curr != tail) {
            // Check sorted order and duplicate value
            if (!first && curr->value <= prev) 
            {
                return false;
            }
            prev = curr->value;
            first = false;
            actualCount++;
            curr = curr->next;
        }
        return true;
    }
};
