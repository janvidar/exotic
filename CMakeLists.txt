#
# exotic - extatic.org test infrastructure
# Copyright (c) 2007, Jan Vidar Krey <janvidar@extatic.org>
# SPDX-License-Identifier: MIT
#
cmake_minimum_required(VERSION 3.16)

project(exotic
	VERSION 0.6.0
	DESCRIPTION "Extatic.org Test Infrastructure - minimal C/C++ unit testing"
	HOMEPAGE_URL "https://www.extatic.org/exotic/"
	LANGUAGES C)

# PROJECT_IS_TOP_LEVEL is CMake 3.21+
if(NOT DEFINED exotic_IS_TOP_LEVEL)
	if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
		set(exotic_IS_TOP_LEVEL ON)
	else()
		set(exotic_IS_TOP_LEVEL OFF)
	endif()
endif()

option(EXOTIC_INSTALL     "Generate install rules for exotic" ${exotic_IS_TOP_LEVEL})
option(EXOTIC_BUILD_TESTS "Build exotic's own regression tests" ${exotic_IS_TOP_LEVEL})

set(EXOTIC_SOVERSION 1)

include(GNUInstallDirs)

# ---------------------------------------------------------------------------
# The runtime library
# ---------------------------------------------------------------------------

# Consumers include <exotic/exotic.h>, so mirror the header under that name.
configure_file(src/autotest.h "${PROJECT_BINARY_DIR}/include/exotic/exotic.h" COPYONLY)

add_library(exotic src/autotest.c)
add_library(Exotic::exotic ALIAS exotic)

target_compile_definitions(exotic PRIVATE VERSION="${PROJECT_VERSION}")
target_include_directories(exotic
	PUBLIC
		$<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include>
		$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
	PRIVATE
		${PROJECT_SOURCE_DIR}/src)

set_target_properties(exotic PROPERTIES
	VERSION ${PROJECT_VERSION}
	SOVERSION ${EXOTIC_SOVERSION}
	POSITION_INDEPENDENT_CODE ON
	C_VISIBILITY_PRESET default
	EXPORT_NAME exotic)

# main() lives in its own archive, so that linking against it supplies an entry
# point only when the test binary does not already have one.
add_library(exotic_main STATIC src/exotic_main.c)
add_library(Exotic::main ALIAS exotic_main)

target_link_libraries(exotic_main PUBLIC exotic)
target_include_directories(exotic_main PRIVATE ${PROJECT_SOURCE_DIR}/src)
set_target_properties(exotic_main PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	EXPORT_NAME main)

# ---------------------------------------------------------------------------
# The generator
#
# Only needed for MODE GENERATE / MODE STANDALONE; the default AUTO mode never
# invokes it, so Perl is not a hard requirement.
# ---------------------------------------------------------------------------

file(READ src/autotest.h EXOTIC_AUTOTEST_H)
file(READ src/autotest.c EXOTIC_AUTOTEST_C)
set(EXOTIC_VERSION "${PROJECT_VERSION}")

configure_file(src/skel_exotic.in "${PROJECT_BINARY_DIR}/exotic" @ONLY)

# Available to add_subdirectory()/FetchContent consumers; the installed package
# sets the same variables from ExoticConfig.cmake.
set(EXOTIC_GENERATOR "${PROJECT_BINARY_DIR}/exotic"
	CACHE INTERNAL "Path to the exotic generator script")
set(EXOTIC_DISCOVER_SCRIPT "${PROJECT_SOURCE_DIR}/cmake/ExoticDiscoverTests.cmake"
	CACHE INTERNAL "Path to the exotic CTest discovery script")

include(cmake/ExoticHelpers.cmake)

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------

if(EXOTIC_BUILD_TESTS)
	include(CTest)
	add_subdirectory(tests)
endif()

# ---------------------------------------------------------------------------
# Install
# ---------------------------------------------------------------------------

if(EXOTIC_INSTALL)
	include(CMakePackageConfigHelpers)

	set(EXOTIC_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/Exotic")

	install(TARGETS exotic exotic_main
		EXPORT ExoticTargets
		RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
		LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
		ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})

	install(FILES src/autotest.h
		DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/exotic
		RENAME exotic.h)

	install(PROGRAMS "${PROJECT_BINARY_DIR}/exotic"
		DESTINATION ${CMAKE_INSTALL_BINDIR})

	install(EXPORT ExoticTargets
		FILE ExoticTargets.cmake
		NAMESPACE Exotic::
		DESTINATION ${EXOTIC_CMAKEDIR})

	install(FILES
			cmake/ExoticHelpers.cmake
			cmake/ExoticDiscoverTests.cmake
		DESTINATION ${EXOTIC_CMAKEDIR})

	configure_package_config_file(
		cmake/ExoticConfig.cmake.in
		"${PROJECT_BINARY_DIR}/ExoticConfig.cmake"
		INSTALL_DESTINATION ${EXOTIC_CMAKEDIR}
		PATH_VARS CMAKE_INSTALL_BINDIR)

	write_basic_package_version_file(
		"${PROJECT_BINARY_DIR}/ExoticConfigVersion.cmake"
		VERSION ${PROJECT_VERSION}
		COMPATIBILITY SameMinorVersion)

	install(FILES
			"${PROJECT_BINARY_DIR}/ExoticConfig.cmake"
			"${PROJECT_BINARY_DIR}/ExoticConfigVersion.cmake"
		DESTINATION ${EXOTIC_CMAKEDIR})

	# exotic.pc.in is shared with the Makefile, hence the plain names.
	set(PREFIX "${CMAKE_INSTALL_PREFIX}")
	set(VERSION "${PROJECT_VERSION}")
	configure_file(exotic.pc.in "${PROJECT_BINARY_DIR}/exotic.pc" @ONLY)
	install(FILES "${PROJECT_BINARY_DIR}/exotic.pc"
		DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
endif()
