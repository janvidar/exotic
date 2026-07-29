/* Paired with duplicate_b.tcc: the same test name in two files used to produce
 * a raw C redefinition error instead of a diagnostic from exotic. */

EXO_TEST(a_duplicated_name, {
	return 1;
});
