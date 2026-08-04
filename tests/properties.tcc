/* Checks that exotic_add_tests(... ENVIRONMENT) actually reaches the running
 * test.  The other properties are structural and are checked by inspecting the
 * generated CTest file; this one can be asserted from inside. */

#include <stdlib.h>

EXO_TEST(properties_environment_arrives, {
	const char* probe = getenv("EXO_ENV_PROBE");

	EXO_ASSERT_NOT_NULL(probe);
	EXO_ASSERT_STR_EQ(probe, "yes");
	return 1;
});
