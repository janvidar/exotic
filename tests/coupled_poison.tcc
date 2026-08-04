/*
 * The complementary case to coupled.tcc, and the one that nothing but an
 * in-process randomised run will find.
 *
 * The victim passes on its own, and fails only when the other test happened to
 * run before it.  In source order it runs first, so the suite is green; under
 * DISCOVER each test gets its own process, so neither can see the other and
 * both pass.  Only running them in one process, in the other order, shows it.
 *
 * Driven from run_tests.sh with fixed seeds, so it is deterministic there.
 */

static int poisoned;

EXO_TEST(poison_victim_passes_on_its_own, {
	return !poisoned;
});

EXO_TEST(poison_source_breaks_the_victim, {
	poisoned = 1;
	return 1;
});
