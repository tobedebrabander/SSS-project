#!/usr/bin/env bash
set -u
B=build
HIJACK=42
pass=0; fail=0
ok(){ echo "PASS $1"; pass=$((pass+1)); }
no(){ echo "FAIL $1 : $2"; fail=$((fail+1)); }

# --- benign ---
for t in callbacks api_demo fork_icall robust; do
  echo "-- Running test $t --"
  if out=$("$B/$t" 2>/dev/null); then ok "$t (benign)"
  else no "$t (benign)" "exited $?"; fi
done

# --- attacks ---
#for t in fptr_overwrite ret_overwrite; do
for t in fptr_overwrite fptr_midfunc ret_overwrite; do
  echo "-- Running test $t --"
  #"$B/$t.plain" >/dev/null 2>&1; p=$?
  #"$B/$t.guard" >/dev/null 2>&1; g=$?
  "$B/$t.plain"; p=$?
  "$B/$t.guard"; g=$?
  if [ "$p" -ne "$HIJACK" ]; then no "$t" "plain did not hijack (exit $p); implement nothing yet? expected $HIJACK"
  elif [ "$g" -eq "$HIJACK" ] || [ "$g" -eq 0 ]; then no "$t" "guarded was NOT blocked (exit $g)"
  else ok "$t (plain hijacks, guarded blocks)"; fi
done

# --- bypass ---
# A documented limitation: the guarded build must be hijacked as well.
for t in bypass; do
  echo "-- Running test $t --"
  "$B/$t.plain"; p=$?
  "$B/$t.guard"; g=$?
  if [ "$p" -ne "$HIJACK" ]; then no "$t" "plain did not hijack (exit $p), expected $HIJACK"
  elif [ "$g" -ne "$HIJACK" ]; then no "$t" "guarded did not hijack (exit $g), expected $HIJACK"
  else ok "$t (Guard bypassed, as documented)"; fi
done

# --- shadow stack exhaustion ---
# Guard must abort (SIGABRT, exit 134) with a clear error, not crash
# with SIGSEGV (exit 139) or run past the end of the shadow stack.
for t in deep_recursion; do
  echo "-- Running test $t --"
  err=$("$B/$t" 2>&1 >/dev/null); g=$?
  echo "$err"
  if [ "$g" -ne 134 ]; then no "$t" "expected abort (exit 134), got exit $g"
  elif ! grep -q "shadow stack overflow" <<<"$err"; then no "$t" "no 'shadow stack overflow' error"
  else ok "$t (shadow stack overflow detected)"; fi
done

# --- guardcc: same sources, instrumented automatically ---
# Benign: same output and exit status 0 with and without guardcc.
for t in callbacks fork_icall robust forms multi_tu; do
  echo "-- Running test guardcc $t --"
  ref=$("$B/ref/$t" 2>/dev/null); r=$?
  out=$("$B/gcc/$t" 2>/dev/null); g=$?
  if [ "$r" -ne 0 ] || [ "$g" -ne 0 ]; then no "guardcc $t" "exit $r without, $g with guardcc"
  elif [ "$out" != "$ref" ]; then no "guardcc $t" "output differs"
  else ok "guardcc $t (same output)"; fi
done

for t in fptr_overwrite fptr_midfunc ret_overwrite; do
  echo "-- Running test guardcc $t --"
  "$B/ref/$t" >/dev/null 2>&1; p=$?
  "$B/gcc/$t" >/dev/null 2>&1; g=$?
  if [ "$p" -ne "$HIJACK" ]; then no "guardcc $t" "plain did not hijack (exit $p)"
  elif [ "$g" -ne 134 ]; then no "guardcc $t" "expected abort (exit 134), got exit $g"
  else ok "guardcc $t (blocked)"; fi
done

echo "-- Running test guardcc bypass --"
"$B/ref/bypass" >/dev/null 2>&1; p=$?
"$B/gcc/bypass" >/dev/null 2>&1; g=$?
if [ "$p" -eq "$HIJACK" ] && [ "$g" -eq "$HIJACK" ]; then ok "guardcc bypass (bypassed, as documented)"
else no "guardcc bypass" "expected exit $HIJACK twice, got $p and $g"; fi

echo "-- Running test guardcc deep_recursion --"
err=$("$B/gcc/deep_recursion" 2>&1 >/dev/null); g=$?
if [ "$g" -eq 134 ] && grep -q "shadow stack overflow" <<<"$err"; then ok "guardcc deep_recursion (overflow detected)"
else no "guardcc deep_recursion" "exit $g"; fi

# Every indirect call in callbacks is wrapped, and no direct call is.
echo "-- Running test guardcc rewrite of callbacks --"
f=testcases/plain/callbacks.guard.c
missing=""
for callee in 'fp' 'o.fn' 'table[1]' 'pick(0)'; do
  grep -qF "GUARD_ICALL($callee)(" "$f" || missing="$missing $callee"
done
total=$(grep -o 'GUARD_ICALL(' "$f" | wc -l)
if [ -n "$missing" ]; then no "rewrite" "not wrapped:$missing"
elif [ "$total" -ne 4 ]; then no "rewrite" "expected 4 wrapped calls, found $total"
elif grep -qE 'GUARD_ICALL\((printf|add|mul|pick)\)' "$f"; then no "rewrite" "a direct call is wrapped"
else ok "rewrite (indirect calls wrapped, direct calls not)"; fi

echo "-----"
echo "$pass passed, $fail failed"
[ "$fail" -eq 0 ]
