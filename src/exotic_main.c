/*
 * Exotic - default entry point for self-registering tests.
 * Copyright (c) 2007, Jan Vidar Krey
 *
 * SPDX-License-Identifier: MIT
 *
 * This is shipped as its own static archive (libexotic_main.a), so that linking
 * against it pulls in a main() only when the test binary does not supply one.
 * Tests register themselves through the constructors emitted by EXO_TEST, so no
 * generated code is required:
 *
 *     cc -o mytests test_*.tcc -lexotic_main -lexotic
 */

#include "autotest.h"

int main(int argc, char** argv)
{
	struct exotic_handle handle;

	if (exotic_initialize(&handle, argc, argv) == -1)
		return 2;

	return exotic_run(&handle);
}
