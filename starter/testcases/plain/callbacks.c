/* Uninstrumented copy of ../callbacks.c, built with guardcc. */
/*
 * callbacks.c - benign program testing many indirect-call forms.
 */
#include <stdio.h>

static int add(int a, int b)  {  return a + b; }
static int mul(int a, int b)  {  return a * b; }

typedef int (*binop)(int, int);

struct ops { binop fn; const char *name; };

static binop pick(int i)
{
    static binop table[] = { add, mul };
    return table[i];
}

int main(void)
{
    binop fp = add;
    struct ops o = { mul, "mul" };
    binop table[] = { add, mul };

    /* plain-identifier variable call */
    printf("%d\n", fp(2, 3));
    /* struct member call */
    printf("%d\n", o.fn(2, 3));
    /* array-element call */
    printf("%d\n", table[1](2, 3));
    /* returned-pointer call */
    printf("%d\n", pick(0)(4, 5));
    /* direct call: must NOT be wrapped */
    printf("%d\n", add(1, 1));

    return 0;
}
