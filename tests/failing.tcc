/* Failure reporting.  Built into its own binary, since it is meant to fail. */

EXO_TEST(failing_returns_false, {
	return 0;
});

EXO_TEST(failing_assertion, {
	int n = 41;
	EXO_ASSERT(n == 42);
	return 1;
});

EXO_TEST(failing_assert_eq_int, {
	EXO_ASSERT_EQ_INT(2 + 2, 5);
	return 1;
});

EXO_TEST(passing_among_failures, {
	EXO_ASSERT_STR_EQ("abc", "abc");
	EXO_ASSERT_EQ_INT(2 + 2, 4);
	return 1;
});
