/*
 * guard.h - Guard: source-level control-flow integrity for C.
 *
 * This header is included by every instrumented source file.
 * The GUARD_* macros below are the instrumentation points.
 *
 * Building with -DGUARD_DISABLE turns every macro into a no-op, so the
 * same instrumented source also builds without libguard (the "plain"
 * build used to show that attacks succeed without protection).
 * -DGUARD_NO_ICALL and -DGUARD_NO_SS turn off only the forward-edge or
 * only the backward-edge macros (used to measure their overhead).
 */
#ifndef GUARD_H
#define GUARD_H

/* ------------------------------------------------------------------ */
/* Valid call target table                                            */
/* ------------------------------------------------------------------ */

/* Add fn to the table of valid indirect call targets.
 * Calling this after guard_seal() terminates the process. */
void guard_register(void *fn);

/* For a function declared but not defined in the registering file (used by
 * guardcc): register it if it is part of the executable. Functions of
 * shared objects are covered by guard_seal(). */
void guard_register_extern(void *fn);

/* Add the functions of all loaded shared objects to the table and make it
 * immutable (read-only). Calls after the first one do nothing. */
void guard_seal(void);

/* Return nonzero if addr is the start of a registered function, or of a
 * function exported by a shared object loaded before guard_seal(). O(1). */
int guard_is_valid(const void *addr);

/* ------------------------------------------------------------------ */
/* Violations                                                         */
/* ------------------------------------------------------------------ */

/* Report a CFI violation on stderr and abort(). Never returns. */
_Noreturn void guard_violation(const char *what, const void *addr,
                               const char *file, int line);

/* Report a shadow stack error (overflow, underflow, return address
 * mismatch) on stderr and abort(). Never returns. */
_Noreturn void guard_ss_violation(const char *what, const void *addr,
                                  const char *file, int line);

/* ------------------------------------------------------------------ */
/* Shadow stack                                                       */
/* ------------------------------------------------------------------ */

/* Push a return address onto the shadow stack.
 * Overflowing the shadow stack is a violation. */
void guard_ss_push(void *ret, const char *file, int line);

/* Compare ret with the top of the shadow stack and pop it.
 * A mismatch is a violation. */
void guard_ss_check_pop(void *ret, const char *file, int line);

/* ------------------------------------------------------------------ */
/* Non-local jumps                                                    */
/* ------------------------------------------------------------------ */

/* Element type of jmp_buf. Declared here so that this header does not need
 * <setjmp.h>, which would break feature macros defined after it. */
struct __jmp_buf_tag;

/* Record the shadow stack depth that belongs to env and return env. */
struct __jmp_buf_tag *guard_jmp_save(struct __jmp_buf_tag *env);

/* Cut the shadow stack back to the depth recorded for env, then longjmp. */
_Noreturn void guard_longjmp(struct __jmp_buf_tag *env, int val,
                             const char *file, int line);

/* ------------------------------------------------------------------ */
/* Instrumentation macros                                             */
/* ------------------------------------------------------------------ */

#if defined(GUARD_DISABLE) || defined(GUARD_NO_ICALL)

#define GUARD_ICALL(...)      (__VA_ARGS__)

#else

/* Check fp against the valid target table, evaluating it exactly once,
 * and yield the checked value. Usage: fp(x)  ->  GUARD_ICALL(fp)(x)
 * __auto_type turns a function (as in (*fp)(x)) into a pointer, and the
 * variadic form accepts expressions with top-level commas.            */
#define GUARD_ICALL(...) ({                                         \
    __auto_type guard_fp_ = (__VA_ARGS__);                          \
    if (!guard_is_valid((const void *)guard_fp_))                   \
        guard_violation("icall", (const void *)guard_fp_,           \
                        __FILE__, __LINE__);                        \
    guard_fp_;                                                      \
})

#endif /* forward edges */

#if defined(GUARD_DISABLE) || defined(GUARD_NO_SS)

#define GUARD_ENTER()            ((void)0)
#define GUARD_LEAVE()            ((void)0)
#define GUARD_RETURN(...)        return (__VA_ARGS__)
#define GUARD_RETURN_VOID()      return
#define GUARD_SETJMP(env)        _setjmp(env)
#define GUARD_LONGJMP(env, val)  longjmp((env), (val))

#else

/* First statement of every function: push this function's return
 * address onto the shadow stack. This must be a macro and not a
 * function, so __builtin_return_address(0) is evaluated in the frame
 * of the instrumented function itself.                                */
#define GUARD_ENTER()                                               \
    guard_ss_push(__builtin_return_address(0), __FILE__, __LINE__)

/* Check and pop without returning: for the end of a non-void function
 * whose closing brace can be reached.                                 */
#define GUARD_LEAVE()                                               \
    guard_ss_check_pop(__builtin_return_address(0), __FILE__, __LINE__)

/* Evaluate expr exactly once, then check the return address against
 * the shadow stack, then return the saved value.
 * Usage: return x;  ->  GUARD_RETURN(x);
 * __auto_type (instead of __typeof__) also works when expr is a
 * function name, since it decays to a function pointer.
 * do { } while (0) makes the macro a single statement, so it is safe
 * in unbraced if/else branches.
 * A constant is returned as written, so that "return 0;" stays a valid
 * null pointer in a function that returns a pointer; it has no side
 * effects, and only one branch of __builtin_choose_expr is evaluated.  */
#define GUARD_RETURN(...) do {                                      \
    __auto_type guard_ret_ = (__VA_ARGS__);                         \
    guard_ss_check_pop(__builtin_return_address(0),                 \
                       __FILE__, __LINE__);                         \
    return __builtin_choose_expr(__builtin_constant_p((__VA_ARGS__)), \
                                 (__VA_ARGS__), guard_ret_);        \
} while (0)

/* Same for void functions. Usage: return;  ->  GUARD_RETURN_VOID();   */
#define GUARD_RETURN_VOID() do {                                    \
    guard_ss_check_pop(__builtin_return_address(0),                 \
                       __FILE__, __LINE__);                         \
    return;                                                         \
} while (0)

/* Use instead of setjmp()/longjmp(); include <setjmp.h> as usual.
 * guard_jmp_save() runs as the argument of _setjmp (what glibc's setjmp
 * expands to), so setjmp still appears directly in the caller.          */
#define GUARD_SETJMP(env)        _setjmp(guard_jmp_save(env))
#define GUARD_LONGJMP(env, val)                                     \
    guard_longjmp((env), (val), __FILE__, __LINE__)

#endif /* backward edges */

#endif /* GUARD_H */
