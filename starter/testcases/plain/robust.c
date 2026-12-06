/* Uninstrumented copy of ../robust.c, built with guardcc. */
/*
 * robust.c - benign program with library functions as call targets,
 * setjmp/longjmp and threads. Guard must not report anything.
 */
#define _GNU_SOURCE /* RTLD_DEFAULT */
#include <dlfcn.h>
#include <pthread.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Enough longjmps to overflow the shadow stack if it were not cut back. */
#define JUMPS   100000
#define DEPTH   10
#define THREADS 8
#define ROUNDS  50 /* threads created and joined one after the other */

/* ---- library functions as targets --------------------------------- */

static void *lookup(const char *name)
{
    void *p = dlsym(RTLD_DEFAULT, name);
    if (p == NULL) {
        fprintf(stderr, "robust: cannot find %s\n", name);
        exit(1);
    }
    return p;
}

static int library_targets(void)
{
    /* Address taken directly (in a non-PIE binary: its PLT entry). */
    int (*print)(const char *) = puts;
    print("library function through a pointer");

    /* Looked up at run time. strlen is an IFUNC in glibc. */
    size_t (*length)(const char *) = (size_t (*)(const char *))lookup("strlen");
    int (*to_int)(const char *) = (int (*)(const char *))lookup("atoi");

    return length("guard") == 5 &&
                 to_int("42") == 42;
}

/* ---- non-local jumps ---------------------------------------------- */

static void dive(int depth, jmp_buf env)
{
    if (depth > 0)
        dive(depth - 1, env);
    if (depth == 0)
        longjmp(env, 1);
}

/* Jumps across several frames, also from a nested setjmp to an outer one. */
static int jumps(int count)
{
    jmp_buf outer, inner;
    volatile int landed = 0;

    for (volatile int i = 0; i < count; i++) {
        if (setjmp(outer) == 0) {
            if (setjmp(inner) == 0)
                dive(DEPTH, inner);
            landed++;
            dive(DEPTH, outer);
        }
        landed++;
    }
    return landed == 2 * count;
}

/* ---- threads ------------------------------------------------------ */

static long sum_to(long n)
{
    if (n == 0)
        return 0;
    return n + sum_to(n - 1);
}

static void exit_from_depth(int depth, void *result)
{
    if (depth > 0)
        exit_from_depth(depth - 1, result);
    if (depth == 0)
        pthread_exit(result);
}

/* Returns (void *)1 on success, either normally or with pthread_exit(). */
static void *worker(void *arg)
{
    int id = *(const int *)arg;
    size_t (*length)(const char *) = strlen;

    for (int i = 0; i < 100; i++)
        if (sum_to(100) != 5050 || length("abc") != 3)
            return NULL;
    if (!jumps(100))
        return NULL;

    if (id % 2)
        exit_from_depth(DEPTH, (void *)(uintptr_t)1);
    return (void *)(uintptr_t)1;
}

static int run_threads(int count)
{
    pthread_t threads[THREADS];
    int ids[THREADS];
    int ok = 1;

    for (int i = 0; i < count; i++) {
        ids[i] = i;
        if (pthread_create(&threads[i], NULL, worker, &ids[i]) != 0) {
            fprintf(stderr, "robust: pthread_create failed\n");
            exit(1);
        }
    }
    for (int i = 0; i < count; i++) {
        void *result = NULL;
        if (pthread_join(threads[i], &result) != 0 || result == NULL)
            ok = 0;
    }
    return ok;
}

int main(void)
{
    int libs_ok = library_targets();
    int jumps_ok = jumps(JUMPS);

    int threads_ok = run_threads(THREADS);
    for (int i = 0; i < ROUNDS; i++)
        threads_ok &= run_threads(2);

    printf("library targets: %s\n", libs_ok ? "ok" : "FAILED");
    printf("setjmp/longjmp:  %s\n", jumps_ok ? "ok" : "FAILED");
    printf("threads:         %s\n", threads_ok ? "ok" : "FAILED");
    return libs_ok && jumps_ok && threads_ok ? 0 : 1;
}
