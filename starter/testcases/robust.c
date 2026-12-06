/*
 * robust.c - benign program with library functions as call targets,
 * setjmp/longjmp and threads. Guard must not report anything.
 */
#define _GNU_SOURCE /* RTLD_DEFAULT */
#include "../libguard/guard.h"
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
    GUARD_ENTER();
    void *p = dlsym(RTLD_DEFAULT, name);
    if (p == NULL) {
        fprintf(stderr, "robust: cannot find %s\n", name);
        exit(1);
    }
    GUARD_RETURN(p);
}

static int library_targets(void)
{
    GUARD_ENTER();

    /* Address taken directly (in a non-PIE binary: its PLT entry). */
    int (*print)(const char *) = puts;
    GUARD_ICALL(print)("library function through a pointer");

    /* Looked up at run time. strlen is an IFUNC in glibc. */
    size_t (*length)(const char *) = (size_t (*)(const char *))lookup("strlen");
    int (*to_int)(const char *) = (int (*)(const char *))lookup("atoi");

    GUARD_RETURN(GUARD_ICALL(length)("guard") == 5 &&
                 GUARD_ICALL(to_int)("42") == 42);
}

/* ---- non-local jumps ---------------------------------------------- */

static void dive(int depth, jmp_buf env)
{
    GUARD_ENTER();
    if (depth > 0)
        dive(depth - 1, env);
    if (depth == 0)
        GUARD_LONGJMP(env, 1);
    GUARD_RETURN_VOID();
}

/* Jumps across several frames, also from a nested setjmp to an outer one. */
static int jumps(int count)
{
    GUARD_ENTER();
    jmp_buf outer, inner;
    volatile int landed = 0;

    for (volatile int i = 0; i < count; i++) {
        if (GUARD_SETJMP(outer) == 0) {
            if (GUARD_SETJMP(inner) == 0)
                dive(DEPTH, inner);
            landed++;
            dive(DEPTH, outer);
        }
        landed++;
    }
    GUARD_RETURN(landed == 2 * count);
}

/* ---- threads ------------------------------------------------------ */

static long sum_to(long n)
{
    GUARD_ENTER();
    if (n == 0)
        GUARD_RETURN(0);
    GUARD_RETURN(n + sum_to(n - 1));
}

static void exit_from_depth(int depth, void *result)
{
    GUARD_ENTER();
    if (depth > 0)
        exit_from_depth(depth - 1, result);
    if (depth == 0)
        pthread_exit(result);
    GUARD_RETURN_VOID();
}

/* Returns (void *)1 on success, either normally or with pthread_exit(). */
static void *worker(void *arg)
{
    GUARD_ENTER();
    int id = *(const int *)arg;
    size_t (*length)(const char *) = strlen;

    for (int i = 0; i < 100; i++)
        if (sum_to(100) != 5050 || GUARD_ICALL(length)("abc") != 3)
            GUARD_RETURN(NULL);
    if (!jumps(100))
        GUARD_RETURN(NULL);

    if (id % 2)
        exit_from_depth(DEPTH, (void *)(uintptr_t)1);
    GUARD_RETURN((void *)(uintptr_t)1);
}

static int run_threads(int count)
{
    GUARD_ENTER();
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
    GUARD_RETURN(ok);
}

int main(void)
{
    GUARD_ENTER();
    guard_seal();

    int libs_ok = library_targets();
    int jumps_ok = jumps(JUMPS);

    int threads_ok = run_threads(THREADS);
    for (int i = 0; i < ROUNDS; i++)
        threads_ok &= run_threads(2);

    printf("library targets: %s\n", libs_ok ? "ok" : "FAILED");
    printf("setjmp/longjmp:  %s\n", jumps_ok ? "ok" : "FAILED");
    printf("threads:         %s\n", threads_ok ? "ok" : "FAILED");
    GUARD_RETURN(libs_ok && jumps_ok && threads_ok ? 0 : 1);
}
