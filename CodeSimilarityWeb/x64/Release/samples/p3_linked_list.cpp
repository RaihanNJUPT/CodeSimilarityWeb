// p3_linked_list.cpp
// A linked list with insertion, deletion, and traversal.
// Structurally different from the sorting programs.
#include <iostream>
using namespace std;

struct Node {
    int value;
    Node* next;
    Node(int v) : value(v), next(nullptr) {}
};

class LinkedList {
private:
    Node* head;
public:
    LinkedList() : head(nullptr) {}

    void insertFront(int value) {
        Node* node = new Node(value);
        node->next = head;
        head = node;
    }

    bool remove(int value) {
        Node* curr = head;
        Node* prev = nullptr;
        while (curr != nullptr) {
            if (curr->value == value) {
                if (prev == nullptr)
                    head = curr->next;
                else
                    prev->next = curr->next;
                delete curr;
                return true;
            }
            prev = curr;
            curr = curr->next;
        }
        return false;
    }

    void print() const {
        Node* curr = head;
        while (curr != nullptr) {
            cout << curr->value << " -> ";
            curr = curr->next;
        }
        cout << "NULL" << endl;
    }

    ~LinkedList() {
        Node* curr = head;
        while (curr != nullptr) {
            Node* next = curr->next;
            delete curr;
            curr = next;
        }
    }
};

int main() {
    LinkedList list;

    list.insertFront(30);
    list.insertFront(20);
    list.insertFront(10);
    list.print();

    if (list.remove(20))
        cout << "Removed 20" << endl;
    list.print();

    return 0;
}
