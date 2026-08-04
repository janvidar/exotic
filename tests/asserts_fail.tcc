/* The same assertions failing, so that what they report can be checked.  Built
 * but never registered as a passing test. */

#include <stdlib.h>

EXO_TEST(assert_uint_reports_both_values, {
	EXO_ASSERT_EQ_UINT(0x100000001ULL, 0x200000001ULL);
	return 1;
});

EXO_TEST(assert_ne_uint_reports_the_shared_value, {
	EXO_ASSERT_NE_UINT(7, 7);
	return 1;
});

EXO_TEST(assert_not_null_reports_the_null, {
	const char* absent = NULL;

	EXO_ASSERT_NOT_NULL(absent);
	return 1;
});

EXO_TEST(assert_null_reports_the_pointer, {
	static int present;

	EXO_ASSERT_NULL(&present);
	return 1;
});

EXO_TEST(assert_mem_reports_the_first_difference, {
	const unsigned char a[4] = { 1, 2, 3, 4 };
	const unsigned char b[4] = { 1, 2, 9, 4 };

	EXO_ASSERT_MEM_EQ(a, b, sizeof(a));
	return 1;
});

EXO_TEST(assert_mem_reports_a_null_buffer, {
	const unsigned char a[4] = { 1, 2, 3, 4 };

	EXO_ASSERT_MEM_EQ(a, NULL, sizeof(a));
	return 1;
});

EXO_TEST(assert_str_ne_reports_equal_strings, {
	EXO_ASSERT_STR_NE("same", "same");
	return 1;
});
