/* A setup that fails must fail every test in its file without running any of
 * them, and the teardown must still run so a partial fixture is released. */

#include <stdio.h>

EXO_SETUP({
	printf("[failing setup]\n");
	return 0;
});

EXO_TEARDOWN({
	printf("[teardown ran anyway]\n");
	return 1;
});

EXO_TEST(fixture_never_runs, {
	printf("[this must not be printed]\n");
	return 1;
});

EXO_TEST(fixture_never_runs_either, {
	printf("[this must not be printed]\n");
	return 1;
});
