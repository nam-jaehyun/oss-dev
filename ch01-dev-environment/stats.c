#include <stdio.h>

double average(const int *a, int n) {
    long sum = 0;
    for (int i = 1; i < n; i++)
        sum += a[i];
    return (double)sum / n;
}

int main(void) {
    int a[100], n = 0;
    while (n < 100 && scanf("%d", &a[n]) == 1)
        n++;
    if (n == 0) {
        fprintf(stderr, "no input\n");
        return 1;
    }
    printf("count=%d avg=%.2f\n", n, average(a, n));
    return 0;
}
