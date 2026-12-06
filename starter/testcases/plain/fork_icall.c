/* Uninstrumented copy of ../fork_icall.c, built with guardcc. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

typedef int (*binop)(int, int);

int add(int a, int b)
{
    return a + b;
}

int mul(int a, int b)
{
    return a * b;
}

int main(void)
{
    /* Register valid indirect-call targets. */

    /* Prepare function pointers. */
    binop fp1 = add;
    binop fp2 = mul;

    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        /* Child process. */

        int result1 = fp1(10, 5);
        int result2 = fp2(10, 5);

        printf("Child: add(10, 5) = %d\n", result1);
        printf("Child: mul(10, 5) = %d\n", result2);

        _exit((result1 == 15 && result2 == 50) ? 0 : 1);
    }

    /* Parent process. */
    int status;

    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        return 1;
    }

    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        printf("fork_icall: PASS\n");
        return 0;
    }

    printf("fork_icall: FAIL\n");
    return 1;
}