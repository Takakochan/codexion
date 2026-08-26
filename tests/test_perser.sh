#!/bin/bash
# Black-box tests for perser (argument parsing / validation).
# Runs the compiled ./codexion binary with various argv combinations
# and checks the exit code (and optionally stderr content).
#
# Usage: ./tests/test_perser.sh   (run from the project root, after `make`)

BIN=./codexion
PASS=0
FAIL=0

# run_test <description> <expected_exit_code> [expected_stderr_substring] -- <args...>
run_test() {
	local desc="$1"
	local expected_code="$2"
	local expected_substr="$3"
	shift 3
	shift # remove the "--" separator

	local output
	output=$("$BIN" "$@" 2>&1)
	local actual_code=$?

	if [ "$actual_code" -ne "$expected_code" ]; then
		echo "FAIL: $desc (exit code: expected $expected_code, got $actual_code)"
		echo "      output: $output"
		FAIL=$((FAIL + 1))
		return
	fi

	if [ -n "$expected_substr" ] && [[ "$output" != *"$expected_substr"* ]]; then
		echo "FAIL: $desc (expected output to contain: '$expected_substr')"
		echo "      output: $output"
		FAIL=$((FAIL + 1))
		return
	fi

	echo "PASS: $desc"
	PASS=$((PASS + 1))
}

if [ ! -x "$BIN" ]; then
	echo "error: $BIN not found or not executable. Run 'make' first."
	exit 1
fi

# ---- valid inputs ----
run_test "valid args, fifo scheduler" 0 "" -- 4 800 200 200 200 5 200 fifo
run_test "valid args, edf scheduler"  0 "" -- 4 800 200 200 200 5 200 edf
run_test "single coder"               0 "" -- 1 800 200 200 200 5 200 fifo
run_test "zero time_to_compile is valid"       0 "" -- 4 800 0 200 200 5 200 fifo
run_test "zero dongle_cooldown is valid"       0 "" -- 4 800 200 200 200 5 0 fifo
run_test "zero compiles_required is valid"     0 "" -- 4 800 200 200 200 0 200 fifo

# ---- argument count ----
run_test "too few arguments" 1 "Missing some parameter" -- 4 800 200 200 200 5 200
run_test "too many arguments" 1 "Missing some parameter" -- 4 800 200 200 200 5 200 fifo extra

# ---- non-numeric / malformed numbers ----
run_test "non-numeric number_of_coders" 1 "invalid numeric argument" -- abc 800 200 200 200 5 200 fifo
run_test "non-numeric time_to_burnout"  1 "invalid numeric argument" -- 4 abc 200 200 200 5 200 fifo
run_test "negative number rejected"     1 "invalid numeric argument" -- 4 -800 200 200 200 5 200 fifo
run_test "empty string argument"        1 "invalid numeric argument" -- 4 "" 200 200 200 5 200 fifo
run_test "float rejected"               1 "invalid numeric argument" -- 4 800.5 200 200 200 5 200 fifo

# ---- number_of_coders == 0 ----
run_test "number_of_coders is zero" 1 "number_of_coders must be greater than 0" -- 0 800 200 200 200 5 200 fifo

# ---- scheduler ----
run_test "invalid scheduler value" 1 "Scheduler must be 'fifo' or 'edf'" -- 4 800 200 200 200 5 200 round_robin
run_test "empty scheduler value"   1 "Scheduler must be 'fifo' or 'edf'" -- 4 800 200 200 200 5 200 ""

echo ""
echo "----------------------------------------"
echo "passed: $PASS, failed: $FAIL"
if [ "$FAIL" -ne 0 ]; then
	exit 1
fi
