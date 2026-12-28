#!/bin/sh
# Runs every check and writes VERIFY.md. REQUIRE_ALL=1 makes a skipped check count as a failure.
cd "$(dirname "$0")"
R=VERIFY.md; L=$(mktemp); fail=0
printf '# Verification report\n%s on %s\n\n| Check | Result |\n|---|---|\n' "$(date -u +%FT%TZ)" "$(uname -sm)" > $R
check() { name=$1; shift; timeout 600 sh -c "$*" >$L 2>&1; rc=$?
  case $rc in 0) s=PASS;; 77) s="NOT RUN: $(tail -1 $L)"; [ "${REQUIRE_ALL:-0}" = 1 ] && fail=1;; *) s=FAIL; fail=1; echo "--- $name"; tail -15 $L;; esac
  echo "| $name | $s |" >> $R; echo "$name: $s"; }
check "Desktop (fake model)"      "python3 test.py"
check "Canary logic"              "python3 test_canary.py"
check "Data store"                "python3 test_data.py"
check "Terminal view"             "python3 test_tui.py"
check "Compiler"                  "make -C mymodular && make -C mymodular test"
check "Compiler wiring"           "make -C mymodular && python3 test_myc.py"
check "Northstar"                 "make -C northstar test && sh northstar/tests/test_boot_args.sh"
check "Slot writer and updates"   "sh slotwriter/test.sh && sh slotwriter/test_update.sh"
check "UEFI app (stand-in)"       "cd qemu && sh build.sh && sh mkmarker.sh && cc -o out/fakefw fakefw.c && out/fakefw"
check "Real bubblewrap sandbox"   "make -C mymodular && python3 test_real.py"
check "Real QEMU boot"            "sh qemu/test-qemu.sh"
rm -f $L; exit $fail
