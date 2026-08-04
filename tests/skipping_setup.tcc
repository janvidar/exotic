/* A setup that skips skips every test in its file, rather than failing them.
 * This falls out of the two features composing: the setup records a skip the
 * same way a test does. */

#include <stdio.h>

EXO_SETUP({
	EXO_SKIP("the fixture cannot be built on this host");
});

EXO_TEARDOWN({
	printf("[teardown after a skipped setup]\n");
	return 1;
});

EXO_TEST(skip_setup_first, {
	printf("[this must not be printed]\n");
	return 1;
});

EXO_TEST(skip_setup_second, {
	printf("[this must not be printed]\n");
	return 1;
});
