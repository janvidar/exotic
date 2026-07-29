#!/bin/sh
#
# Regression tests for exotic itself.  Run from the repository root via
# `make check`, or directly with `sh tests/run_tests.sh`.
#
# SPDX-License-Identifier: MIT

ROOT=$(cd "$(dirname "$0")/.." && pwd)
BUILD=$ROOT/tests/build
CC=${CC:-cc}
CXX=${CXX:-c++}
EXOTIC=$ROOT/exotic
WARN="-Wall -Wextra"

passed=0
failed=0

ok()    { passed=$((passed + 1)); printf '  ok       %s\n' "$1"; }
notok() { failed=$((failed + 1)); printf '  NOT OK   %s\n' "$1"; }

# check <description> <expected-status> <command...>
check()
{
	description=$1
	expected=$2
	shift 2

	"$@" > "$BUILD/last.out" 2> "$BUILD/last.err"
	status=$?

	if [ "$status" -eq "$expected" ]; then
		ok "$description"
	else
		notok "$description (exit $status, expected $expected)"
		sed 's/^/           | /' "$BUILD/last.out" "$BUILD/last.err" | head -20
	fi
}

# check_contains <description> <file> <pattern>
check_contains()
{
	if grep -q -- "$3" "$2" 2>/dev/null; then
		ok "$1"
	else
		notok "$1 (no match for '$3' in $2)"
		sed 's/^/           | /' "$2" | head -20
	fi
}

check_missing()
{
	if grep -q -- "$3" "$2" 2>/dev/null; then
		notok "$1 (unexpected match for '$3' in $2)"
	else
		ok "$1"
	fi
}

rm -rf "$BUILD"
mkdir -p "$BUILD/include/exotic"
cp "$ROOT/src/autotest.h" "$BUILD/include/exotic/exotic.h"

for artefact in "$EXOTIC" "$ROOT/libexotic.a" "$ROOT/libexotic_main.a"; do
	if [ ! -e "$artefact" ]; then
		echo "tests: $artefact is missing - run 'make' first" >&2
		exit 2
	fi
done

INC="-I$BUILD/include -I$ROOT"
LIBS="$ROOT/libexotic_main.a $ROOT/libexotic.a"
# .tcc is a C++ *header* extension to GCC, so the language has to be stated
# explicitly; -x none afterwards stops it applying to the libraries too.
FORCE="-include $ROOT/src/autotest.h"
ASC="-x c"
ASCXX="-x c++"
ENDX="-x none"

cd "$ROOT" || exit 2

# --------------------------------------------------------------------------
echo "generator"
# --------------------------------------------------------------------------

check "single test is registered" 0 \
	"$EXOTIC" -o "$BUILD/one.c" tests/one_test.tcc
check_contains "  ... and appears in the generated source" \
	"$BUILD/one.c" "exotic_add_test"

check "missing input file is fatal" 2 \
	"$EXOTIC" -o "$BUILD/nope.c" tests/does_not_exist.tcc
check "a file with no tests is fatal" 2 \
	"$EXOTIC" -o "$BUILD/empty.c" tests/empty.tcc
check "--allow-empty overrides that" 0 \
	"$EXOTIC" --allow-empty -o "$BUILD/empty.c" tests/empty.tcc
check "duplicate test names are fatal" 2 \
	"$EXOTIC" -o "$BUILD/dup.c" tests/duplicate_a.tcc tests/duplicate_b.tcc

# A failed run must not leave a half-written file for the build to pick up.
if [ -e "$BUILD/nope.c" ]; then
	notok "failed run leaves no output file"
else
	ok "failed run leaves no output file"
fi

"$EXOTIC" --list-tests tests/comments.tcc > "$BUILD/comments.list" 2>&1
check_contains "comment before a test does not hide it" \
	"$BUILD/comments.list" "comment_before_test"
check_contains "comment on the same line does not hide the test" \
	"$BUILD/comments.list" "comment_inside_test"
check_contains "'/*' inside a string literal is not a comment" \
	"$BUILD/comments.list" "slash_star_in_string"
check_missing "commented-out test is not registered" \
	"$BUILD/comments.list" "block_commented_out"
check_missing "multi-line commented-out test is not registered" \
	"$BUILD/comments.list" "multiline_commented_out"
check_missing "EXO_TEST_DISABLED is not registered" \
	"$BUILD/comments.list" "disabled_test"

# --------------------------------------------------------------------------
echo "generated binaries"
# --------------------------------------------------------------------------

check "build generated single-test binary" 0 \
	$CC $WARN $INC -o "$BUILD/one" "$BUILD/one.c" "$ROOT/libexotic.a"
check "run generated single-test binary" 0 "$BUILD/one"
check_contains "  ... and it actually ran the test" \
	"$BUILD/last.out" "Total tests run:  *1"

"$EXOTIC" -o "$BUILD/commas.c" tests/commas.tcc
check "build test body containing commas" 0 \
	$CC $WARN $INC -o "$BUILD/commas" "$BUILD/commas.c" "$ROOT/libexotic.a"
check "run test body containing commas" 0 "$BUILD/commas"

"$EXOTIC" -o "$BUILD/comments.c" tests/comments.tcc
check "build comment fixture" 0 \
	$CC $WARN $INC -o "$BUILD/comments" "$BUILD/comments.c" "$ROOT/libexotic.a"
check "run comment fixture" 0 "$BUILD/comments"

# --------------------------------------------------------------------------
echo "standalone"
# --------------------------------------------------------------------------

check "generate standalone source" 0 \
	"$EXOTIC" --standalone -o "$BUILD/standalone.c" tests/commas.tcc
check "build standalone source without any library" 0 \
	$CC $WARN -I"$ROOT" -o "$BUILD/standalone" "$BUILD/standalone.c"
check "run standalone binary" 0 "$BUILD/standalone"
check "standalone --version works" 0 "$BUILD/standalone" --version
check_contains "  ... and says standalone" "$BUILD/last.out" "standalone"

# --------------------------------------------------------------------------
echo "self-registration (no code generation)"
# --------------------------------------------------------------------------

check "build self-registering single test" 0 \
	$CC $WARN $INC $FORCE $ASC tests/one_test.tcc $ENDX $LIBS -o "$BUILD/auto_one"
check "run self-registering single test" 0 "$BUILD/auto_one"
check_contains "  ... and it ran without a generator" \
	"$BUILD/last.out" "Total tests run:  *1"

check "build self-registering multi-file binary" 0 \
	$CC $WARN $INC $FORCE $ASC \
	tests/one_test.tcc tests/commas.tcc tests/comments.tcc $ENDX $LIBS \
	-o "$BUILD/auto_multi"
check "run self-registering multi-file binary" 0 "$BUILD/auto_multi"
check_contains "  ... with every test from every file" \
	"$BUILD/last.out" "Total tests run:  *8"

# Registration order must follow the source, not constructor order.
"$BUILD/auto_multi" --list-tests > "$BUILD/auto.list" 2>&1
if [ "$(head -1 "$BUILD/auto.list")" = "comma_in_declaration" ]; then
	ok "tests are ordered by source location"
else
	notok "tests are ordered by source location (got $(head -1 "$BUILD/auto.list"))"
fi

# --------------------------------------------------------------------------
echo "C++"
# --------------------------------------------------------------------------

check "build C++ tests, self-registering" 0 \
	$CXX $WARN -pedantic $INC $FORCE $ASCXX tests/cpp_tests.tcc $ENDX $LIBS -o "$BUILD/auto_cpp"
check "run C++ tests" 0 "$BUILD/auto_cpp"

"$EXOTIC" -o "$BUILD/cpp.cc" tests/cpp_tests.tcc
check "build C++ tests through the generator" 0 \
	$CXX $WARN -pedantic $INC -o "$BUILD/cpp" "$BUILD/cpp.cc" "$ROOT/libexotic.a"
check "run generated C++ tests" 0 "$BUILD/cpp"

# --------------------------------------------------------------------------
echo "failure reporting"
# --------------------------------------------------------------------------

$CC $WARN $INC $FORCE $ASC tests/failing.tcc $ENDX $LIBS -o "$BUILD/failing" 2>/dev/null

check "failures produce a non-zero exit status" 1 "$BUILD/failing"
check_contains "  ... naming the failing test" "$BUILD/last.out" "FAIL test 'failing_returns_false'"
check_contains "EXO_ASSERT reports file and line" "$BUILD/last.out" "failing.tcc:[0-9]*: assertion failed: n == 42"
check_contains "EXO_ASSERT_EQ_INT reports both values" "$BUILD/last.out" "(4 != 5)"
check_contains "passing tests among failures still pass" "$BUILD/last.out" "PASS test 'passing_among_failures'"

# --------------------------------------------------------------------------
echo "selection and reporting formats"
# --------------------------------------------------------------------------

check "--list-tests exits 0" 0 "$BUILD/auto_multi" --list-tests
check "positional name selects one test" 0 "$BUILD/auto_multi" comma_operator
check_contains "  ... and runs only that one" "$BUILD/last.out" "Total tests run:  *1"
check "glob selects a group" 0 "$BUILD/auto_multi" 'comma_*'
check_contains "  ... matching three tests" "$BUILD/last.out" "Total tests run:  *3"
check "--filter= works too" 0 "$BUILD/auto_multi" '--filter=comment_*'
check "a name matching nothing is an error" 2 "$BUILD/auto_multi" no_such_test
check "unknown option is an error" 2 "$BUILD/auto_multi" --no-such-option

check "--tap on a passing binary" 0 "$BUILD/auto_multi" --tap
check_contains "  ... emits a TAP header" "$BUILD/last.out" "TAP version 13"
check_contains "  ... emits a plan" "$BUILD/last.out" "1..8"
check_contains "  ... emits ok lines" "$BUILD/last.out" "^ok 1 - "

"$BUILD/failing" --tap > "$BUILD/tap.out" 2>&1
check_contains "--tap reports failures" "$BUILD/tap.out" "^not ok "
check_contains "  ... with the assertion message" "$BUILD/tap.out" "assertion failed"

"$BUILD/failing" --junit="$BUILD/report.xml" > /dev/null 2>&1
check_contains "--junit writes a testsuite" "$BUILD/report.xml" "<testsuite "
check_contains "  ... with failures" "$BUILD/report.xml" "<failure message="
check_contains "  ... and passing cases" "$BUILD/report.xml" "passing_among_failures"
if command -v xmllint > /dev/null 2>&1; then
	check "JUnit report is well-formed XML" 0 xmllint --noout "$BUILD/report.xml"
else
	echo "  skip     JUnit well-formedness (xmllint not installed)"
fi

# --------------------------------------------------------------------------
echo "crash handling"
# --------------------------------------------------------------------------

$CC $WARN $INC $FORCE $ASC tests/crashing.tcc $ENDX $LIBS -o "$BUILD/crashing" 2>/dev/null

"$BUILD/crashing" > "$BUILD/crash.out" 2> "$BUILD/crash.err"
check_contains "a crash names the test on stderr" \
	"$BUILD/crash.err" "test_that_crashes"

check "--fork turns a crash into a failure" 1 "$BUILD/crashing" --fork
check_contains "  ... reporting the signal" "$BUILD/last.out" "killed by signal"
check_contains "  ... and keeps running the other tests" \
	"$BUILD/last.out" "PASS test 'test_after_the_crash'"

# --------------------------------------------------------------------------

echo
echo "--------------------------------------------"
printf 'exotic self-test: %d passed, %d failed\n' "$passed" "$failed"
echo "--------------------------------------------"

[ "$failed" -eq 0 ]
