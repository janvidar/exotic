/* Regression: the generator used to drop any line containing "/" "*", including
 * the code in front of it, and treated "/" "*" inside a string literal as the
 * start of a comment - swallowing every test until the next "*" "/".
 *
 * Note the apostrophe in "doesn't": it must not start a character literal. */

EXO_TEST(comment_after_test, { return 1; }); /* trailing comment */

/* A block comment
   spanning several lines */
EXO_TEST(comment_before_test, { return 1; });

EXO_TEST(comment_inside_test, { /* inline */ return 1; });

EXO_TEST(slash_star_in_string, {
	const char* text = "/* this is not a comment */";
	return text[0] == '/';
});

/* EXO_TEST(block_commented_out, { return 0; }); */

/*
EXO_TEST(multiline_commented_out, { return 0; });
*/

/* EXO_TEST_DISABLED still compiles its body, but is never registered. */
EXO_TEST_DISABLED(disabled_test, {
	int unused = 1;
	return unused == 0;
});
