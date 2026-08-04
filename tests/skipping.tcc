/* A skip is neither a pass nor a failure, and on its own never a reason for a
 * non-zero exit status. */

EXO_TEST(skip_when_the_machine_cannot, {
	EXO_SKIP("no multicast route on this host");
});

EXO_TEST(skip_does_not_stop_the_run, {
	return 1;
});

/* Returning zero without recording a skip must still fail, exactly as before. */
EXO_TEST(skip_is_not_implied_by_returning_zero, {
	return 0;
});
