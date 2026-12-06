# Guard — Report

## Group members and contributions

| Member | Worked on |
|--------|-----------|
| tobedebrabander | Part 1 (runtime library, manual instrumentation) |
| Thibault Catry | Part 2 (guardcc rewriter) |
| Wout Van Hemelrijck | Part 3, Part 4, bug fixes and tests for Part 2 |
| TODO | TODO |

---

## Part 1: Runtime library and manual instrumentation

### Why tail calls break the shadow stack

A *tail call* is a call that is the very last thing a function does, e.g. `return b(x);`. With optimisation enabled,
gcc compiles it as a jump instead of a call ("sibling call optimisation"):

```
normal call                       tail call
  a:  ...                           a:  ...
      call b                            (tear down a's frame)
      ret        ; back to main         jmp b    ; no new return address pushed
```

After the `jmp`, `b` reuses `a`'s return address, so when `b` returns it goes straight back to `a`'s caller (`main`).
`a` never executes its own return. That saves a stack frame, but it breaks the assumption a shadow stack relies on:
every `GUARD_ENTER()` push is matched by exactly one `GUARD_RETURN` pop, in the same frame.

Example, with `main` calling `a` and `a` tail-calling `b`. `R_start` is `main`'s return address, `R_main` the address
in `main` right after the call to `a` (the top of the shadow stack is on the right):

| step                                                  | shadow stack                 |
|-------------------------------------------------------|------------------------------|
| `main`: `GUARD_ENTER()`                               | `[R_start]`                  |
| `a`: `GUARD_ENTER()`                                  | `[R_start, R_main]`          |
| `a`: `jmp b` (tail call, `a`'s check never runs)      | `[R_start, R_main]`          |
| `b`: `GUARD_ENTER()` (its return address is `R_main`) | `[R_start, R_main, R_main]`  |
| `b`: `GUARD_RETURN`: `R_main == R_main`, pop          | `[R_start, R_main]`          |
| `main`: `GUARD_RETURN`: `R_start != R_main`           | **violation**                |

Every check compares with the *top* of the shadow stack, which is only the function's own entry if every entry pushed
after it was popped again. `b`'s check passes, but `a`'s entry is never popped and stays on top of `main`'s entry. When
`main` returns, it finds `a`'s stale `R_main` instead of its own `R_start` and Guard reports a violation: a false
positive in a benign program. In general every function that is left through a tail call leaves an entry behind for
its caller to trip over, and in a long-running loop these stale entries pile up until the shadow stack overflows.

`-fno-optimize-sibling-calls` forbids this optimisation, so every call is a real `call`/`ret` pair and every push has
its pop.

---

## Part 2: guardcc

### Why `guard_seal()` is not done in a constructor

Every translation unit registers its functions in its own constructor, and all of them must have run before the
table is sealed. The order in which constructors of different translation units run is not defined by C; with gcc it
follows the link order, which `guardcc` cannot know while rewriting a single file. If a unit sealed the table in a
constructor, the constructor of another unit could run afterwards, and its `guard_register()` would terminate a
correct program. Constructor priorities do not solve this reliably either, since other code (or a library) may use
the same or a later priority. The first statement of `main` is the one place that is certain to run after all
constructors and before the program's own logic.

For the same ordering reason `libguard` creates its bitmap in a constructor with priority 101, so that it exists
before any of the generated registration constructors run.

### Limitations

1. **Only the text of one `.c` file is analysed; headers and macros are not expanded.** A function that this file
   neither defines nor declares itself (for example declared only in a header) is not registered here when its address
   is taken. If the defining file does not take its address either, calling it through a pointer is reported as a
   violation. Functions defined in, and indirect calls inside, macros are not instrumented.
2. **A call through a plain identifier that is not declared in the file is treated as direct.** A global function
   pointer declared in a header (`extern int (*handler)(int);`) is therefore called without a check when written as
   `handler(x)`.

### Tests

`testcases/plain/` holds uninstrumented copies of the test cases, plus `forms.c` with constructs that are easy to
rewrite wrongly; `testcases/multi_tu/` is the two-file program. `make test` builds them with `guardcc` (with
`-Werror`), compares the output of the benign ones with a build without Guard, checks that the attacks are still
blocked, and checks the rewritten `callbacks.c`. `api_demo` is not included because it calls the Guard API itself.

---

## Part 3: Real-world robustness

The `robust` test exercises all three features below. Of the optional fine-grained CFI, nothing is implemented.

### Library functions as targets

`guard_seal()` walks every loaded object with `dl_iterate_phdr` and reads its dynamic symbol table (the number of
symbols comes from `DT_HASH` or `DT_GNU_HASH`):

- **Shared objects:** every defined function symbol goes into a hash set (at most half full, so lookups stay O(1)),
  which is made read-only together with the bitmap. For IFUNC symbols such as `strlen` the symbol is only the
  resolver, so the implementation address is obtained with `dlsym`.
- **The executable:** a non-PIE binary uses its own PLT entry as the address of a library function (`fp = puts`).
  That address lies inside the text segment. It is recognisable as an undefined function symbol with a nonzero value,
  and gets a bit in the bitmap. The executable's own functions are never added this way, so `win()` stays invalid
  even with `-rdynamic`.

`guard_is_valid()` uses the bitmap for addresses in the text segment and the hash set for all others.

### setjmp / longjmp

`GUARD_SETJMP(env)` records the current shadow stack depth for `env` and then calls `setjmp`; `GUARD_LONGJMP` cuts
the shadow stack back to that depth before jumping. The recording function runs as the *argument* of `setjmp`, because
`setjmp` must be called from the frame that is jumped back to, not from a wrapper function. A `longjmp` to an `env`
that was not recorded in this thread, or that is deeper than the current stack, is reported as a violation.
`guardcc` renames `setjmp`/`longjmp` calls to these macros.

### Threads

The shadow stack is thread-local. It is allocated (with its two guard pages) at the thread's first `GUARD_ENTER()`
and freed by the destructor of a `pthread` key when the thread exits, also through `pthread_exit()`. Allocating on
first use means that threads created in any way, including by libraries, are covered, without wrapping
`pthread_create`. The fast path is unchanged: an unallocated stack looks full (`top == limit`).

### Limitations

- Libraries loaded with `dlopen()` after `guard_seal()` are not in the table, so calling into them is reported as a
  violation. Adding them would mean making the sealed table writable again.
- Library targets are accepted only once `guard_seal()` has run, so not in constructors that run before `main`.
- Every function exported by any loaded library is a valid target, including `system()` and `execve()`.
- `sigsetjmp`/`siglongjmp`, `ucontext` switching and `setjmp` taken as a function pointer are not supported.
- At most 64 `jmp_buf`s can be live per thread, and a copy of a `jmp_buf` is not recognised.

---

## Part 4: Evaluation

### Security analysis: attacks Guard does not stop

1. **Calling a different valid target.** The forward-edge check only asks whether the target is *some* registered
   function, not whether this call site should be able to reach it. An attacker who overwrites a function pointer can
   redirect it to any address-taken function of the program, or to any function exported by a loaded library (such as
   `system()`). The `bypass` test case demonstrates this: an overflow of `name` replaces the `on_click` handler
   `greet` with `grant_admin`, which is registered because it is used in another table. The guarded build runs
   `grant_admin()` just like the plain one. Restricting targets per call site (or at least by function type) would
   narrow the choice.
2. **Data-only attacks.** Guard only checks control transfers. An overflow or arbitrary write that changes data, for
   example an `is_admin` flag, a buffer length or the string later passed to `system()`, changes what the program
   does while every call and return still goes exactly where it should. No form of CFI detects this; it needs memory
   safety or data-flow integrity.
3. **Arbitrary write targeting Guard's own data.** The shadow stack stays mapped read/write so that pushes and pops
   work, and its bookkeeping (`base`, `top`, `limit`) is ordinary thread-local memory. An attacker with an arbitrary
   write can therefore:
   - overwrite the saved return address on the real stack *and* the matching entry on the shadow stack with the same
     value, so the check on return passes; or
   - modify `top` so that it points to an attacker-controlled slot holding the forged return address.

   The same holds for the recorded `setjmp` depths and for the pointers to the target tables: the tables themselves
   are read-only, but the variables that point to them are not, so they can be redirected to a forged table. The guard
   pages only catch linear overflows, not targeted writes. Hardware shadow stacks (Intel CET) avoid the first problem
   by making shadow stack pages unwritable by ordinary stores.

### Performance

**Benchmark** (`bench/bench.c`): merge sort of 200 000 integers, 10 times, with the comparator called through a
function pointer, about 33 million comparisons in total. Each comparison is one indirect call plus one function entry
and return. Only the sorting is timed (`CLOCK_MONOTONIC`), and the result is checked.

**Method** (`make bench`): all configurations are built with `gcc -O2` and the shadow stack flags, against the same
separately compiled `libguard`. Runs of the four configurations are interleaved; the table gives the median of 21 runs.

**Machine:** Apple M1, native aarch64 Linux in Docker (4 vCPUs), Ubuntu 24.04, gcc 13.3.0.

| Configuration | Build flag         | Median (s) | Overhead |
|---------------|--------------------|-----------:|---------:|
| No Guard      | `-DGUARD_DISABLE`  |     0.1472 |        - |
| Forward edge  | `-DGUARD_NO_SS`    |     0.1843 |    25.2% |
| Backward edge | `-DGUARD_NO_ICALL` |     0.2509 |    70.5% |
| Both          | (none)             |     0.2837 |    92.8% |

The shadow stack costs almost three times as much as the indirect call check. It makes two calls into `libguard` for
every function execution (push on entry, check and pop on return), and each one accesses thread-local data and writes
to memory. The forward-edge check is a single call per indirect call that only reads the bitmap. The two costs add up
roughly linearly. This is close to a worst case, since the functions do very little work of their own; inlining the
fast paths would reduce the overhead. A second series of 21 runs gave 25.0%, 70.2% and 92.6%.
