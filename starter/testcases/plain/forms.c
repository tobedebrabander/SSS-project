/*
 * forms.c - benign program with constructs the rewriter has to get right.
 * Built with guardcc only.
 */
#include <stdio.h>

typedef int (*unop)(int);
typedef long number;
struct ops { unop cb; };
struct pair { int x, y; };

static int twice(int x)  { return 2 * x; }
static int square(int x) { return x * x; }
static unop get_handler(void) { return square; }

/* Constants, commas and compound literals in return statements. */
static int *no_pointer(void)  { return 0; }
static unop no_function(void) { return 0; }
static void *nothing(int x)   { if (x) { return 0; } else { return NULL; } }
static struct pair make(void) { return (struct pair){ 1, 2 }; }
static int last(int x)        { return x++, x; }

/* void under another name, ending without a return statement. */
typedef void nothing_t;
static nothing_t set(int *out)
{
    *out = 1;
}

/* A block-scope variable hides a function only inside its block. */
static int shadowing(void)
{
    int sum = 0;
    {
        int (*twice)(int) = square; /* address taken by an initializer */
        sum += twice(3);
    }
    return sum + twice(3);          /* direct call again */
}

int main(void)
{
    unop declared;                  /* function pointer without initializer */
    declared = twice;
    unop initialized = square;
    struct ops o = { twice };
    struct ops *s = &o;
    unop table[] = { twice, square };
    int (*print)(const char *) = puts;
    int i = 0, flag = 0;

    printf("%d %d\n", declared(1), initialized(2));
    printf("%d %d\n", s->cb(3), (*initialized)(4));
    printf("%d %d\n", (declared)(5), table[i++](6));
    printf("%d %d\n", get_handler()(7), shadowing());
    printf("%ld\n", (long)(number)(i + 1)); /* cast, not a call */
    printf("%d %d %d\n", no_pointer() == NULL, no_function() == NULL,
           nothing(1) == NULL);
    printf("%d %d\n", make().y, last(1));
    set(&flag);
    print("done");
    return flag != 1;
}
