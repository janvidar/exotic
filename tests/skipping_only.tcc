/* Every test skips, so the whole run is a skip: exit status 77, which is what
 * CTest's SKIP_RETURN_CODE is set to. */

EXO_TEST(skip_only_first, {
	EXO_SKIP("nothing to run here");
});

EXO_TEST(skip_only_second, {
	EXO_SKIP("nothing here either");
});
