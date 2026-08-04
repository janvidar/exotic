/*
 * Must NOT compile: the format attribute on exotic_assert_failed_fmt() has to
 * catch a mismatched argument.  run_tests.sh compiles this expecting failure.
 */

#include <exotic/exotic.h>

void exotic_badformat_probe(void);

void exotic_badformat_probe(void)
{
	exotic_assert_failed_fmt("f", 1, "%d", "not an int");
}
