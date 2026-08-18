#
# exotic_add_tests() - build and register a test binary from .tcc files.
#
# Copyright (c) 2007, Jan Vidar Krey <janvidar@extatic.org>
# SPDX-License-Identifier: MIT
#
#   exotic_add_tests(<target>
#       SOURCES              <file.tcc>...
#       [LIBRARIES           <lib>...]
#       [INCLUDE_DIRECTORIES <dir>...]
#       [COMPILE_OPTIONS     <opt>...]
#       [LANGUAGE            C|CXX]        # default C
#       [MODE                AUTO|GENERATE|STANDALONE]  # default AUTO
#       [DISCOVER]                         # one CTest entry per EXO_TEST
#       [NO_CTEST]                         # build only, register nothing
#       [PREFIX              <string>]     # prepended to registered test names
#       [WORKING_DIRECTORY   <dir>]
#       [ARGS                <arg>...]     # extra arguments for the test binary
#       [TIMEOUT             <seconds>]    # CTest TIMEOUT property
#       [RUN_SERIAL]                       # never run alongside another test
#       [RESOURCE_LOCK       <name>...]    # mutual exclusion between tests
#       [LABELS              <label>...]   # for ctest -L
#       [ENVIRONMENT         <VAR=value>...])
#
# TIMEOUT, RUN_SERIAL, RESOURCE_LOCK, LABELS and ENVIRONMENT are set on every
# test this call registers, whether that is one entry or one per EXO_TEST.
#
# RUN_SERIAL and RESOURCE_LOCK matter as soon as anyone runs `ctest -j`, which
# runs registered tests concurrently: two tests that bind the same port or write
# the same file will collide.  RESOURCE_LOCK is the lighter of the two, since it
# only serialises tests sharing a named resource.
#
# MODE AUTO compiles the .tcc files directly and links against Exotic::main,
# relying on the constructors emitted by EXO_TEST.  No Perl and no code
# generation are involved, which is what makes cross-compiling and MSVC work.
#
# MODE GENERATE runs the exotic generator to produce a main() (needs Perl).
# MODE STANDALONE does the same but inlines the runtime, linking no library.
#

if(NOT DEFINED EXOTIC_DISCOVER_SCRIPT)
	set(EXOTIC_DISCOVER_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/ExoticDiscoverTests.cmake")
endif()

function(_exotic_language_flags language out_var)
	# .tcc is a C++ *header* extension as far as GCC and Clang are concerned,
	# so the language of every source has to be stated explicitly.
	if(MSVC)
		if(language STREQUAL "CXX")
			set(${out_var} "/TP" PARENT_SCOPE)
		else()
			set(${out_var} "/TC" PARENT_SCOPE)
		endif()
	else()
		if(language STREQUAL "CXX")
			set(${out_var} "-x;c++" PARENT_SCOPE)
		else()
			set(${out_var} "-x;c" PARENT_SCOPE)
		endif()
	endif()
endfunction()

function(_exotic_force_include out_var)
	# Existing .tcc files do not include the exotic header themselves, since
	# the generator used to include it for them.  Keep that working.
	if(MSVC)
		set(${out_var} "/FIexotic/exotic.h" PARENT_SCOPE)
	else()
		set(${out_var} "-include;exotic/exotic.h" PARENT_SCOPE)
	endif()
endfunction()

function(exotic_add_tests target)
	set(options DISCOVER NO_CTEST RUN_SERIAL)
	set(one_value MODE LANGUAGE PREFIX WORKING_DIRECTORY TIMEOUT)
	set(multi_value SOURCES LIBRARIES INCLUDE_DIRECTORIES COMPILE_OPTIONS ARGS
		RESOURCE_LOCK LABELS ENVIRONMENT)
	cmake_parse_arguments(EXO "${options}" "${one_value}" "${multi_value}" ${ARGN})

	if(EXO_UNPARSED_ARGUMENTS)
		message(FATAL_ERROR
			"exotic_add_tests(${target}): unknown arguments: ${EXO_UNPARSED_ARGUMENTS}")
	endif()

	if(NOT EXO_SOURCES)
		message(FATAL_ERROR "exotic_add_tests(${target}): SOURCES is required")
	endif()

	if(NOT EXO_MODE)
		set(EXO_MODE AUTO)
	endif()
	if(NOT EXO_MODE MATCHES "^(AUTO|GENERATE|STANDALONE)$")
		message(FATAL_ERROR "exotic_add_tests(${target}): unknown MODE '${EXO_MODE}'")
	endif()

	if(NOT EXO_LANGUAGE)
		set(EXO_LANGUAGE C)
	endif()
	if(NOT EXO_LANGUAGE MATCHES "^(C|CXX)$")
		message(FATAL_ERROR "exotic_add_tests(${target}): LANGUAGE must be C or CXX")
	endif()

	get_property(enabled GLOBAL PROPERTY ENABLED_LANGUAGES)
	if(NOT EXO_LANGUAGE IN_LIST enabled)
		message(FATAL_ERROR
			"exotic_add_tests(${target}): LANGUAGE ${EXO_LANGUAGE} is requested but not "
			"enabled in this project - add it to project(... LANGUAGES ...) or call "
			"enable_language(${EXO_LANGUAGE})")
	endif()

	if(NOT EXO_WORKING_DIRECTORY)
		set(EXO_WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
	endif()

	# The generator writes the source paths into #include directives, so give it
	# absolute paths and the result works no matter where it is compiled from.
	set(absolute_sources "")
	foreach(source IN LISTS EXO_SOURCES)
		get_filename_component(absolute "${source}" ABSOLUTE)
		if(NOT EXISTS "${absolute}")
			message(FATAL_ERROR "exotic_add_tests(${target}): no such source: ${source}")
		endif()
		list(APPEND absolute_sources "${absolute}")
	endforeach()

	if(EXO_MODE STREQUAL "AUTO")
		add_executable(${target} ${absolute_sources})

		_exotic_language_flags(${EXO_LANGUAGE} language_flags)
		_exotic_force_include(force_include)

		set_source_files_properties(${absolute_sources}
			TARGET_DIRECTORY ${target}
			PROPERTIES
				LANGUAGE ${EXO_LANGUAGE}
				COMPILE_OPTIONS "${language_flags};${force_include}")

		target_link_libraries(${target} PRIVATE Exotic::main Exotic::exotic)
	else()
		find_package(Perl REQUIRED)

		if(NOT EXOTIC_GENERATOR)
			message(FATAL_ERROR
				"exotic_add_tests(${target}): MODE ${EXO_MODE} needs the exotic "
				"generator, but EXOTIC_GENERATOR is not set")
		endif()

		if(EXO_LANGUAGE STREQUAL "CXX")
			set(generated "${CMAKE_CURRENT_BINARY_DIR}/${target}_autotest.cpp")
		else()
			set(generated "${CMAKE_CURRENT_BINARY_DIR}/${target}_autotest.c")
		endif()

		set(generator_args "")
		if(EXO_MODE STREQUAL "STANDALONE")
			list(APPEND generator_args --standalone)
		endif()

		add_custom_command(
			OUTPUT "${generated}"
			COMMAND "${PERL_EXECUTABLE}" "${EXOTIC_GENERATOR}"
				${generator_args} -o "${generated}" ${absolute_sources}
			DEPENDS ${absolute_sources} "${EXOTIC_GENERATOR}"
			COMMENT "Generating test driver for ${target}"
			VERBATIM)

		add_executable(${target} "${generated}")
		set_source_files_properties("${generated}"
			TARGET_DIRECTORY ${target}
			PROPERTIES LANGUAGE ${EXO_LANGUAGE})

		if(NOT EXO_MODE STREQUAL "STANDALONE")
			target_link_libraries(${target} PRIVATE Exotic::exotic)
		endif()
	endif()

	if(EXO_LIBRARIES)
		target_link_libraries(${target} PRIVATE ${EXO_LIBRARIES})
	endif()
	if(EXO_INCLUDE_DIRECTORIES)
		target_include_directories(${target} PRIVATE ${EXO_INCLUDE_DIRECTORIES})
	endif()
	if(EXO_COMPILE_OPTIONS)
		target_compile_options(${target} PRIVATE ${EXO_COMPILE_OPTIONS})
	endif()

	if(EXO_NO_CTEST)
		return()
	endif()

	if(EXO_DISCOVER AND CMAKE_CROSSCOMPILING)
		message(STATUS
			"exotic: cross-compiling, cannot enumerate the tests in ${target}; "
			"registering it as a single CTest entry instead")
		set(EXO_DISCOVER OFF)
	endif()

	if(EXO_DISCOVER)
		set(ctest_include "${CMAKE_CURRENT_BINARY_DIR}/${target}_tests.cmake")

		# Must exist at configure time: ctest reads it before the first build.
		#
		# Created only when it is not already there, and that matters more than it
		# looks. The list is written by the POST_BUILD step below, which runs only
		# when the target is relinked - so truncating here on every configure means
		# that any reconfigure relinking nothing leaves every one of these files
		# empty. ctest then finds no cases in this directory, runs whatever else is
		# registered, and reports success: a suite of a thousand tests silently
		# becomes a suite of none, which is the one failure a test runner must not
		# have. A list left over from the previous build is stale at worst, and a
		# stale entry names a binary that is gone and fails where it can be seen.
		if(NOT EXISTS "${ctest_include}")
			file(WRITE "${ctest_include}" "")
		endif()

		add_custom_command(TARGET ${target} POST_BUILD
			COMMAND "${CMAKE_COMMAND}"
				-D "EXOTIC_TEST_EXECUTABLE=$<TARGET_FILE:${target}>"
				-D "EXOTIC_TEST_TARGET=${target}"
				-D "EXOTIC_CTEST_FILE=${ctest_include}"
				-D "EXOTIC_TEST_PREFIX=${EXO_PREFIX}"
				-D "EXOTIC_WORKING_DIRECTORY=${EXO_WORKING_DIRECTORY}"
				-D "EXOTIC_EXTRA_ARGS=${EXO_ARGS}"
				-D "EXOTIC_TEST_TIMEOUT=${EXO_TIMEOUT}"
				-D "EXOTIC_TEST_RUN_SERIAL=${EXO_RUN_SERIAL}"
				-D "EXOTIC_TEST_RESOURCE_LOCK=${EXO_RESOURCE_LOCK}"
				-D "EXOTIC_TEST_LABELS=${EXO_LABELS}"
				-D "EXOTIC_TEST_ENVIRONMENT=${EXO_ENVIRONMENT}"
				-P "${EXOTIC_DISCOVER_SCRIPT}"
			COMMENT "Discovering tests in ${target}"
			VERBATIM)

		set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${ctest_include}")
	else()
		add_test(NAME ${EXO_PREFIX}${target}
			COMMAND ${target} ${EXO_ARGS}
			WORKING_DIRECTORY "${EXO_WORKING_DIRECTORY}")

		# exotic exits 77 when everything that ran was skipped, so that ctest
		# shows "Skipped" rather than a pass.  Unreachable unless a test calls
		# EXO_SKIP, so this changes nothing for a suite that does not.
		set_tests_properties(${EXO_PREFIX}${target}
			PROPERTIES SKIP_RETURN_CODE 77)

		if(EXO_TIMEOUT)
			set_tests_properties(${EXO_PREFIX}${target}
				PROPERTIES TIMEOUT ${EXO_TIMEOUT})
		endif()
		if(EXO_RUN_SERIAL)
			set_tests_properties(${EXO_PREFIX}${target}
				PROPERTIES RUN_SERIAL TRUE)
		endif()
		if(EXO_RESOURCE_LOCK)
			set_tests_properties(${EXO_PREFIX}${target}
				PROPERTIES RESOURCE_LOCK "${EXO_RESOURCE_LOCK}")
		endif()
		if(EXO_LABELS)
			set_tests_properties(${EXO_PREFIX}${target}
				PROPERTIES LABELS "${EXO_LABELS}")
		endif()
		if(EXO_ENVIRONMENT)
			set_tests_properties(${EXO_PREFIX}${target}
				PROPERTIES ENVIRONMENT "${EXO_ENVIRONMENT}")
		endif()
	endif()
endfunction()
