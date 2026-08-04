/* Setup and teardown ordering.  The markers printed here are what
 * run_tests.sh checks: setup must precede every test in this file, teardown
 * must follow all of them, and each must happen exactly once. */

#include <stdio.h>

static int fixture_ready;
static int fixture_uses;

EXO_SETUP({
	printf("[setup]\n");
	fixture_ready = 1;
	return 1;
});

EXO_TEARDOWN({
	printf("[teardown after %d uses]\n", fixture_uses);
	fixture_ready = 0;
	return 1;
});

EXO_TEST(fixture_first_sees_setup, {
	printf("[test one]\n");
	fixture_uses++;
	return fixture_ready;
});

EXO_TEST(fixture_second_sees_setup, {
	printf("[test two]\n");
	fixture_uses++;
	return fixture_ready;
});
