// p2_sort_renamed.cpp
// Selection sort - renamed variables and identifiers.
// Structurally very similar to p1; keywords should nearly match.
#include <iostream>
using namespace std;

int getMinimumIndex(int data[], int size, int from) {
    int lowest = from;
    for (int idx = from + 1; idx < size; idx++) {
        if (data[idx] < data[lowest])
            lowest = idx;
    }
    return lowest;
}

void doSelectionSort(int data[], int size) {
    for (int pos = 0; pos < size - 1; pos++) {
        int lowest = getMinimumIndex(data, size, pos);
        if (lowest != pos) {
            int tmp = data[pos];
            data[pos] = data[lowest];
            data[lowest] = tmp;
        }
    }
}

int main() {
    int data[] = { 64, 25, 12, 22, 11 };
    int size = sizeof(data) / sizeof(data[0]);

    cout << "Unsorted: ";
    for (int idx = 0; idx < size; idx++)
        cout << data[idx] << " ";
    cout << endl;

    doSelectionSort(data, size);

    cout << "Sorted:   ";
    for (int idx = 0; idx < size; idx++)
        cout << data[idx] << " ";
    cout << endl;

    return 0;
}
