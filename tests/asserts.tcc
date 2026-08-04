/* The assertions added in 0.6.0, in their passing forms. */

#include <stdlib.h>

EXO_TEST(assert_uint_compares_past_32_bits, {
	/* The case EXO_ASSERT_EQ_INT gets wrong on LLP64, where long is 32-bit:
	 * these differ only above bit 32, so truncating would call them equal. */
	unsigned long long a = 0x100000001ULL;
	unsigned long long b = 0x200000001ULL;

	EXO_ASSERT_EQ_UINT(a, 0x100000001ULL);
	EXO_ASSERT_NE_UINT(a, b);
	return 1;
});

EXO_TEST(assert_ne_int_separates_values, {
	EXO_ASSERT_NE_INT(4, 5);
	return 1;
});

EXO_TEST(assert_ptr_identity, {
	int value = 0;
	int other = 0;

	EXO_ASSERT_EQ_PTR(&value, &value);
	EXO_ASSERT_NE_PTR(&value, &other);
	return 1;
});

/* Two nulls are equal, which EXO_ASSERT_STR_EQ cannot express. */
EXO_TEST(assert_null_against_null, {
	const char* absent = NULL;

	EXO_ASSERT_EQ_PTR(absent, NULL);
	EXO_ASSERT_NULL(absent);
	EXO_ASSERT_NOT_NULL("present");
	return 1;
});

EXO_TEST(assert_memory_equality, {
	const unsigned char a[4] = { 1, 2, 3, 4 };
	const unsigned char b[4] = { 1, 2, 3, 4 };

	EXO_ASSERT_MEM_EQ(a, b, sizeof(a));
	return 1;
});

EXO_TEST(assert_strings_differ, {
	EXO_ASSERT_STR_NE("alpha", "beta");
	EXO_ASSERT_STR_NE(NULL, "beta");
	return 1;
});
