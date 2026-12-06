/*
 * bench.c - call-heavy benchmark: merge sort with a comparator that is
 * called through a function pointer. Every comparison is one guarded
 * indirect call plus one guarded function entry and return.
 *
 * Prints the time spent sorting, in seconds.
 */
#define _POSIX_C_SOURCE 200809L /* clock_gettime */
#include "../libguard/guard.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define N      200000
#define ROUNDS 10

typedef int (*compare_fn)(int, int);

static int ascending(int a, int b)
{
    GUARD_ENTER();
    GUARD_RETURN((a > b) - (a < b));
}

static void merge_sort(int *a, int *tmp, size_t n, compare_fn cmp)
{
    GUARD_ENTER();
    if (n < 2)
        GUARD_RETURN_VOID();

    size_t half = n / 2;
    merge_sort(a, tmp, half, cmp);
    merge_sort(a + half, tmp, n - half, cmp);

    size_t i = 0, j = half, k = 0;
    while (i < half && j < n)
        tmp[k++] = GUARD_ICALL(cmp)(a[i], a[j]) <= 0 ? a[i++] : a[j++];
    while (i < half)
        tmp[k++] = a[i++];
    /* The rest of the right half is already in place. */
    memcpy(a, tmp, k * sizeof *a);
    GUARD_RETURN_VOID();
}

static double now(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) {
        perror("clock_gettime");
        exit(1);
    }
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

int main(void)
{
    GUARD_ENTER();
    guard_register((void *)ascending);
    guard_seal();

    static int data[N], work[N], tmp[N];
    srand(1); /* same input in every run and configuration */
    for (size_t i = 0; i < N; i++)
        data[i] = rand();

    /* volatile: keep the compiler from turning cmp into a direct call. */
    volatile compare_fn cmp = ascending;

    double elapsed = 0;
    for (int r = 0; r < ROUNDS; r++) {
        memcpy(work, data, sizeof work);
        double start = now();
        merge_sort(work, tmp, N, cmp);
        elapsed += now() - start;

        for (size_t i = 1; i < N; i++) {
            if (work[i - 1] > work[i]) {
                fprintf(stderr, "bench: result is not sorted\n");
                exit(1);
            }
        }
    }
    printf("%.6f\n", elapsed);
    GUARD_RETURN(0);
}
