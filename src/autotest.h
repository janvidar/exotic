/*
 * Exotic (EXtatic.Org Test InfrastuCture)
 * Copyright (c) 2007, Jan Vidar Krey
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HAVE_EXOTIC_AUTOTEST_H
#define HAVE_EXOTIC_AUTOTEST_H

#include <string.h> /* EXO_ASSERT_STR_EQ */

/*
 * Tests are plain functions with C language linkage, so that a pointer to one
 * can be passed as an exo_test_t (which is declared inside extern "C" below).
 * Without this, a test defined in a file compiled as C++ has C++ linkage and
 * the conversion is ill-formed.
 */
#ifdef __cplusplus
#  define EXO_LINKAGE extern "C"
#else
#  define EXO_LINKAGE
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*exo_test_t)(void);

enum exo_toggle { cfg_default, cfg_off, cfg_on };

struct exo_test_data;

/*
 * NOTE: the layout of this struct is part of the ABI and is unchanged since
 * 0.4.  Options added in 0.5.0 live in private state inside the library.
 */
struct exotic_handle
{
	enum exo_toggle config_show_summary;
	enum exo_toggle config_show_pass;
	enum exo_toggle config_show_fail;
	unsigned int fail;
	unsigned int pass;
	struct exo_test_data* first;
	struct exo_test_data* current;
};

extern int  exotic_initialize(struct exotic_handle* handle, int argc, char** argv);
extern void exotic_add_test(struct exotic_handle* handle, exo_test_t, const char* name);
extern int  exotic_run(struct exotic_handle* handle);

/* Since 0.5.0 */

/*
 * Register a test with the global registry.  Tests registered this way are
 * adopted by the handle in exotic_initialize().  Registering the same function
 * twice is a no-op, so mixing auto-registration with a generated main() that
 * calls exotic_add_test() is safe.
 */
extern void exotic_register(exo_test_t test, const char* name, const char* file, int line);

/* Record why the running test failed.  Used by the EXO_ASSERT macros. */
extern void exotic_assert_failed(const char* file, int line, const char* expr);
extern void exotic_assert_failed_fmt(const char* file, int line, const char* fmt, ...);

#ifdef __cplusplus
} /* extern "C" */
#endif

/*
 * Automatic test registration.
 *
 * Each EXO_TEST also emits a constructor that registers the test before main()
 * runs, so that no code generation step is needed: compiling the .tcc files and
 * linking against libexotic_main is enough.  Define EXOTIC_NO_AUTOREG to opt
 * out (the generated autotest.c does this, since it registers tests itself).
 */
#if defined(EXOTIC_NO_AUTOREG)

#  define EXO_REGISTER(NAME) /* auto-registration disabled */

#elif defined(__cplusplus)

/* Portable across every C++ compiler, MSVC included. */
struct exotic_registrar
{
	exotic_registrar(exo_test_t test, const char* name, const char* file, int line)
	{
		exotic_register(test, name, file, line);
	}
};

#  define EXO_REGISTER(NAME) \
	static const exotic_registrar exotic_reg_ ## NAME ( \
		exotic_test_ ## NAME, #NAME, __FILE__, __LINE__);

#elif defined(__GNUC__) || defined(__clang__) || defined(__INTEL_COMPILER)

#  define EXO_REGISTER(NAME) \
	static void exotic_reg_ ## NAME (void) __attribute__((constructor)); \
	static void exotic_reg_ ## NAME (void) \
	{ \
		exotic_register(exotic_test_ ## NAME, #NAME, __FILE__, __LINE__); \
	}

#elif defined(_MSC_VER)

#  pragma section(".CRT$XCU", read)
#  define EXO_REGISTER(NAME) \
	static void __cdecl exotic_reg_ ## NAME (void); \
	__declspec(allocate(".CRT$XCU")) void (__cdecl* exotic_regp_ ## NAME)(void) \
		= exotic_reg_ ## NAME; \
	static void __cdecl exotic_reg_ ## NAME (void) \
	{ \
		exotic_register(exotic_test_ ## NAME, #NAME, __FILE__, __LINE__); \
	}

#else

/*
 * Unknown C compiler: fall back to the code generator, which emits an explicit
 * main() with exotic_add_test() calls.  Tests still compile, they just are not
 * self-registering.
 */
#  define EXO_REGISTER(NAME) /* no constructor support detected */

#endif

/*
 * EXO_TEST(name, { ... })
 *
 * Variadic so that top-level commas in the test body (`int a, b;`, or a C++
 * template argument list) do not split into extra macro arguments.
 */
#ifndef EXO_TEST
#define EXO_TEST(NAME, ...) \
	EXO_LINKAGE int exotic_test_ ## NAME (void); \
	EXO_REGISTER(NAME) \
	EXO_LINKAGE int exotic_test_ ## NAME (void) __VA_ARGS__
#endif

/*
 * A test that is still compiled but never run.  Replaces DISABLED_QC_TEST from
 * exotic 0.3.x, which discarded the body entirely and let it rot.
 */
#ifndef EXO_TEST_DISABLED
#define EXO_TEST_DISABLED(NAME, ...) \
	EXO_LINKAGE int exotic_test_ ## NAME (void) __VA_ARGS__
#endif

/*
 * Assertions.  Each records the file, line and failing expression, so that a
 * failure reports what went wrong rather than just the name of the test.
 */
#define EXO_ASSERT(expr) \
	do { \
		if (!(expr)) { \
			exotic_assert_failed(__FILE__, __LINE__, #expr); \
			return 0; \
		} \
	} while (0)

#define EXO_ASSERT_EQ_INT(a, b) \
	do { \
		long exo_lhs_ = (long) (a); \
		long exo_rhs_ = (long) (b); \
		if (exo_lhs_ != exo_rhs_) { \
			exotic_assert_failed_fmt(__FILE__, __LINE__, \
				"%s == %s (%ld != %ld)", #a, #b, exo_lhs_, exo_rhs_); \
			return 0; \
		} \
	} while (0)

#define EXO_ASSERT_STR_EQ(a, b) \
	do { \
		const char* exo_lhs_ = (a); \
		const char* exo_rhs_ = (b); \
		if (!exo_lhs_ || !exo_rhs_ || strcmp(exo_lhs_, exo_rhs_) != 0) { \
			exotic_assert_failed_fmt(__FILE__, __LINE__, \
				"%s == %s (\"%s\" != \"%s\")", #a, #b, \
				exo_lhs_ ? exo_lhs_ : "(null)", \
				exo_rhs_ ? exo_rhs_ : "(null)"); \
			return 0; \
		} \
	} while (0)

#define EXO_FAIL(msg) \
	do { \
		exotic_assert_failed(__FILE__, __LINE__, (msg)); \
		return 0; \
	} while (0)

#endif /* HAVE_EXOTIC_AUTOTEST_H */
