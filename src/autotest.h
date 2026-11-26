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

/*
 * Tells the compiler to check the arguments the way it checks printf's, which
 * covers exotic's own assertion macros as well as anything a consumer writes.
 */
#if defined(__GNUC__) || defined(__clang__)
#  define EXO_PRINTF_LIKE(fmt_arg, first_arg) \
	__attribute__((format(printf, fmt_arg, first_arg)))
#else
#  define EXO_PRINTF_LIKE(fmt_arg, first_arg)
#endif

/* Record why the running test failed.  Used by the EXO_ASSERT macros. */
extern void exotic_assert_failed(const char* file, int line, const char* expr);
extern void exotic_assert_failed_fmt(const char* file, int line, const char* fmt, ...)
	EXO_PRINTF_LIKE(3, 4);

/* Since 0.6.0 */

/*
 * Per-file setup and teardown, registered by the EXO_SETUP and EXO_TEARDOWN
 * constructors and keyed by the __FILE__ they were written in.
 *
 * Setup runs once, immediately before the first test from its file that is
 * actually going to run, so a file whose tests are all filtered out costs
 * nothing.  Teardown runs once, after the last one.  A setup returning zero
 * fails every test in its file without running them, and the teardown still
 * runs, so that a partially built fixture is released.  A teardown's return
 * value is ignored.
 *
 * The registration function is taken by pointer in the C++ registrar below, so
 * the typedef has to live in here to carry C language linkage.
 */
typedef void (*exotic_hook_reg_t)(exo_test_t fn, const char* file);

extern void exotic_register_setup(exo_test_t fn, const char* file);
extern void exotic_register_teardown(exo_test_t fn, const char* file);

/*
 * Record that the running test could not run here, and why.
 *
 * Every non-zero return already passes and zero already fails, so there is no
 * spare return value for a third outcome; a skip is recorded out of band, the
 * same way an assertion failure is.  A test that returns zero without calling
 * this fails exactly as it did before.
 *
 * A setup may skip too, which skips every test in its file rather than failing
 * them.
 */
extern void exotic_skip(const char* file, int line, const char* reason);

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
	__declspec(allocate(".CRT$XCU")) static void (__cdecl* exotic_regp_ ## NAME)(void) \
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
 * Setup and teardown registration.
 *
 * Deliberately not gated on EXOTIC_NO_AUTOREG.  That macro exists so that the
 * generated main() does not register the tests it already lists explicitly, but
 * a hook is static and so can never be named from generated code -- leaving
 * these constructors live is what lets MODE GENERATE and MODE STANDALONE run
 * hooks without any change to the generator.
 *
 * The hook itself is static, so that one per translation unit collides with
 * nothing, and a second one in the same file is a plain redefinition error.
 * It still needs C language linkage for the conversion to exo_test_t, and
 * `extern "C" static` is ill-formed, hence the block form below.
 */
#if defined(EXOTIC_NO_AUTOREG)

/*
 * The code generator concatenates every input into a single translation unit
 * and writes a main() that names each test explicitly.  It can do neither for a
 * hook: two files would collide on the static name, and generated code cannot
 * name a static function to call it.  Failing here is deliberate -- the
 * alternative is a fixture that is quietly never built.  Use MODE AUTO.
 */
#  define EXO_HOOK_LINKAGE_BEGIN
#  define EXO_HOOK_LINKAGE_END
#  define EXO_REGISTER_HOOK(KIND) \
	typedef int exotic_ ## KIND ## _needs_mode_auto_not_the_generator[-1];

#elif defined(__cplusplus)

#  define EXO_HOOK_LINKAGE_BEGIN extern "C" {
#  define EXO_HOOK_LINKAGE_END   }

struct exotic_hook_registrar
{
	exotic_hook_registrar(exotic_hook_reg_t reg, exo_test_t fn, const char* file)
	{
		reg(fn, file);
	}
};

#  define EXO_REGISTER_HOOK(KIND) \
	static const exotic_hook_registrar exotic_hook_reg_ ## KIND ( \
		exotic_register_ ## KIND, exotic_hook_ ## KIND, __FILE__);

#elif defined(__GNUC__) || defined(__clang__) || defined(__INTEL_COMPILER)

#  define EXO_HOOK_LINKAGE_BEGIN
#  define EXO_HOOK_LINKAGE_END
#  define EXO_REGISTER_HOOK(KIND) \
	static void exotic_hook_ctor_ ## KIND (void) __attribute__((constructor)); \
	static void exotic_hook_ctor_ ## KIND (void) \
	{ \
		exotic_register_ ## KIND (exotic_hook_ ## KIND, __FILE__); \
	}

#elif defined(_MSC_VER)

#  define EXO_HOOK_LINKAGE_BEGIN
#  define EXO_HOOK_LINKAGE_END
#  pragma section(".CRT$XCU", read)
#  define EXO_REGISTER_HOOK(KIND) \
	static void __cdecl exotic_hook_ctor_ ## KIND (void); \
	/* static: every file with this hook has one, and the CRT runs all of .CRT$XCU. */ \
	__declspec(allocate(".CRT$XCU")) static void (__cdecl* exotic_hook_ctorp_ ## KIND)(void) \
		= exotic_hook_ctor_ ## KIND; \
	static void __cdecl exotic_hook_ctor_ ## KIND (void) \
	{ \
		exotic_register_ ## KIND (exotic_hook_ ## KIND, __FILE__); \
	}

#else

/*
 * Unknown C compiler.  Tests fall back to the code generator, but a hook cannot:
 * it is static, so no generated main() can reach it.  Failing to build is the
 * only honest outcome -- silently never running a fixture is worse.
 */
#  define EXO_HOOK_LINKAGE_BEGIN
#  define EXO_HOOK_LINKAGE_END
#  define EXO_REGISTER_HOOK(KIND) \
	typedef int exotic_ ## KIND ## _requires_constructor_support[-1];

#endif

/*
 * EXO_SETUP({ ... }) / EXO_TEARDOWN({ ... })
 *
 * At most one of each per translation unit, run once around that file's tests.
 * Setup returns non-zero on success, exactly as a test does.
 */
#ifndef EXO_SETUP
#define EXO_SETUP(...) \
	EXO_HOOK_LINKAGE_BEGIN static int exotic_hook_setup(void); EXO_HOOK_LINKAGE_END \
	EXO_REGISTER_HOOK(setup) \
	EXO_HOOK_LINKAGE_BEGIN static int exotic_hook_setup(void) __VA_ARGS__ EXO_HOOK_LINKAGE_END
#endif

#ifndef EXO_TEARDOWN
#define EXO_TEARDOWN(...) \
	EXO_HOOK_LINKAGE_BEGIN static int exotic_hook_teardown(void); EXO_HOOK_LINKAGE_END \
	EXO_REGISTER_HOOK(teardown) \
	EXO_HOOK_LINKAGE_BEGIN static int exotic_hook_teardown(void) __VA_ARGS__ EXO_HOOK_LINKAGE_END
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

/*
 * EXO_ASSERT_EQ_INT compares through long, which is 32-bit on LLP64 (Windows),
 * so it truncates a 64-bit value there.  It is left alone because widening it
 * would quietly change results on the one platform where it is currently wrong;
 * reach for EXO_ASSERT_EQ_UINT when the values may not fit in a long.
 *
 * These need long long, so C99 or C++11.
 */
#define EXO_ASSERT_EQ_UINT(a, b) \
	do { \
		unsigned long long exo_lhs_ = (unsigned long long) (a); \
		unsigned long long exo_rhs_ = (unsigned long long) (b); \
		if (exo_lhs_ != exo_rhs_) { \
			exotic_assert_failed_fmt(__FILE__, __LINE__, \
				"%s == %s (%llu != %llu)", #a, #b, exo_lhs_, exo_rhs_); \
			return 0; \
		} \
	} while (0)

#define EXO_ASSERT_NE_INT(a, b) \
	do { \
		long exo_lhs_ = (long) (a); \
		long exo_rhs_ = (long) (b); \
		if (exo_lhs_ == exo_rhs_) { \
			exotic_assert_failed_fmt(__FILE__, __LINE__, \
				"%s != %s (both %ld)", #a, #b, exo_lhs_); \
			return 0; \
		} \
	} while (0)

#define EXO_ASSERT_NE_UINT(a, b) \
	do { \
		unsigned long long exo_lhs_ = (unsigned long long) (a); \
		unsigned long long exo_rhs_ = (unsigned long long) (b); \
		if (exo_lhs_ == exo_rhs_) { \
			exotic_assert_failed_fmt(__FILE__, __LINE__, \
				"%s != %s (both %llu)", #a, #b, exo_lhs_); \
			return 0; \
		} \
	} while (0)

/*
 * Pointer identity.  Two null pointers are equal, which is what makes this the
 * assertion to reach for when a getter documents null as "absent" -- something
 * EXO_ASSERT_STR_EQ cannot express, since a null on either side always fails it.
 */
#define EXO_ASSERT_EQ_PTR(a, b) \
	do { \
		const void* exo_lhs_ = (const void*) (a); \
		const void* exo_rhs_ = (const void*) (b); \
		if (exo_lhs_ != exo_rhs_) { \
			exotic_assert_failed_fmt(__FILE__, __LINE__, \
				"%s == %s (%p != %p)", #a, #b, exo_lhs_, exo_rhs_); \
			return 0; \
		} \
	} while (0)

#define EXO_ASSERT_NE_PTR(a, b) \
	do { \
		const void* exo_lhs_ = (const void*) (a); \
		const void* exo_rhs_ = (const void*) (b); \
		if (exo_lhs_ == exo_rhs_) { \
			exotic_assert_failed_fmt(__FILE__, __LINE__, \
				"%s != %s (both %p)", #a, #b, exo_lhs_); \
			return 0; \
		} \
	} while (0)

#define EXO_ASSERT_NULL(a) \
	do { \
		const void* exo_lhs_ = (const void*) (a); \
		if (exo_lhs_) { \
			exotic_assert_failed_fmt(__FILE__, __LINE__, \
				"%s is NULL (was %p)", #a, exo_lhs_); \
			return 0; \
		} \
	} while (0)

#define EXO_ASSERT_NOT_NULL(a) \
	do { \
		if (!((const void*) (a))) { \
			exotic_assert_failed_fmt(__FILE__, __LINE__, \
				"%s is not NULL (was NULL)", #a); \
			return 0; \
		} \
	} while (0)

/* Buffers, reporting the first offset at which they differ. */
#define EXO_ASSERT_MEM_EQ(a, b, n) \
	do { \
		const unsigned char* exo_lhs_ = (const unsigned char*) (a); \
		const unsigned char* exo_rhs_ = (const unsigned char*) (b); \
		size_t exo_len_ = (size_t) (n); \
		size_t exo_at_; \
		if (!exo_lhs_ || !exo_rhs_) { \
			exotic_assert_failed_fmt(__FILE__, __LINE__, \
				"%s == %s (%s buffer is NULL)", #a, #b, \
				exo_lhs_ ? "right" : "left"); \
			return 0; \
		} \
		for (exo_at_ = 0; exo_at_ < exo_len_; exo_at_++) { \
			if (exo_lhs_[exo_at_] != exo_rhs_[exo_at_]) { \
				exotic_assert_failed_fmt(__FILE__, __LINE__, \
					"%s == %s (differ at offset %lu: 0x%02x != 0x%02x)", \
					#a, #b, (unsigned long) exo_at_, \
					exo_lhs_[exo_at_], exo_rhs_[exo_at_]); \
				return 0; \
			} \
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

/*
 * Note the asymmetry with EXO_ASSERT_STR_EQ, which fails on a null either side
 * and is left that way for compatibility: here two nulls count as equal, so
 * this assertion fails for them.  EXO_ASSERT_EQ_PTR covers null against null.
 */
#define EXO_ASSERT_STR_NE(a, b) \
	do { \
		const char* exo_lhs_ = (a); \
		const char* exo_rhs_ = (b); \
		if (exo_lhs_ == exo_rhs_ \
			|| (exo_lhs_ && exo_rhs_ && strcmp(exo_lhs_, exo_rhs_) == 0)) { \
			exotic_assert_failed_fmt(__FILE__, __LINE__, \
				"%s != %s (both \"%s\")", #a, #b, \
				exo_lhs_ ? exo_lhs_ : "(null)"); \
			return 0; \
		} \
	} while (0)

#define EXO_FAIL(msg) \
	do { \
		exotic_assert_failed(__FILE__, __LINE__, (msg)); \
		return 0; \
	} while (0)

/*
 * Leave the test unrun and say why, for something the machine cannot provide
 * rather than something the code got wrong.  Reported as neither a pass nor a
 * failure, and never on its own a reason for a non-zero exit status.
 */
#ifndef EXO_SKIP
#define EXO_SKIP(reason) \
	do { \
		exotic_skip(__FILE__, __LINE__, (reason)); \
		return 0; \
	} while (0)
#endif

#endif /* HAVE_EXOTIC_AUTOTEST_H */
