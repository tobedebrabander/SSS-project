typedef int (*binop)(int, int);

binop pick_op(int which);
int subtract(int a, int b);

static int add(int a, int b) { return a + b; }
static int mul(int a, int b) { return a * b; }

binop pick_op(int which)
{
    static const binop table[] = { add, mul };
    return table[which != 0];
}

int subtract(int a, int b) { return a - b; }
