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

# check_count <description> <file> <pattern> <expected>
check_count()
{
	got=$(grep -c -- "$3" "$2" 2>/dev/null)
	if [ "${got:-0}" -eq "$4" ]; then
		ok "$1"
	else
		notok "$1 (found ${got:-0} of '$3', expected $4)"
	fi
}

# line_of <file> <pattern> <first|last>
line_of()
{
	if [ "$3" = "last" ]; then
		grep -n -- "$2" "$1" 2>/dev/null | tail -1 | cut -d: -f1
	else
		grep -n -- "$2" "$1" 2>/dev/null | head -1 | cut -d: -f1
	fi
}

# check_before <description> <file> <pat-a> <first|last> <pat-b> <first|last>
check_before()
{
	a=$(line_of "$2" "$3" "$4")
	b=$(line_of "$2" "$5" "$6")
	if [ -n "$a" ] && [ -n "$b" ] && [ "$a" -lt "$b" ]; then
		ok "$1"
	else
		notok "$1 ($4 '$3' at ${a:-none}, $6 '$5' at ${b:-none})"
		sed 's/^/           | /' "$2" | head -20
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

# --standalone's contract is that the result links against no library.  An
# absolute input path means no -I is needed either, so this build sees neither
# the exotic header nor libexotic: if anything ever creeps back into the
# generated source that needs them, it fails here.
check "generate standalone from an absolute path" 0 \
	"$EXOTIC" --standalone -o "$BUILD/sa_clean.c" "$ROOT/tests/commas.tcc"
check "build it with no include path and no library at all" 0 \
	$CC $WARN -o "$BUILD/sa_clean" "$BUILD/sa_clean.c"
check "run it" 0 "$BUILD/sa_clean"

check "the same source builds as C++" 0 \
	$CXX $WARN -x c++ "$BUILD/sa_clean.c" $ENDX -o "$BUILD/sa_cpp"
check "run standalone C++ binary" 0 "$BUILD/sa_cpp"

# Whole-program: every .tcc has to go through one invocation, since each output
# defines main() and the runtime and so two of them cannot be linked together.
check "several files through one invocation" 0 \
	"$EXOTIC" --standalone -o "$BUILD/sa_multi.c" \
	"$ROOT/tests/one_test.tcc" "$ROOT/tests/commas.tcc"
check "  ... build" 0 $CC $WARN -o "$BUILD/sa_multi" "$BUILD/sa_multi.c"
check "  ... and run every test from every file" 0 "$BUILD/sa_multi"
check_contains "  ... all four of them" "$BUILD/last.out" "Total tests run:  *4"

# --------------------------------------------------------------------------
echo "vendored sources (no library, no generator)"
# --------------------------------------------------------------------------

# The combination --standalone cannot give: no library to link *and* one
# translation unit per test file.  Needs no generator, so it is what a project
# vendoring exotic should reach for.
check "build against the runtime sources directly" 0 \
	$CC $WARN $INC $FORCE $ASC tests/one_test.tcc tests/commas.tcc \
	$ENDX src/autotest.c src/exotic_main.c -o "$BUILD/vendored"
check "run it" 0 "$BUILD/vendored"
check_contains "  ... with every test" "$BUILD/last.out" "Total tests run:  *4"

# Same-named statics in two files, which one translation unit cannot take.
check "  ... and per-file fixtures work there too" 0 \
	$CC $WARN $INC $FORCE $ASC tests/fixture.tcc tests/fixture_other.tcc \
	$ENDX src/autotest.c src/exotic_main.c -o "$BUILD/vendored_fx"
check "run it" 0 "$BUILD/vendored_fx"

# --------------------------------------------------------------------------
echo "compiler diagnostics"
# --------------------------------------------------------------------------

# Matters under --standalone, where the runtime is compiled with the consumer's
# flags rather than shipped prebuilt.
check "the runtime builds under -Wformat-nonliteral -Werror" 0 \
	$CC $WARN -Wformat-nonliteral -Werror -Isrc -c src/autotest.c \
	-o "$BUILD/fmtcheck.o"

# The format attribute has to actually check call sites, or it is decoration.
check "a mismatched format argument fails to compile" 1 \
	$CC $WARN -Werror $INC -c tests/badformat.c -o "$BUILD/badformat.o"
check_contains "  ... naming the format problem" "$BUILD/last.err" "format"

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
echo "setup and teardown"
# --------------------------------------------------------------------------

check "build a binary with two independent fixtures" 0 \
	$CC $WARN $INC $FORCE $ASC tests/fixture.tcc tests/fixture_other.tcc \
	$ENDX $LIBS -o "$BUILD/fixture"

"$BUILD/fixture" -p > "$BUILD/fx.out" 2>&1
check "fixtures do not disturb the results" 0 "$BUILD/fixture"

check_count "setup runs exactly once" "$BUILD/fx.out" '\[setup\]' 1
check_count "teardown runs exactly once" "$BUILD/fx.out" '\[teardown' 1
check_before "setup precedes the first test of its file" \
	"$BUILD/fx.out" '\[setup\]' first '\[test one\]' first
check_before "teardown follows the last test of its file" \
	"$BUILD/fx.out" '\[test two\]' last '\[teardown' first
check_before "  ... and follows that test's result line" \
	"$BUILD/fx.out" "PASS test 'fixture_second_sees_setup'" first '\[teardown' first

# Each file's hooks are keyed to that file, so the second fixture is separate.
check_count "a second file gets its own setup" "$BUILD/fx.out" '\[other setup\]' 1
check_before "one file's teardown precedes the next file's setup" \
	"$BUILD/fx.out" '\[teardown' first '\[other setup\]' first

# --sort=name interleaves the two files; each hook must still run once.
"$BUILD/fixture" -p --sort=name > "$BUILD/fx.sort" 2>&1
check_count "--sort=name still sets up once" "$BUILD/fx.sort" '\[setup\]' 1
check_count "--sort=name still tears down once" "$BUILD/fx.sort" '\[teardown' 1
check_before "--sort=name tears down after the file's last test" \
	"$BUILD/fx.sort" "PASS test 'fixture_second_sees_setup'" first '\[teardown' first

# A file whose tests are all filtered out must cost nothing.
"$BUILD/fixture" -p 'fixture_first*' > "$BUILD/fx.filter" 2>&1
check_contains "a selected file is still set up" "$BUILD/fx.filter" '\[setup\]'
check_missing "a filtered-out file is not set up" \
	"$BUILD/fx.filter" '\[other setup\]'

"$BUILD/fixture" --list-tests > "$BUILD/fx.list" 2>&1
check_missing "--list-tests builds no fixture" "$BUILD/fx.list" '\[setup\]'

check "build the failing-setup fixture" 0 \
	$CC $WARN $INC $FORCE $ASC tests/fixture_fail.tcc $ENDX $LIBS \
	-o "$BUILD/fixture_fail"

check "a failed setup fails the file" 1 "$BUILD/fixture_fail"
check_contains "  ... naming the file that could not be set up" \
	"$BUILD/last.out" "setup failed for .*fixture_fail.tcc"
check_count "  ... for every test in it" "$BUILD/last.out" "FAIL test" 2
check_missing "  ... without running any of them" \
	"$BUILD/last.out" "this must not be printed"
check_contains "  ... and the teardown still releases the fixture" \
	"$BUILD/last.out" "teardown ran anyway"

# Under --fork each test is its own process, so the fixture is built per test.
"$BUILD/fixture" -p --fork > "$BUILD/fx.fork" 2>&1
check_count "--fork sets up once per test" "$BUILD/fx.fork" '\[setup\]' 2
check_count "--fork tears down once per test" "$BUILD/fx.fork" '\[teardown' 2
# _exit() does not flush stdio: without an explicit flush this output is lost.
check_contains "--fork keeps what the child printed" "$BUILD/fx.fork" '\[test one\]'

# Hooks need one translation unit per file, which the generator cannot give.
check "the generator refuses EXO_SETUP" 2 \
	"$EXOTIC" -o "$BUILD/hook.c" tests/fixture.tcc
check_contains "  ... pointing at MODE AUTO" "$BUILD/last.err" "MODE AUTO"
check "--standalone refuses it too" 2 \
	"$EXOTIC" --standalone -o "$BUILD/hook.c" tests/fixture.tcc

# --------------------------------------------------------------------------
echo "C++"
# --------------------------------------------------------------------------

check "build C++ fixtures" 0 \
	$CXX $WARN -pedantic $INC $FORCE $ASCXX tests/fixture.tcc $ENDX $LIBS \
	-o "$BUILD/fixture_cpp"
check "run C++ fixtures" 0 "$BUILD/fixture_cpp"
check_contains "  ... with the setup having run" "$BUILD/last.out" '\[setup\]'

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
echo "assertions"
# --------------------------------------------------------------------------

check "build the assertion fixture" 0 \
	$CC $WARN $INC $FORCE $ASC tests/asserts.tcc $ENDX $LIBS -o "$BUILD/asserts"
check "every new assertion passes when it should" 0 "$BUILD/asserts"

check "the assertions build as C++ too" 0 \
	$CXX $WARN -pedantic $INC $FORCE $ASCXX tests/asserts.tcc $ENDX $LIBS \
	-o "$BUILD/asserts_cpp"
check "  ... and pass there" 0 "$BUILD/asserts_cpp"

$CC $WARN $INC $FORCE $ASC tests/asserts_fail.tcc $ENDX $LIBS \
	-o "$BUILD/asserts_fail" 2>/dev/null
"$BUILD/asserts_fail" -f > "$BUILD/asserts.out" 2>&1

# The values differ only above bit 32, so a comparison through a 32-bit long
# would call them equal.  This is what EXO_ASSERT_EQ_INT gets wrong on LLP64.
check_contains "EXO_ASSERT_EQ_UINT compares past 32 bits" \
	"$BUILD/asserts.out" "(4294967297 != 8589934593)"
check_contains "EXO_ASSERT_NE_UINT names the shared value" \
	"$BUILD/asserts.out" "7 != 7 (both 7)"
check_contains "EXO_ASSERT_NOT_NULL reports the null" \
	"$BUILD/asserts.out" "absent is not NULL (was NULL)"
check_contains "EXO_ASSERT_NULL reports the pointer" \
	"$BUILD/asserts.out" "&present is NULL (was 0x"
check_contains "EXO_ASSERT_MEM_EQ reports the first differing offset" \
	"$BUILD/asserts.out" "differ at offset 2: 0x03 != 0x09"
check_contains "  ... and which buffer was null" \
	"$BUILD/asserts.out" "right buffer is NULL"
check_contains "EXO_ASSERT_STR_NE reports the shared string" \
	"$BUILD/asserts.out" 'both "same"'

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
echo "skipping"
# --------------------------------------------------------------------------

check "build a binary that skips" 0 \
	$CC $WARN $INC $FORCE $ASC tests/skipping.tcc $ENDX $LIBS -o "$BUILD/skipping"

# A real failure is present, so the run still fails; the skip is not what did it.
check "a skip alongside a failure still exits 1" 1 "$BUILD/skipping"
check_contains "  ... reporting the skip with its reason" \
	"$BUILD/last.out" "SKIP test 'skip_when_the_machine_cannot'.*no multicast route"
check_contains "  ... counting it separately from passes and failures" \
	"$BUILD/last.out" "Tests skipped: *1"
check_contains "  ... and returning zero is still a failure" \
	"$BUILD/last.out" "FAIL test 'skip_is_not_implied_by_returning_zero'"

check "passes and skips alone exit 0" 0 \
	"$BUILD/skipping" 'skip_when*' 'skip_does*'

check "build a binary where everything skips" 0 \
	$CC $WARN $INC $FORCE $ASC tests/skipping_only.tcc $ENDX $LIBS \
	-o "$BUILD/skipping_only"
# 77 is the autotools convention, and what SKIP_RETURN_CODE is set to.
check "a wholly skipped run exits 77" 77 "$BUILD/skipping_only"

check "build a fixture whose setup skips" 0 \
	$CC $WARN $INC $FORCE $ASC tests/skipping_setup.tcc $ENDX $LIBS \
	-o "$BUILD/skipping_setup"
check "a setup that skips skips its file" 77 "$BUILD/skipping_setup"
check_count "  ... for every test in it" "$BUILD/last.out" "SKIP test" 2
check_missing "  ... without running any of them" \
	"$BUILD/last.out" "this must not be printed"
check_contains "  ... and the teardown still runs" \
	"$BUILD/last.out" "teardown after a skipped setup"

"$BUILD/skipping" --tap > "$BUILD/skip.tap" 2>&1
check_contains "TAP spells a skip as TAP 13 does" \
	"$BUILD/skip.tap" "^ok 1 - skip_when_the_machine_cannot # SKIP no multicast"
check_contains "  ... and still counts it in the plan" "$BUILD/skip.tap" "1\.\.3"

"$BUILD/skipping" --junit="$BUILD/skip.xml" > /dev/null 2>&1
check_contains "JUnit emits a skipped element" "$BUILD/skip.xml" "<skipped message="
check_contains "  ... with the reason" "$BUILD/skip.xml" "no multicast route"
check_contains "  ... and a suite-level count" "$BUILD/skip.xml" "skipped=\"1\""
if command -v xmllint > /dev/null 2>&1; then
	check "JUnit skip report is well-formed XML" 0 xmllint --noout "$BUILD/skip.xml"
fi

# The skip has to survive the process boundary --fork puts between the test and
# the reporting.
check "--fork carries a wholly skipped run out as 77" 77 \
	"$BUILD/skipping_only" --fork
"$BUILD/skipping" --fork > "$BUILD/skip.fork" 2>&1
check_contains "--fork keeps the skip reason" \
	"$BUILD/skip.fork" "SKIP test 'skip_when_the_machine_cannot'.*no multicast route"
check "--fork skips a file whose setup skipped" 77 "$BUILD/skipping_setup" --fork

# --------------------------------------------------------------------------
echo "test ordering"
# --------------------------------------------------------------------------

"$BUILD/auto_multi" --sort=random -p > "$BUILD/rand.out" 2>&1
check_contains "--sort=random reports the seed it chose" \
	"$BUILD/rand.out" "^exotic: --sort=random:[0-9]"

"$BUILD/auto_multi" --sort=random:42 -p > "$BUILD/seed42.a" 2>&1
"$BUILD/auto_multi" --sort=random:42 -p > "$BUILD/seed42.b" 2>&1
if cmp -s "$BUILD/seed42.a" "$BUILD/seed42.b"; then
	ok "the same seed reproduces the same order"
else
	notok "the same seed reproduces the same order"
fi

"$BUILD/auto_multi" --sort=random:7 -p > "$BUILD/seed7" 2>&1
if cmp -s "$BUILD/seed42.a" "$BUILD/seed7"; then
	notok "different seeds give different orders"
else
	ok "different seeds give different orders"
fi

# CTest discovery reads --list-tests at build time and must not see it move.
"$BUILD/auto_multi" --sort=random --list-tests > "$BUILD/rand.list1" 2>&1
"$BUILD/auto_multi" --sort=random --list-tests > "$BUILD/rand.list2" 2>&1
if cmp -s "$BUILD/rand.list1" "$BUILD/rand.list2"; then
	ok "--list-tests is not shuffled"
else
	notok "--list-tests is not shuffled"
fi

check "a malformed seed is an error" 2 "$BUILD/auto_multi" --sort=random:abc
check_contains "  ... saying so" "$BUILD/last.err" "not a seed"

"$BUILD/auto_multi" --sort=random:99 --tap > "$BUILD/rand.tap" 2>&1
check_contains "TAP reports the seed as a comment, not as output" \
	"$BUILD/rand.tap" "^# sort=random:99"

# The point of the feature: a test that only passes because another ran first.
$CC $WARN $INC $FORCE $ASC tests/coupled.tcc $ENDX $LIBS -o "$BUILD/coupled" 2>/dev/null
check "coupled tests pass in source order, hiding the dependency" 0 \
	"$BUILD/coupled"
check "  ... and a reordering seed exposes it" 1 \
	"$BUILD/coupled" --sort=random:2
check "  ... while another seed keeps the passing order" 0 \
	"$BUILD/coupled" --sort=random:1

# The complementary polarity, and the only one that per-process running cannot
# see: the victim passes alone, so DISCOVER and --fork both report it green.
$CC $WARN $INC $FORCE $ASC tests/coupled_poison.tcc $ENDX $LIBS \
	-o "$BUILD/poison" 2>/dev/null
check "a test broken by another passes in source order" 0 "$BUILD/poison"
check "  ... and passes alone, which is why isolation hides it" 0 \
	"$BUILD/poison" poison_victim_passes_on_its_own
check "  ... and --fork hides it for the same reason" 0 "$BUILD/poison" --fork
check "  ... but a randomised order finds it" 1 \
	"$BUILD/poison" --sort=random:2

# Random order interleaves files, so this is the same rule --sort=name exercises.
"$BUILD/fixture" -p --sort=random:3 > "$BUILD/fx.rand" 2>&1
check_count "random order still sets up each file once" \
	"$BUILD/fx.rand" '\[setup\]' 1
check_count "  ... and tears each down once" "$BUILD/fx.rand" '\[teardown' 1

# The sort used to be applied before a generated main() added its tests, so it
# did nothing at all in MODE GENERATE.
"$EXOTIC" -o "$BUILD/sorted.c" tests/one_test.tcc tests/commas.tcc > /dev/null 2>&1
$CC $WARN $INC -o "$BUILD/sorted" "$BUILD/sorted.c" "$ROOT/libexotic.a" 2>/dev/null
"$BUILD/sorted" --sort=name --list-tests > "$BUILD/sorted.list" 2>&1
if [ "$(head -1 "$BUILD/sorted.list")" = "comma_in_declaration" ]; then
	ok "--sort=name works in generated mode too"
else
	notok "--sort=name works in generated mode too (got $(head -1 "$BUILD/sorted.list"))"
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
