#
# Checks that exotic_add_tests(... DISCOVER) wrote the CTest properties it was
# given.  TIMEOUT, RUN_SERIAL and RESOURCE_LOCK cannot be observed from inside a
# test, and the discovery script builds this file as text, so it is worth
# reading back rather than trusting.
#
# SPDX-License-Identifier: MIT
#

if(NOT EXOTIC_CTEST_FILE)
	message(FATAL_ERROR "EXOTIC_CTEST_FILE is required")
endif()

if(NOT EXISTS "${EXOTIC_CTEST_FILE}")
	message(FATAL_ERROR "no such file: ${EXOTIC_CTEST_FILE}")
endif()

file(READ "${EXOTIC_CTEST_FILE}" content)

if(content STREQUAL "")
	message(FATAL_ERROR
		"${EXOTIC_CTEST_FILE} is empty: discovery did not run")
endif()

set(expected
	"SKIP_RETURN_CODE 77"
	"TIMEOUT 120"
	"RESOURCE_LOCK \"exotic_fake_resource\""
	"LABELS \"exotic_props;exotic_slow\""
	"ENVIRONMENT \"EXO_ENV_PROBE=yes\"")

foreach(want IN LISTS expected)
	string(FIND "${content}" "${want}" at)
	if(at EQUAL -1)
		message(FATAL_ERROR
			"${EXOTIC_CTEST_FILE} does not set: ${want}\n--- file ---\n${content}")
	endif()
endforeach()

message(STATUS "discovered tests carry every requested property")
