#
# exotic's own tests, which double as a check that the CMake integration works.
# SPDX-License-Identifier: MIT
#

enable_language(CXX)

# The default path: .tcc files compiled directly, tests register themselves,
# and every EXO_TEST becomes its own CTest entry.
exotic_add_tests(exotic_auto_tests
	SOURCES
		one_test.tcc
		commas.tcc
		comments.tcc
	DISCOVER)

# The same sources through the code generator.
exotic_add_tests(exotic_generated_tests
	SOURCES
		one_test.tcc
		commas.tcc
		comments.tcc
	MODE GENERATE
	PREFIX generated.
	DISCOVER)

# Standalone: no library at all.
exotic_add_tests(exotic_standalone_tests
	SOURCES commas.tcc
	MODE STANDALONE
	PREFIX standalone.)

exotic_add_tests(exotic_cpp_tests
	SOURCES cpp_tests.tcc
	LANGUAGE CXX
	DISCOVER)

exotic_add_tests(exotic_assert_tests
	SOURCES asserts.tcc
	DISCOVER)

# The same assertions as C++, where long long and %llu come from C++11.
exotic_add_tests(exotic_assert_cpp_tests
	SOURCES asserts.tcc
	LANGUAGE CXX
	PREFIX cpp.
	DISCOVER)

exotic_add_tests(exotic_assert_fail_tests
	SOURCES asserts_fail.tcc
	NO_CTEST)

# Deliberately order-dependent: passes in source order and fails in the other,
# so it is driven from run_tests.sh with fixed seeds rather than registered.
exotic_add_tests(exotic_coupled_tests
	SOURCES coupled.tcc
	NO_CTEST)

exotic_add_tests(exotic_coupled_poison_tests
	SOURCES coupled_poison.tcc
	NO_CTEST)

# The CTest properties, on both registration paths.  The test itself asserts on
# ENVIRONMENT, so a property that never arrives fails the run rather than
# silently doing nothing.
exotic_add_tests(exotic_property_tests
	SOURCES properties.tcc
	DISCOVER
	LABELS exotic_props exotic_slow
	TIMEOUT 120
	RESOURCE_LOCK exotic_fake_resource
	ENVIRONMENT "EXO_ENV_PROBE=yes")

exotic_add_tests(exotic_property_bulk_tests
	SOURCES properties.tcc
	PREFIX props.
	RUN_SERIAL
	LABELS exotic_props
	TIMEOUT 120
	ENVIRONMENT "EXO_ENV_PROBE=yes")

# TIMEOUT, RUN_SERIAL and RESOURCE_LOCK cannot be seen from inside a test, and
# the discovery script assembles them as text, so read the result back.
add_test(NAME discovered_tests_carry_their_properties
	COMMAND "${CMAKE_COMMAND}"
		-D "EXOTIC_CTEST_FILE=${CMAKE_CURRENT_BINARY_DIR}/exotic_property_tests_tests.cmake"
		-P "${CMAKE_CURRENT_SOURCE_DIR}/check_discovered_properties.cmake")

# Per-file setup and teardown.  These need MODE AUTO, which compiles each .tcc
# as its own translation unit; the generator modes reject them.
exotic_add_tests(exotic_fixture_tests
	SOURCES
		fixture.tcc
		fixture_other.tcc
	DISCOVER)

# A skip has to reach CTest as "Skipped" rather than as a pass, through the
# SKIP_RETURN_CODE property exotic_add_tests() sets.  Both registration paths
# set it, so both are exercised.
exotic_add_tests(exotic_skipping_discovered
	SOURCES skipping_only.tcc
	PREFIX skipped.
	DISCOVER)

exotic_add_tests(exotic_skipping_bulk
	SOURCES skipping_only.tcc)

# Deliberately failing, so it is built but not registered as a passing test.
exotic_add_tests(exotic_failing_tests
	SOURCES failing.tcc
	NO_CTEST)

exotic_add_tests(exotic_fixture_fail_tests
	SOURCES fixture_fail.tcc
	NO_CTEST)

# A setup that fails must fail the tests in its file rather than run them.
add_test(NAME expected_setup_failure COMMAND exotic_fixture_fail_tests)
set_tests_properties(expected_setup_failure PROPERTIES WILL_FAIL TRUE)

# The failing binary must report exactly the tests that fail.
add_test(NAME expected_failures
	COMMAND exotic_failing_tests failing_returns_false failing_assertion)
set_tests_properties(expected_failures PROPERTIES WILL_FAIL TRUE)

add_test(NAME expected_pass_among_failures
	COMMAND exotic_failing_tests passing_among_failures)

# The shell suite covers the parts CTest cannot: generator diagnostics, exit
# codes, crash handling and output formats.  It drives the Makefile build in the
# source tree, so it only makes sense when exotic is the project being built.
find_program(EXOTIC_SH_EXECUTABLE sh)
if(EXOTIC_SH_EXECUTABLE AND exotic_IS_TOP_LEVEL)
	add_test(NAME exotic_self_test
		COMMAND "${EXOTIC_SH_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/run_tests.sh"
		WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endif()
