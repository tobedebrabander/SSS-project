/* Uninstrumented copy of ../bypass.c, built with guardcc. */
/*
 * bypass.c - an attack Guard does not stop: redirecting a function pointer
 * to a different valid target.
 *
 * grant_admin() is legitimately address-taken (it is in admin_actions), so
 * it is in the valid target table. The forward-edge check accepts every
 * registered function at every call site, so a click handler that was
 * overwritten with grant_admin() passes the check. The hijack succeeds
 * both with and without Guard.
 */
#include "attack.h"
#include <string.h>

static void greet(void)
{
    printf("hello\n");
}

/* Privileged: only meant to be reached through admin_actions. */
void grant_admin(void)
{
    printf("hijacked: grant_admin() ran\n");
    fflush(stdout);
    _exit(HIJACKED_STATUS);
}

static void (*const admin_actions[])(void) = { grant_admin };

struct widget {
    char  name[16];
    void (*on_click)(void);
};

int main(void)
{
    (void)admin_actions; /* the legitimate use is not part of this test */
    struct widget w = { .on_click = greet };

    /* The attacker's input: 16 bytes of name, then an address. */
    struct widget payload = { .name = "AAAAAAAAAAAAAAA" };
    void *target = attacker_lookup("grant_admin");
    memcpy(&payload.on_click, &target, sizeof target);

    /* The bug: the length of the input is used, not the size of name. */
    volatile size_t length = sizeof payload;
    memcpy(&w, &payload, length);

    w.on_click(); /* passes the check */

    printf("on_click returned normally\n");
    return 0;
}
