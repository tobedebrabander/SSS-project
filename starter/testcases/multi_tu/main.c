/*
 * multi_tu - functions defined in one file and called through pointers in
 * another. Built with guardcc only.
 */
#include <stdio.h>

typedef int (*binop)(int, int);

/* Defined in ops.c. */
binop pick_op(int which);
int subtract(int a, int b);

int main(void)
{
    /* Address taken in ops.c, called here. */
    for (int i = 0; i < 2; i++) {
        binop op = pick_op(i);
        printf("%d\n", op(6, 7));
    }

    /* Address taken here, function defined in ops.c. */
    binop sub = subtract;
    printf("%d\n", sub(6, 7));
    return 0;
}
