/* Regression: a file with exactly one test used to register nothing at all,
 * because the generator tested `$#tests > 0` (the last index) instead of the
 * count.  The binary built fine and exited 0 without running anything. */

EXO_TEST(single_test_is_registered, {
	return 1;
});
