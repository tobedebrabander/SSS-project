CC      := gcc
WARN    := -Wall -Wextra
STD     := -std=gnu11
DEBUG   := -g -O0

# Flags that keep the attacks from being masked by other mitigations.
# Do NOT use these for libguard itself.
ATTACK_HARDEN := -fno-stack-protector -no-pie -fcf-protection=none -rdynamic

# Flags the shadow stack relies on.
SS_FLAGS := -fno-omit-frame-pointer -fno-optimize-sibling-calls -falign-functions=16

CFLAGS  := $(STD) $(WARN) $(DEBUG) $(SS_FLAGS) -pthread
LDLIBS  := -ldl

BUILD   := build
LIB     := $(BUILD)/guard.o

# Benign tests: same output with and without Guard.
BENIGN  := callbacks api_demo fork_icall robust
# Attack tests: hijack when plain, blocked when guarded.
ATTACK  := fptr_overwrite fptr_midfunc ret_overwrite
# Bypass tests: attacks Guard does not stop, so both builds are hijacked.
BYPASS  := bypass
# Exhaustion tests: guarded only, must stop with a clear shadow stack error.
EXHAUST := deep_recursion

# Built with guardcc from uninstrumented sources, and with plain gcc for
# comparison. api_demo is left out: it calls the Guard API itself.
PLAIN   := callbacks fork_icall robust forms $(ATTACK) $(BYPASS) $(EXHAUST) multi_tu
GUARDCC_FLAGS := $(STD) $(WARN) -Werror $(DEBUG) $(ATTACK_HARDEN) -pthread -Itestcases

.PHONY: all test bench clean
all: $(addprefix $(BUILD)/,$(BENIGN)) \
     $(addprefix $(BUILD)/,$(EXHAUST)) \
     $(addprefix $(BUILD)/,$(addsuffix .plain,$(ATTACK) $(BYPASS))) \
     $(addprefix $(BUILD)/,$(addsuffix .guard,$(ATTACK) $(BYPASS))) \
     $(addprefix $(BUILD)/gcc/,$(PLAIN)) \
     $(addprefix $(BUILD)/ref/,$(PLAIN))

$(BUILD):
	mkdir -p $(BUILD)

$(LIB): libguard/guard.c libguard/guard.h | $(BUILD)
	$(CC) $(CFLAGS) -Ilibguard -c $< -o $@

# Benign (guarded) test binaries.
$(BUILD)/%: testcases/%.c $(LIB) | $(BUILD)
	$(CC) $(CFLAGS) $(ATTACK_HARDEN) -Ilibguard -Itestcases $< $(LIB) -o $@ $(LDLIBS)

# Attack binaries, plain: macros disabled, no libguard logic -> hijack.
$(BUILD)/%.plain: testcases/%.c | $(BUILD)
	$(CC) $(CFLAGS) $(ATTACK_HARDEN) -DGUARD_DISABLE -Ilibguard -Itestcases \
	    $< libguard/guard.c -o $@ $(LDLIBS)

# Attack binaries, guarded.
$(BUILD)/%.guard: testcases/%.c $(LIB) | $(BUILD)
	$(CC) $(CFLAGS) $(ATTACK_HARDEN) -Ilibguard -Itestcases $< $(LIB) -o $@ $(LDLIBS)

# guardcc builds, and the same sources without Guard.
GUARDCC_DEPS := guardcc rewriter/guardcc.py rewriter/guardlib.py libguard/guard.c libguard/guard.h
REF_FLAGS := $(CFLAGS) $(ATTACK_HARDEN) -Itestcases

$(BUILD)/gcc $(BUILD)/ref:
	mkdir -p $@

$(BUILD)/gcc/%: testcases/plain/%.c $(GUARDCC_DEPS) | $(BUILD)/gcc
	./guardcc -o $@ $(GUARDCC_FLAGS) $< $(LDLIBS)

$(BUILD)/ref/%: testcases/plain/%.c | $(BUILD)/ref
	$(CC) $(REF_FLAGS) $< -o $@ $(LDLIBS)

MULTI_TU := testcases/multi_tu/main.c testcases/multi_tu/ops.c

$(BUILD)/gcc/multi_tu: $(MULTI_TU) $(GUARDCC_DEPS) | $(BUILD)/gcc
	./guardcc -o $@ $(GUARDCC_FLAGS) $(MULTI_TU) $(LDLIBS)

$(BUILD)/ref/multi_tu: $(MULTI_TU) | $(BUILD)/ref
	$(CC) $(REF_FLAGS) $(MULTI_TU) -o $@ $(LDLIBS)

test: all
	@./run_tests.sh

# Overhead of forward-edge and backward-edge protection.
bench:
	@CC=$(CC) ./bench/run_bench.sh

clean:
	rm -rf $(BUILD) *.guard.c testcases/*/*.guard.c
