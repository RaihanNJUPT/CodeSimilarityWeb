// p4_matrix.cpp
// Matrix multiplication using 2-D arrays.
// A distinctly different program from the sorting examples.
#include <iostream>
using namespace std;

const int MAXN = 100;

void multiply(int a[MAXN][MAXN], int b[MAXN][MAXN],
              int c[MAXN][MAXN], int rows, int cols) {
    for (int i = 0; i < rows; i++) {
        for (int j = 0; j < cols; j++) {
            c[i][j] = 0;
            for (int k = 0; k < cols; k++)
                c[i][j] += a[i][k] * b[k][j];
        }
    }
}

void printMatrix(int m[MAXN][MAXN], int rows, int cols) {
    for (int i = 0; i < rows; i++) {
        for (int j = 0; j < cols; j++)
            cout << m[i][j] << "\t";
        cout << endl;
    }
}

int main() {
    int a[MAXN][MAXN] = { {1, 2}, {3, 4} };
    int b[MAXN][MAXN] = { {5, 6}, {7, 8} };
    int c[MAXN][MAXN] = {};

    multiply(a, b, c, 2, 2);

    cout << "Matrix A:\n"; printMatrix(a, 2, 2);
    cout << "Matrix B:\n"; printMatrix(b, 2, 2);
    cout << "A * B:\n";    printMatrix(c, 2, 2);

    return 0;
}
