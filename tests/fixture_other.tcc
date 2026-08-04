/* A second file with its own fixture, paired with fixture.tcc.  Each file's
 * hooks must be keyed to that file and must not run for the other's tests.
 * The names interleave with fixture.tcc's under --sort=name, which is what
 * pins the "once per file, whatever the order" rule. */

#include <stdio.h>

static int other_ready;

EXO_SETUP({
	printf("[other setup]\n");
	other_ready = 1;
	return 1;
});

EXO_TEARDOWN({
	printf("[other teardown]\n");
	other_ready = 0;
	return 1;
});

EXO_TEST(fixture_middle_of_the_other_file, {
	return other_ready;
});

EXO_TEST(fixture_zzz_last_of_the_other_file, {
	return other_ready;
});
