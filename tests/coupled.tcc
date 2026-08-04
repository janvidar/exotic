/*
 * Two tests coupled through process-wide state.  In source order the second
 * passes only because the first ran before it and left something behind; in
 * the other order it fails.  This is the class of bug --sort=random exists to
 * find, and the reason CTest's --schedule-random cannot substitute for it:
 * under one-test-per-process discovery neither test can observe the other.
 *
 * Driven from run_tests.sh with fixed seeds, so it is deterministic there.
 */

static int leaked_state;

EXO_TEST(coupled_leaves_state_behind, {
	leaked_state = 1;
	return 1;
});

EXO_TEST(coupled_depends_on_the_leak, {
	return leaked_state;
});
