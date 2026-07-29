/* Regression: top-level commas in the test body used to split into extra
 * macro arguments, because EXO_TEST took a fixed (NAME, block) pair. */

EXO_TEST(comma_in_declaration, {
	int a = 1, b = 2;
	return a + b == 3;
});

EXO_TEST(comma_in_initialiser, {
	int values[] = { 1, 2, 3 };
	return values[1] == 2;
});

EXO_TEST(comma_operator, {
	int n = 0;
	n = (n++, n + 1);
	return n == 2;
});
