#include "avg.h"

double average(const int *a, int n) {
    long sum = 0;
    for (int i = 0; i < n; i++)
        sum += a[i];
    return (double)sum / n;
}
