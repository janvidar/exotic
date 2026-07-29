/* Compiled as C++.  Pins two things: template argument lists containing commas,
 * and that a test function can be passed as an exo_test_t (which requires the
 * test to have C language linkage). */

#include <map>
#include <string>
#include <vector>

EXO_TEST(cpp_template_commas, {
	std::map<int, std::string> lookup;
	lookup[1] = "one";
	return lookup.size() == 1 && lookup[1] == "one";
});

EXO_TEST(cpp_vector, {
	std::vector<int> values;
	values.push_back(1), values.push_back(2);
	return values.size() == 2;
});

EXO_TEST(cpp_assertions, {
	std::string text = "exotic";
	EXO_ASSERT(text.size() == 6);
	EXO_ASSERT_STR_EQ(text.c_str(), "exotic");
	return 1;
});
