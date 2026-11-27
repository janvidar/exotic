/*
 * Exotic - C/C++ source code testing
 * Copyright (c) 2007, Jan Vidar Krey
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <signal.h>
#include <time.h>
#include <errno.h>

#if defined(__unix__) || defined(__unix) || (defined(__APPLE__) && defined(__MACH__))
#  include <unistd.h>
#  include <sys/wait.h>
#  define EXOTIC_HAVE_POSIX 1
#endif

/*
 * In standalone mode the generator emits the contents of autotest.h ahead of
 * this file, so there is nothing to include.
 */
#ifndef __EXOTIC__STANDALONE__
#include "autotest.h"
#endif

#if !defined(EXOTIC_VERSION)
#  if defined(VERSION)
#    define EXOTIC_VERSION VERSION
#  else
#    define EXOTIC_VERSION "unknown"
#  endif
#endif

static void exotic_version(void)
{
	printf("Extatic.org Test Infrastructure: exotic " EXOTIC_VERSION "\n\n");
	printf("Copyright (C) 2007 Jan Vidar Krey, janvidar@extatic.org\n");
	printf("This is free software with ABSOLUTELY NO WARRANTY.\n\n");
}

#define EXOTIC_MSG_MAX 1024

enum exo_result { exo_not_run = 0, exo_pass, exo_fail, exo_crash, exo_skip };

/*
 * Exit status for a run in which everything that ran was skipped.  77 is the
 * autotools convention, and what CTest's SKIP_RETURN_CODE property is set to by
 * exotic_add_tests(), so that a skip shows up as "Skipped" rather than passed.
 * Also used by a forked child to tell the parent it skipped.
 */
#define EXOTIC_EXIT_SKIP 77

struct exo_test_data
{
	exo_test_t test;
	char* name;
	const char* file; /* __FILE__, static storage: not copied */
	int line;
	enum exo_result result;
	char* message;
	double elapsed;
	int first_in_file; /* run this file's setup before this test */
	int last_in_file;  /* run this file's teardown after this test */
	struct exo_test_data* next;
};

/* A setup or teardown registered by EXO_SETUP / EXO_TEARDOWN, keyed by file. */
struct exo_hook
{
	exo_test_t fn;
	const char* file; /* __FILE__, static storage: not copied */
	int ran;
	int failed;
	int skipped;
	char* message;
	struct exo_hook* next;
};

/*
 * Options added in 0.5.0 are kept here rather than in struct exotic_handle, so
 * that the handle stays ABI compatible with 0.4.
 */
static struct
{
	int list_only;
	int tap;
	int fork_tests;
	int sort_by_name;
	int sort_random;
	int seed_given;
	unsigned int seed;
	const char* junit_file;
	const char** filters;
	int filter_count;
} exotic_config;

/* Tests registered by the EXO_TEST constructors, before main() runs. */
static struct exo_test_data* exotic_registry;

/* Hooks registered by the EXO_SETUP / EXO_TEARDOWN constructors. */
static struct exo_hook* exotic_setups;
static struct exo_hook* exotic_teardowns;

/* Failure message recorded by the assertion macros for the running test. */
static char exotic_message[EXOTIC_MSG_MAX];
static int exotic_message_set;

/*
 * Skip recorded by EXO_SKIP for the running test, and the count for the run.
 * Both are private: struct exotic_handle's layout is ABI.
 */
static char exotic_skip_reason[EXOTIC_MSG_MAX];
static int exotic_skip_set;
static unsigned int exotic_skip_count;

/* Identifies the running test if it takes the process down with it. */
static const char* exotic_running;


static char* exotic_strdup(const char* str)
{
	size_t len;
	char* copy;

	if (!str) return NULL;

	len = strlen(str) + 1;
	copy = (char*) malloc(len);
	if (!copy)
	{
		fprintf(stderr, "exotic: out of memory\n");
		exit(2);
	}
	memcpy(copy, str, len);
	return copy;
}


/* Glob matcher supporting '*' and '?'. */
static int exotic_match(const char* pattern, const char* str)
{
	const char* star = NULL;
	const char* retry = str;

	while (*str)
	{
		if (*pattern == '?' || *pattern == *str)
		{
			pattern++;
			str++;
		}
		else if (*pattern == '*')
		{
			star = pattern++;
			retry = str;
		}
		else if (star)
		{
			pattern = star + 1;
			str = ++retry;
		}
		else
		{
			return 0;
		}
	}

	while (*pattern == '*') pattern++;
	return *pattern == '\0';
}


static int exotic_selected(const char* name)
{
	int n;

	if (!exotic_config.filter_count) return 1;

	for (n = 0; n < exotic_config.filter_count; n++)
	{
		if (exotic_match(exotic_config.filters[n], name)) return 1;
	}
	return 0;
}


void exotic_assert_failed(const char* file, int line, const char* expr)
{
	if (exotic_message_set) return; /* keep the first failure */

	snprintf(exotic_message, sizeof(exotic_message), "%s:%d: assertion failed: %s",
		file ? file : "?", line, expr ? expr : "?");
	exotic_message_set = 1;
}


void exotic_assert_failed_fmt(const char* file, int line, const char* fmt, ...)
{
	va_list args;
	int len;

	if (exotic_message_set) return;

	len = snprintf(exotic_message, sizeof(exotic_message), "%s:%d: assertion failed: ",
		file ? file : "?", line);

	/* snprintf returns what it *would* have written, so clamp before appending. */
	if (len < 0) len = 0;
	if (len > EXOTIC_MSG_MAX - 1) len = EXOTIC_MSG_MAX - 1;

	va_start(args, fmt);
	/* Forwarding a caller's format string is the point of this function, so the
	 * warning is suppressed here rather than at every call site.  The format
	 * attribute on the declaration is what actually checks those. */
#if defined(__GNUC__) || defined(__clang__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wformat-nonliteral"
#endif
	vsnprintf(exotic_message + len, (size_t) (EXOTIC_MSG_MAX - len), fmt, args);
#if defined(__GNUC__) || defined(__clang__)
#  pragma GCC diagnostic pop
#endif
	va_end(args);

	exotic_message_set = 1;
}


void exotic_skip(const char* file, int line, const char* reason)
{
	if (exotic_skip_set) return; /* keep the first reason */

	snprintf(exotic_skip_reason, sizeof(exotic_skip_reason), "%s",
		reason ? reason : "no reason given");
	exotic_skip_set = 1;

	/* Taken for symmetry with exotic_assert_failed(), and so that the location
	 * is available later without changing the signature.  A skip reason is a
	 * sentence about the machine rather than about a line of code, and the test
	 * name already says where to look, so it is not reported. */
	(void) file;
	(void) line;
}


void exotic_register(exo_test_t test, const char* name, const char* file, int line)
{
	struct exo_test_data* entry;
	struct exo_test_data* tail;

	if (!test || !name) return;

	/* Registering the same test twice is a no-op. */
	for (entry = exotic_registry; entry; entry = entry->next)
	{
		if (entry->test == test) return;
	}

	entry = (struct exo_test_data*) calloc(1, sizeof(struct exo_test_data));
	if (!entry)
	{
		fprintf(stderr, "exotic: out of memory registering '%s'\n", name);
		exit(2);
	}

	entry->test = test;
	entry->name = exotic_strdup(name);
	entry->file = file;
	entry->line = line;

	if (!exotic_registry)
	{
		exotic_registry = entry;
		return;
	}

	for (tail = exotic_registry; tail->next; tail = tail->next) { }
	tail->next = entry;
}


static void exotic_register_hook(struct exo_hook** list, exo_test_t fn, const char* file)
{
	struct exo_hook* entry;
	struct exo_hook* tail;

	if (!fn || !file) return;

	/* One hook per file.  The macro makes a second one in the same translation
	 * unit a redefinition error, so this only guards against oddities such as
	 * the same source being compiled into the binary twice. */
	for (entry = *list; entry; entry = entry->next)
	{
		if (strcmp(entry->file, file) == 0) return;
	}

	entry = (struct exo_hook*) calloc(1, sizeof(struct exo_hook));
	if (!entry)
	{
		fprintf(stderr, "exotic: out of memory registering a hook for '%s'\n", file);
		exit(2);
	}

	entry->fn = fn;
	entry->file = file;

	if (!*list)
	{
		*list = entry;
		return;
	}

	for (tail = *list; tail->next; tail = tail->next) { }
	tail->next = entry;
}


void exotic_register_setup(exo_test_t fn, const char* file)
{
	exotic_register_hook(&exotic_setups, fn, file);
}


void exotic_register_teardown(exo_test_t fn, const char* file)
{
	exotic_register_hook(&exotic_teardowns, fn, file);
}


static struct exo_hook* exotic_find_hook(struct exo_hook* list, const char* file)
{
	if (!file) return NULL;

	for (; list; list = list->next)
	{
		if (strcmp(list->file, file) == 0) return list;
	}
	return NULL;
}


static int exotic_before(const struct exo_test_data* a, const struct exo_test_data* b)
{
	int cmp;

	if (exotic_config.sort_by_name) return strcmp(a->name, b->name) <= 0;

	/* Constructor order across translation units is unspecified, so order the
	 * auto-registered tests by where they were written instead. */
	if (!a->file || !b->file) return 1;

	cmp = strcmp(a->file, b->file);
	if (cmp != 0) return cmp < 0;
	return a->line <= b->line;
}


static struct exo_test_data* exotic_sort(struct exo_test_data* list)
{
	struct exo_test_data* sorted = NULL;

	while (list)
	{
		struct exo_test_data* entry = list;
		struct exo_test_data** slot = &sorted;

		list = list->next;

		while (*slot && exotic_before(*slot, entry)) slot = &(*slot)->next;

		entry->next = *slot;
		*slot = entry;
	}

	return sorted;
}


/*
 * xorshift32.  Deliberately not rand(): the whole point of reporting the seed
 * is that someone else can reproduce the order, and rand() differs between C
 * libraries, so the same seed would give a different order on another machine.
 */
static unsigned int exotic_random_state;

static unsigned int exotic_random_next(void)
{
	unsigned int x = exotic_random_state;

	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	exotic_random_state = x;
	return x;
}


/*
 * Fisher-Yates over the test list.  Running in a randomised order is how a
 * dependency between two tests gets found: one test leaving process-wide state
 * behind shows up as a failure that only happens for some orders.  Note that
 * this is worth nothing under --fork or one-test-per-process CTest discovery,
 * where each test gets a fresh process and cannot observe the leak at all.
 */
static void exotic_shuffle(struct exotic_handle* handle)
{
	struct exo_test_data** array;
	struct exo_test_data* test;
	size_t count = 0;
	size_t n;

	for (test = handle->first; test; test = test->next) count++;
	if (count < 2) return;

	array = (struct exo_test_data**) malloc(count * sizeof(struct exo_test_data*));
	if (!array) return; /* the order is a nicety; not worth failing the run over */

	count = 0;
	for (test = handle->first; test; test = test->next) array[count++] = test;

	for (n = count - 1; n > 0; n--)
	{
		size_t pick = (size_t) (exotic_random_next() % (unsigned int) (n + 1));
		struct exo_test_data* swap = array[n];

		array[n] = array[pick];
		array[pick] = swap;
	}

	for (n = 0; n + 1 < count; n++) array[n]->next = array[n + 1];
	array[count - 1]->next = NULL;

	handle->first = array[0];
	handle->current = array[count - 1];

	free(array);
}


/*
 * Applied here rather than in exotic_initialize(), because a generated main()
 * adds its tests after that has run -- which is why --sort=name used to do
 * nothing at all in MODE GENERATE.
 */
static void exotic_order(struct exotic_handle* handle, int allow_random)
{
	if (exotic_config.sort_random && allow_random)
	{
		if (!exotic_config.seed_given)
			exotic_config.seed = (unsigned int) time(NULL);

		/* xorshift32 never leaves a zero state, and cannot start in one. */
		exotic_random_state = exotic_config.seed ? exotic_config.seed : 1u;

		exotic_shuffle(handle);

		/* Reported so the order can be replayed: TAP owns stdout, so say it as
		 * a TAP comment there. */
		printf("%ssort=random:%u\n", exotic_config.tap ? "# " : "exotic: --",
			exotic_config.seed);
		return;
	}

	if (exotic_config.sort_by_name)
	{
		handle->first = exotic_sort(handle->first);

		handle->current = handle->first;
		while (handle->current && handle->current->next)
			handle->current = handle->current->next;
	}
}


static void exotic_summary(struct exotic_handle* handle)
{
	int total     = (int) (handle->pass + handle->fail + exotic_skip_count);
	int pass_rate = total ? (int) (100 * handle->pass / total) : 0;
	int fail_rate = total ? (int) (100 * handle->fail / total) : 0;

	printf("\n");
	printf("--------------------------------------------\n");
	printf("Results:\n");
	printf(" * Total tests run:  %8d\n", total);
	printf(" * Tests passed:     %8d (~%d%%)\n", (int) handle->pass, pass_rate);
	printf(" * Tests failed:     %8d (~%d%%)\n", (int) handle->fail, fail_rate);
	/* Only when there are any, so that existing output is unchanged. */
	if (exotic_skip_count)
		printf(" * Tests skipped:    %8d\n", (int) exotic_skip_count);
	printf("--------------------------------------------\n");
}


static void exotic_help(const char* program)
{
	printf("Usage: %s [OPTIONS] [TEST]...\n\n", program);
	printf("Runs the tests named on the command line, or every test if none are\n");
	printf("named.  TEST may contain the wildcards '*' and '?'.\n\n");
	printf("Options:\n");
	printf("  --help        -h    Show this message\n");
	printf("  --version     -v    Show version\n");
	printf("  --summary     -s    Show only summary\n");
	printf("  --fail        -f    Show only test failures\n");
	printf("  --pass        -p    Show only test passes\n");
	printf("  --list-tests  -l    List the test names, one per line, and exit\n");
	printf("  --filter=GLOB       Run only tests matching GLOB (repeatable)\n");
	printf("  --tap               Write TAP version 13 to stdout\n");
	printf("  --junit=FILE        Write a JUnit XML report to FILE\n");
	printf("  --sort=ORDER        Test order: 'source' (default), 'name',\n");
	printf("                      'random' or 'random:SEED' to replay one\n");
#ifdef EXOTIC_HAVE_POSIX
	printf("  --fork              Run each test in its own process\n");
#endif
	printf("\nExit status:\n");
	printf("  0   every test passed, or passed or skipped\n");
	printf("  1   at least one test failed\n");
	printf("  2   usage error, or the binary contains no tests\n");
	printf("  %d  everything that ran was skipped\n", EXOTIC_EXIT_SKIP);
	printf("\nExamples:\n");
	printf("  %s -s -f\n", program);
	printf("  %s --tap 'test_parser_*'\n\n", program);
}


static int exotic_option(const char* arg, const char* name, const char** value)
{
	size_t len = strlen(name);

	if (strncmp(arg, name, len) != 0) return 0;
	if (arg[len] != '=') return 0;

	*value = arg + len + 1;
	return 1;
}


#ifdef _MSC_VER
#include <crtdbg.h>
#include <stdint.h>
#include <wchar.h>
#include <windows.h>

/*
 * The CRT answers a bad argument, an assertion or abort() with a dialog box, and
 * on a machine nobody is watching a dialog is a test that never ends. Said on
 * stderr instead, and the process ends: a failure with a reason, not a timeout.
 */
static void exotic_invalid_parameter(const wchar_t* expression, const wchar_t* function,
                                     const wchar_t* file, unsigned int line, uintptr_t reserved)
{
	(void) reserved;
	fwprintf(stderr, L"invalid parameter to a C runtime function: %ls in %ls (%ls:%u)\n",
	         expression ? expression : L"?", function ? function : L"?",
	         file ? file : L"?", line);
	fflush(stderr);
	abort();
}

static void exotic_no_dialogs(void)
{
	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
	_set_invalid_parameter_handler(exotic_invalid_parameter);
	for (int type = 0; type < _CRT_ERRCNT; type++)
	{
		_CrtSetReportMode(type, _CRTDBG_MODE_FILE);
		_CrtSetReportFile(type, _CRTDBG_FILE_STDERR);
	}
}
#endif

int exotic_initialize(struct exotic_handle* handle, int argc, char** argv)
{
#ifdef _MSC_VER
	exotic_no_dialogs();
#endif
	const char* program = (argc > 0 && argv && argv[0]) ? argv[0] : "autotest";
	const char* value;
	int n;

	if (!handle || !argv) return -1;

	memset(handle, 0, sizeof(struct exotic_handle));
	memset(&exotic_config, 0, sizeof(exotic_config));
	exotic_skip_count = 0;

	if (argc > 1)
	{
		exotic_config.filters = (const char**) calloc((size_t) argc, sizeof(const char*));
		if (!exotic_config.filters)
		{
			fprintf(stderr, "exotic: out of memory\n");
			return -1;
		}
	}

	for (n = 1; n < argc; n++)
	{
		if (!strcmp(argv[n], "-h") || !strcmp(argv[n], "--help"))
		{
			exotic_help(program);
			exit(0);
		}

		if (!strcmp(argv[n], "-v") || !strcmp(argv[n], "--version"))
		{
			exotic_version();
			exit(0);
		}

		if (!strcmp(argv[n], "-s") || !strcmp(argv[n], "--summary"))
		{
			handle->config_show_summary = cfg_on;
			continue;
		}

		if (!strcmp(argv[n], "-f") || !strcmp(argv[n], "--fail"))
		{
			handle->config_show_fail = cfg_on;
			continue;
		}

		if (!strcmp(argv[n], "-p") || !strcmp(argv[n], "--pass"))
		{
			handle->config_show_pass = cfg_on;
			continue;
		}

		if (!strcmp(argv[n], "-l") || !strcmp(argv[n], "--list-tests"))
		{
			exotic_config.list_only = 1;
			continue;
		}

		if (!strcmp(argv[n], "--tap"))
		{
			exotic_config.tap = 1;
			continue;
		}

		if (!strcmp(argv[n], "--fork"))
		{
#ifdef EXOTIC_HAVE_POSIX
			exotic_config.fork_tests = 1;
			continue;
#else
			fprintf(stderr, "exotic: --fork is not supported on this platform\n");
			return -1;
#endif
		}

		if (exotic_option(argv[n], "--filter", &value))
		{
			exotic_config.filters[exotic_config.filter_count++] = value;
			continue;
		}

		if (exotic_option(argv[n], "--junit", &value))
		{
			exotic_config.junit_file = value;
			continue;
		}

		if (exotic_option(argv[n], "--sort", &value))
		{
			if (!strcmp(value, "name"))
			{
				exotic_config.sort_by_name = 1;
			}
			else if (!strcmp(value, "random"))
			{
				exotic_config.sort_random = 1;
			}
			else if (!strncmp(value, "random:", 7))
			{
				char* end = NULL;
				unsigned long given = strtoul(value + 7, &end, 10);

				if (!end || *end != '\0' || end == value + 7)
				{
					fprintf(stderr, "exotic: not a seed: %s\n", value + 7);
					return -1;
				}

				exotic_config.sort_random = 1;
				exotic_config.seed_given = 1;
				exotic_config.seed = (unsigned int) given;
			}
			else if (strcmp(value, "source") != 0)
			{
				fprintf(stderr, "exotic: unknown sort order: %s\n", value);
				return -1;
			}
			continue;
		}

		if (argv[n][0] != '-' && argv[n][0] != '\0')
		{
			exotic_config.filters[exotic_config.filter_count++] = argv[n];
			continue;
		}

		fprintf(stderr, "Unknown argument: %s\n\n", argv[n]);
		exotic_help(program);
		exit(2);
	}

	if (handle->config_show_summary == cfg_on)
	{
		if (handle->config_show_pass == cfg_default) handle->config_show_pass = cfg_off;
		if (handle->config_show_fail == cfg_default) handle->config_show_fail = cfg_off;
	}
	else if (handle->config_show_pass == cfg_on)
	{
		if (handle->config_show_summary == cfg_default) handle->config_show_summary = cfg_off;
		if (handle->config_show_fail    == cfg_default) handle->config_show_fail = cfg_off;
	}
	else if (handle->config_show_fail == cfg_on)
	{
		if (handle->config_show_summary == cfg_default) handle->config_show_summary = cfg_off;
		if (handle->config_show_pass    == cfg_default) handle->config_show_pass = cfg_off;
	}
	else
	{
		if (handle->config_show_summary == cfg_default) handle->config_show_summary = cfg_on;
		if (handle->config_show_fail    == cfg_default) handle->config_show_fail = cfg_on;
		if (handle->config_show_pass    == cfg_default) handle->config_show_pass = cfg_on;
	}

	/* TAP owns stdout, so the human readable output has to stay out of it. */
	if (exotic_config.tap)
	{
		handle->config_show_summary = cfg_off;
		handle->config_show_pass = cfg_off;
		handle->config_show_fail = cfg_off;
	}

	/* Adopt the tests registered by the EXO_TEST constructors.  handle->current
	 * has to end up on the tail, since exotic_add_test() appends there. */
	handle->first = exotic_sort(exotic_registry);
	exotic_registry = NULL;

	handle->current = handle->first;
	while (handle->current && handle->current->next)
		handle->current = handle->current->next;

	return 0;
}


void exotic_add_test(struct exotic_handle* handle, exo_test_t func, const char* name)
{
	struct exo_test_data* test;

	if (!handle)
	{
		fprintf(stderr, "exotic_add_test: failed, no handle!\n");
		exit(2);
	}

	if (!func || !name)
	{
		fprintf(stderr, "exotic_add_test: failed, no test!\n");
		exit(2);
	}

	/* The test may already have registered itself via its constructor. */
	for (test = handle->first; test; test = test->next)
	{
		if (test->test == func) return;
	}

	test = (struct exo_test_data*) calloc(1, sizeof(struct exo_test_data));
	if (!test)
	{
		fprintf(stderr, "exotic_add_test: out of memory!\n");
		exit(2);
	}

	test->test = func;
	test->name = exotic_strdup(name);

	/* Register the test in the handle */
	if (!handle->first)
	{
		handle->first = test;
		handle->current = test;
	}
	else
	{
		handle->current->next = test;
		handle->current = test;
	}
}


static void exotic_crash_handler(int signum)
{
	static const char prefix[] = "\nexotic: fatal signal while running test '";
	static const char suffix[] = "'\n";
	const char* name = exotic_running ? exotic_running : "(none)";

#ifdef EXOTIC_HAVE_POSIX
	/* write() is async-signal-safe, printf() is not. */
	ssize_t ignored;
	ignored = write(2, prefix, sizeof(prefix) - 1);
	ignored = write(2, name, strlen(name));
	ignored = write(2, suffix, sizeof(suffix) - 1);
	(void) ignored;
#else
	fputs(prefix, stderr);
	fputs(name, stderr);
	fputs(suffix, stderr);
	fflush(stderr);
#endif

	signal(signum, SIG_DFL);
	raise(signum);
}


static void exotic_install_handlers(void)
{
	signal(SIGSEGV, exotic_crash_handler);
	signal(SIGABRT, exotic_crash_handler);
	signal(SIGFPE, exotic_crash_handler);
	signal(SIGILL, exotic_crash_handler);
#ifdef SIGBUS
	signal(SIGBUS, exotic_crash_handler);
#endif
}


/* Runs the test in this process.  Returns exo_pass or exo_fail. */
static enum exo_result exotic_invoke(struct exo_test_data* test)
{
	int passed;

	exotic_message[0] = '\0';
	exotic_message_set = 0;
	exotic_skip_reason[0] = '\0';
	exotic_skip_set = 0;
	exotic_running = test->name;

	passed = test->test();

	exotic_running = NULL;

	/* A recorded skip wins over the return value: a test that went to the
	 * trouble of saying it could not run here is not claiming to have passed. */
	if (exotic_skip_set)
	{
		test->message = exotic_strdup(exotic_skip_reason);
		return exo_skip;
	}

	if (passed) return exo_pass;

	if (exotic_message_set) test->message = exotic_strdup(exotic_message);
	return exo_fail;
}


/* Runs a setup or teardown body.  Returns what the hook returned. */
static int exotic_invoke_hook(struct exo_hook* hook)
{
	int ok;

	exotic_message[0] = '\0';
	exotic_message_set = 0;
	exotic_skip_reason[0] = '\0';
	exotic_skip_set = 0;
	exotic_running = hook->file;

	ok = hook->fn();

	exotic_running = NULL;

	if (ok) return 1;

	/* A setup that skips skips its file, rather than failing it. */
	if (exotic_skip_set && !hook->message)
	{
		hook->skipped = 1;
		hook->message = exotic_strdup(exotic_skip_reason);
	}
	else if (exotic_message_set && !hook->message)
	{
		hook->message = exotic_strdup(exotic_message);
	}

	return 0;
}


static void exotic_file_setup(const char* file)
{
	struct exo_hook* hook = exotic_find_hook(exotic_setups, file);

	if (!hook || hook->ran) return;

	hook->ran = 1;

	if (exotic_invoke_hook(hook)) return;

	hook->failed = 1;

	if (!hook->message)
	{
		char note[EXOTIC_MSG_MAX];
		snprintf(note, sizeof(note), "setup failed for %s", file);
		hook->message = exotic_strdup(note);
	}
}


/* Teardown runs even when setup failed, so a partial fixture is still released. */
static void exotic_file_teardown(const char* file)
{
	struct exo_hook* hook = exotic_find_hook(exotic_teardowns, file);

	if (!hook || hook->ran) return;

	hook->ran = 1;
	(void) exotic_invoke_hook(hook); /* by contract the return value is ignored */
}


/*
 * Marks the first and last selected test of each file, so that a hook runs
 * exactly once whatever order --sort put the tests in.  Skipped entirely when
 * nothing registered a hook, so an existing suite pays nothing for this.
 */
static void exotic_mark_file_boundaries(struct exotic_handle* handle)
{
	struct exo_test_data* test;

	if (!exotic_setups && !exotic_teardowns) return;

	for (test = handle->first; test; test = test->next)
	{
		struct exo_test_data* other;
		int earlier = 0;
		int later = 0;

		if (!test->file || !exotic_selected(test->name)) continue;

		for (other = handle->first; other && other != test; other = other->next)
		{
			if (other->file && exotic_selected(other->name)
				&& strcmp(other->file, test->file) == 0)
			{
				earlier = 1;
				break;
			}
		}

		for (other = test->next; other; other = other->next)
		{
			if (other->file && exotic_selected(other->name)
				&& strcmp(other->file, test->file) == 0)
			{
				later = 1;
				break;
			}
		}

		test->first_in_file = !earlier;
		test->last_in_file  = !later;
	}
}


#ifdef EXOTIC_HAVE_POSIX
/* Runs the test in a child process, so that a crash fails only that test. */
static enum exo_result exotic_invoke_forked(struct exo_test_data* test)
{
	int fds[2];
	pid_t pid;
	int status = 0;
	char buffer[EXOTIC_MSG_MAX];
	ssize_t got = 0;

	if (pipe(fds) == -1) return exotic_invoke(test);

	pid = fork();
	if (pid == -1)
	{
		close(fds[0]);
		close(fds[1]);
		return exotic_invoke(test);
	}

	if (pid == 0)
	{
		enum exo_result result;
		struct exo_hook* setup    = exotic_find_hook(exotic_setups, test->file);
		struct exo_hook* teardown = exotic_find_hook(exotic_teardowns, test->file);

		close(fds[0]);

		/* The hooks run here rather than in the parent, so that the fixture
		 * lives and dies with the process the test runs in. */
		if (setup && !exotic_invoke_hook(setup))
		{
			result = setup->skipped ? exo_skip : exo_fail;
			if (setup->message)
			{
				snprintf(exotic_message, sizeof(exotic_message), "%s", setup->message);
			}
			else
			{
				snprintf(exotic_message, sizeof(exotic_message),
					"setup failed for %s", test->file ? test->file : "?");
			}
			exotic_message_set = 1;
		}
		else
		{
			result = exotic_invoke(test);

			/* exotic_invoke() keeps the reason on the test, which the parent
			 * cannot see: send it over the pipe instead. */
			if (result == exo_skip && test->message)
			{
				snprintf(exotic_message, sizeof(exotic_message), "%s", test->message);
				exotic_message_set = 1;
			}
		}

		/* Report before tearing down: a hook resets the message buffer. */
		if (exotic_message_set)
		{
			ssize_t ignored = write(fds[1], exotic_message, strlen(exotic_message));
			(void) ignored;
		}

		if (teardown) (void) exotic_invoke_hook(teardown);

		close(fds[1]);

		/* _exit() does not flush stdio, so without this everything the test or
		 * its hooks printed dies with the child. */
		fflush(NULL);

		if (result == exo_pass) _exit(0);
		_exit(result == exo_skip ? EXOTIC_EXIT_SKIP : 1);
	}

	close(fds[1]);
	got = read(fds[0], buffer, sizeof(buffer) - 1);
	close(fds[0]);

	if (got > 0)
	{
		buffer[got] = '\0';
		test->message = exotic_strdup(buffer);
	}

	while (waitpid(pid, &status, 0) == -1)
	{
		if (errno == EINTR) continue;
		break;
	}

	if (WIFSIGNALED(status))
	{
		char note[64];
		snprintf(note, sizeof(note), "killed by signal %d", WTERMSIG(status));
		free(test->message);
		test->message = exotic_strdup(note);
		return exo_crash;
	}

	if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return exo_pass;
	if (WIFEXITED(status) && WEXITSTATUS(status) == EXOTIC_EXIT_SKIP) return exo_skip;
	return exo_fail;
}
#endif


static void exotic_xml_escape(FILE* out, const char* text)
{
	if (!text) return;

	for (; *text; text++)
	{
		switch (*text)
		{
			case '<':  fputs("&lt;", out); break;
			case '>':  fputs("&gt;", out); break;
			case '&':  fputs("&amp;", out); break;
			case '"':  fputs("&quot;", out); break;
			case '\'': fputs("&apos;", out); break;
			default:
				/* XML 1.0 forbids most control characters. */
				if ((unsigned char) *text < 0x20 && *text != '\t' && *text != '\n')
					fputc('?', out);
				else
					fputc(*text, out);
				break;
		}
	}
}


static int exotic_write_junit(struct exotic_handle* handle, const char* path)
{
	struct exo_test_data* test;
	FILE* out = fopen(path, "w");
	int total = (int) (handle->pass + handle->fail + exotic_skip_count);

	if (!out)
	{
		fprintf(stderr, "exotic: cannot write '%s'\n", path);
		return -1;
	}

	fprintf(out, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
	fprintf(out, "<testsuites tests=\"%d\" failures=\"%u\" skipped=\"%u\">\n",
		total, handle->fail, exotic_skip_count);
	fprintf(out, "\t<testsuite name=\"exotic\" tests=\"%d\" failures=\"%u\" errors=\"0\""
		" skipped=\"%u\">\n", total, handle->fail, exotic_skip_count);

	for (test = handle->first; test; test = test->next)
	{
		if (test->result == exo_not_run) continue;

		fprintf(out, "\t\t<testcase name=\"");
		exotic_xml_escape(out, test->name);
		fprintf(out, "\" classname=\"exotic\"");
		if (test->file)
		{
			fprintf(out, " file=\"");
			exotic_xml_escape(out, test->file);
			fprintf(out, "\" line=\"%d\"", test->line);
		}
		fprintf(out, " time=\"%.6f\"", test->elapsed);

		if (test->result == exo_pass)
		{
			fprintf(out, "/>\n");
			continue;
		}

		if (test->result == exo_skip)
		{
			fprintf(out, ">\n\t\t\t<skipped message=\"");
			exotic_xml_escape(out, test->message ? test->message : "no reason given");
			fprintf(out, "\"/>\n\t\t</testcase>\n");
			continue;
		}

		fprintf(out, ">\n\t\t\t<failure message=\"");
		exotic_xml_escape(out, test->message ? test->message : "test returned false");
		fprintf(out, "\" type=\"%s\">",
			test->result == exo_crash ? "crash" : "assertion");
		exotic_xml_escape(out, test->message ? test->message : "test returned false");
		fprintf(out, "</failure>\n\t\t</testcase>\n");
	}

	fprintf(out, "\t</testsuite>\n</testsuites>\n");

	if (fclose(out) != 0)
	{
		fprintf(stderr, "exotic: error writing '%s'\n", path);
		return -1;
	}
	return 0;
}


static void exotic_free_hooks(void)
{
	struct exo_hook* lists[2];
	int n;

	lists[0] = exotic_setups;
	lists[1] = exotic_teardowns;

	for (n = 0; n < 2; n++)
	{
		struct exo_hook* hook = lists[n];

		while (hook)
		{
			struct exo_hook* next = hook->next;
			free(hook->message);
			free(hook);
			hook = next;
		}
	}

	exotic_setups = NULL;
	exotic_teardowns = NULL;
}


static void exotic_free_tests(struct exotic_handle* handle)
{
	struct exo_test_data* test = handle->first;

	while (test)
	{
		struct exo_test_data* next = test->next;
		free(test->name);
		free(test->message);
		free(test);
		test = next;
	}

	handle->first = NULL;
	handle->current = NULL;
}


int exotic_run(struct exotic_handle* handle)
{
	struct exo_test_data* test;
	int selected = 0;
	int number = 0;
	int status = 0;

	if (!handle)
	{
		fprintf(stderr, "Error: exotic is not initialized\n");
		return 2;
	}

	if (exotic_config.list_only)
	{
		/* Deterministic orders apply to the listing too, so --sort=name means
		 * the same thing here as it does for a run.  Random deliberately does
		 * not: CTest discovery reads this and needs it stable across builds. */
		exotic_order(handle, 0);

		for (test = handle->first; test; test = test->next)
		{
			if (exotic_selected(test->name)) printf("%s\n", test->name);
		}
		/* Deliberately without running any hook, since listing must not build a
		 * fixture, and without reordering, since CTest discovery reads this and
		 * needs it stable across builds. */
		exotic_free_tests(handle);
		exotic_free_hooks();
		return 0;
	}

	for (test = handle->first; test; test = test->next)
	{
		if (exotic_selected(test->name)) selected++;
	}

	if (exotic_config.tap)
	{
		printf("TAP version 13\n");
		printf("1..%d\n", selected);
	}

	exotic_install_handlers();

	exotic_order(handle, 1);
	exotic_mark_file_boundaries(handle);

	for (test = handle->first; test; test = test->next)
	{
		clock_t started;
		struct exo_hook* setup = NULL;

		if (!exotic_selected(test->name)) continue;

		/* Flush before running, so that buffered output is not lost if the
		 * test takes the process down. */
		fflush(stdout);

		/* Under --fork the hooks run inside the child instead, around the one
		 * test it was forked for. */
		if (!exotic_config.fork_tests)
		{
			if (test->first_in_file) exotic_file_setup(test->file);
			setup = exotic_find_hook(exotic_setups, test->file);
		}

		if (setup && setup->failed)
		{
			/* Do not run the test against a fixture that does not exist.  A
			 * setup that skipped skips its tests; one that failed fails them. */
			test->message = exotic_strdup(setup->message);
			test->result = setup->skipped ? exo_skip : exo_fail;
		}
		else
		{
			/* Timed around the test alone: a shared fixture is not this test's
			 * cost, and charging it to whichever test happened to be first
			 * would make the report misleading. */
			started = clock();
#ifdef EXOTIC_HAVE_POSIX
			if (exotic_config.fork_tests)
				test->result = exotic_invoke_forked(test);
			else
				test->result = exotic_invoke(test);
#else
			test->result = exotic_invoke(test);
#endif
			test->elapsed = (double) (clock() - started) / (double) CLOCKS_PER_SEC;
		}

		number++;

		if (test->result == exo_skip)
		{
			/* Counted privately: the handle's layout is ABI, and a skip must
			 * never reach handle->fail or it would change the exit status. */
			exotic_skip_count++;
			if (exotic_config.tap)
			{
				printf("ok %d - %s # SKIP %s\n", number, test->name,
					test->message ? test->message : "no reason given");
			}
			/* Shown unless the run asked for the summary alone: a skip nobody
			 * sees is the problem this is here to solve. */
			if (handle->config_show_pass == cfg_on || handle->config_show_fail == cfg_on)
			{
				printf("* SKIP test '%s'", test->name);
				if (test->message) printf("  (%s)", test->message);
				printf("\n");
			}
		}
		else if (test->result == exo_pass)
		{
			handle->pass++;
			if (exotic_config.tap) printf("ok %d - %s\n", number, test->name);
			if (handle->config_show_pass == cfg_on)
				printf("* PASS test '%s'\n", test->name);
		}
		else
		{
			handle->fail++;
			if (exotic_config.tap)
			{
				printf("not ok %d - %s\n", number, test->name);
				if (test->message)
				{
					printf("  ---\n  message: \"%s\"\n  ...\n", test->message);
				}
			}
			if (handle->config_show_fail == cfg_on)
			{
				printf("* FAIL test '%s'\n", test->name);
				if (test->message) printf("    %s\n", test->message);
			}
		}

		/* After reporting, so that anything the teardown prints does not appear
		 * to belong to the test that happened to be last. */
		if (!exotic_config.fork_tests && test->last_in_file)
			exotic_file_teardown(test->file);
	}

	handle->current = NULL;

	if (!handle->first)
	{
		/* Exit non-zero: a test binary that runs nothing is a build problem,
		 * not a pass. */
		printf("(No tests added)\n");
		status = 2;
	}
	else if (!selected)
	{
		fprintf(stderr, "exotic: no test matched the given name(s)\n");
		status = 2;
	}

	if (handle->config_show_summary == cfg_on)
		exotic_summary(handle);

	if (exotic_config.junit_file && exotic_write_junit(handle, exotic_config.junit_file) != 0)
		status = 2;

	exotic_free_tests(handle);
	exotic_free_hooks();
	free((void*) exotic_config.filters);
	exotic_config.filters = NULL;

	fflush(stdout);

	if (status) return status;
	if (handle->fail) return 1;

	/*
	 * Nothing ran but skips.  Reported distinctly so that CTest, told about
	 * SKIP_RETURN_CODE by exotic_add_tests(), shows "Skipped" instead of a
	 * pass.  Unreachable for a suite that never calls exotic_skip(), so no
	 * existing binary changes its exit status.
	 */
	if (exotic_skip_count && !handle->pass) return EXOTIC_EXIT_SKIP;

	return 0;
}
