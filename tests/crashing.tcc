/* A test that takes the process down.  Without --fork the run cannot continue,
 * but the crash handler still has to name the test on stderr. */

#include <stdlib.h>

EXO_TEST(test_that_crashes, {
	abort();
	return 1;
});

EXO_TEST(test_after_the_crash, {
	return 1;
});
