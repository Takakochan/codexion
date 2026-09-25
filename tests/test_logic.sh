#!/bin/bash
# Black-box logic/concurrency tests for codexion.
# Runs the compiled ./codexion binary on several scenarios and checks
# properties of its behavior (not just its exit code):
#   - mutual exclusion: two coders that share a dongle (adjacent coders in
#     the ring) must never be "is compiling" at the same time
#   - liveness: with comfortable parameters, the simulation must reach
#     "finished" without anyone burning out
#   - the N == 1 edge case: a single coder can never actually compile
#     (there is only one dongle, and compiling needs two), so it must
#     burn out without ever printing "is compiling"
#   - burnout precision: when parameters are deliberately tight, the
#     printed burnout timestamp must be close to time_to_burnout
#
# The standard log format does not include which dongle was used, so the
# mutual-exclusion check is derived indirectly from the ring topology:
# coder i always shares a dongle with coder (i mod N) + 1.
#
# Usage: ./tests/test_logic.sh   (run from the project root, after `make`)

BIN=./codexion
PASS=0
FAIL=0

if [ ! -x "$BIN" ]; then
	echo "error: $BIN not found or not executable. Run 'make' first."
	exit 1
fi

# check_mutual_exclusion <log_file> <N>
# Fails if two adjacent coders were ever "is compiling" at overlapping times.
check_mutual_exclusion() {
	local log="$1"
	local n="$2"
	awk -v N="$n" '
		{
			ts = $1
			coder = $2
			action = $3 " " $4
			if (action == "is compiling")
				start[coder] = ts
			else if (action == "is debugging" && (coder in start)) {
				count[coder]++
				s[coder"_"count[coder]] = start[coder]
				e[coder"_"count[coder]] = ts
				delete start[coder]
			}
		}
		END {
			violations = 0
			for (i = 1; i <= N; i++) {
				j = (i % N) + 1
				for (a = 1; a <= count[i]; a++) {
					s1 = s[i"_"a]; e1 = e[i"_"a]
					for (b = 1; b <= count[j]; b++) {
						s2 = s[j"_"b]; e2 = e[j"_"b]
						if (s1 < e2 && s2 < e1) {
							printf "VIOLATION: coder %d compiling [%d,%d) overlaps coder %d compiling [%d,%d)\n", i, s1, e1, j, s2, e2
							violations++
						}
					}
				}
			}
			print "VIOLATIONS=" violations
		}
	' "$log"
}

run_mutex_test() {
	local desc="$1"
	shift
	local n="$1"
	local log
	log=$(mktemp)
	timeout 6 "$BIN" "$@" > "$log" 2>&1

	local result
	result=$(check_mutual_exclusion "$log" "$n")
	local violations
	violations=$(echo "$result" | grep -oE 'VIOLATIONS=[0-9]+' | cut -d= -f2)

	if [ "$violations" != "0" ]; then
		echo "FAIL: $desc (mutual exclusion violated)"
		echo "$result" | grep VIOLATION:
		FAIL=$((FAIL + 1))
	else
		echo "PASS: $desc"
		PASS=$((PASS + 1))
	fi
	rm -f "$log"
}

run_liveness_test() {
	local desc="$1"
	shift
	local log
	log=$(mktemp)
	timeout 6 "$BIN" "$@" > "$log" 2>&1

	if grep -q "burned out" "$log"; then
		echo "FAIL: $desc (unexpected burnout with comfortable parameters)"
		grep "burned out" "$log"
		FAIL=$((FAIL + 1))
	elif ! grep -q "finished" "$log"; then
		echo "FAIL: $desc (did not reach 'finished' within timeout)"
		FAIL=$((FAIL + 1))
	else
		echo "PASS: $desc"
		PASS=$((PASS + 1))
	fi
	rm -f "$log"
}

# ---- N == 1: must burn out without ever compiling ----
test_single_coder_never_compiles() {
	local desc="single coder (N=1) burns out without ever compiling"
	local log
	log=$(mktemp)
	timeout 3 "$BIN" 1 300 60 60 60 3 30 fifo > "$log" 2>&1

	if grep -q "is compiling" "$log"; then
		echo "FAIL: $desc (a single coder should never be able to compile)"
		FAIL=$((FAIL + 1))
	elif ! grep -q "burned out" "$log"; then
		echo "FAIL: $desc (expected a burnout)"
		FAIL=$((FAIL + 1))
	else
		echo "PASS: $desc"
		PASS=$((PASS + 1))
	fi
	rm -f "$log"
}

# ---- burnout precision: reported timestamp close to time_to_burnout ----
test_burnout_precision() {
	local desc="burnout is reported within 10ms of time_to_burnout"
	local burnout=300
	local log
	log=$(mktemp)
	timeout 3 "$BIN" 1 "$burnout" 60 60 60 3 30 fifo > "$log" 2>&1

	local reported
	reported=$(grep "burned out" "$log" | awk '{print $1}')

	if [ -z "$reported" ]; then
		echo "FAIL: $desc (no burnout line found)"
		FAIL=$((FAIL + 1))
		rm -f "$log"
		return
	fi

	local diff=$((reported - burnout))
	local abs_diff=${diff#-}
	if [ "$abs_diff" -gt 10 ]; then
		echo "FAIL: $desc (reported at ${reported}ms, expected close to ${burnout}ms, off by ${abs_diff}ms)"
		FAIL=$((FAIL + 1))
	else
		echo "PASS: $desc (reported at ${reported}ms, target ${burnout}ms)"
		PASS=$((PASS + 1))
	fi
	rm -f "$log"
}

echo "-- mutual exclusion (adjacent coders never compile at the same time) --"
run_mutex_test "N=2, fifo"        2 2 6000 60 60 60 5 30 fifo
run_mutex_test "N=3, fifo"        3 3 6000 60 60 60 5 30 fifo
run_mutex_test "N=5, fifo, tight cooldown" 5 5 8000 60 60 60 5 20 fifo
run_mutex_test "N=5, edf"         5 5 8000 60 60 60 5 20 edf
run_mutex_test "N=8, fifo, more contention" 8 8 10000 50 50 50 4 30 fifo

echo ""
echo "-- liveness (no one burns out when parameters are comfortable) --"
run_liveness_test "N=2, fifo"  2 3000 200 200 200 5 200 fifo
run_liveness_test "N=4, fifo"  4 6000 60 60 60 6 25 fifo
run_liveness_test "N=6, edf"   6 8000 60 60 60 6 25 edf

echo ""
echo "-- edge cases --"
test_single_coder_never_compiles
test_burnout_precision

echo ""
echo "----------------------------------------"
echo "passed: $PASS, failed: $FAIL"
if [ "$FAIL" -ne 0 ]; then
	exit 1
fi
