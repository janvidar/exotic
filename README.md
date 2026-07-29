# exotic

**EX**tatic.**O**rg **T**est **I**nfrastru**C**ture — a minimal unit testing
framework for C and C++.

A test is a function that returns non-zero to pass:

```c
#include "magic.h"

EXO_TEST(test_function_magic_1, {
	int n = magic();
	return n == 42;
});
```

There is no framework to learn beyond that. Tests live in `.tcc` files, and the
whole runtime is one small C file.

## Building exotic

```sh
make && make check && sudo make install
```

or

```sh
cmake -B build && cmake --build build && ctest --test-dir build
cmake --install build
```

Both install `libexotic`, `libexotic_main`, the `<exotic/exotic.h>` header, the
`exotic` generator, a pkg-config file, and (from CMake) a `find_package` package.

## Using exotic from CMake

```cmake
find_package(Exotic REQUIRED)

exotic_add_tests(mytests
	SOURCES   test_magic.tcc test_hash.tcc
	LIBRARIES magic
	DISCOVER)
```

`DISCOVER` registers every `EXO_TEST` as its own CTest entry, so `ctest -R` and
`ctest --output-on-failure` work per test rather than per binary:

```
$ ctest
    Start 1: test_function_magic_1
1/2 Test #1: test_function_magic_1 ......   Passed
    Start 2: test_hash_empty
2/2 Test #2: test_hash_empty ............   Passed
```

Vendoring works the same way — no install step needed:

```cmake
include(FetchContent)
FetchContent_Declare(exotic
	GIT_REPOSITORY https://github.com/janvidar/exotic.git
	GIT_TAG        v0.5.0)
FetchContent_MakeAvailable(exotic)

exotic_add_tests(mytests SOURCES test_magic.tcc LIBRARIES magic DISCOVER)
```

`exotic_add_tests()` accepts:

| Argument | Meaning |
| --- | --- |
| `SOURCES` | The `.tcc` files (required) |
| `LIBRARIES` | Libraries the code under test needs |
| `INCLUDE_DIRECTORIES`, `COMPILE_OPTIONS` | Passed through to the target |
| `LANGUAGE` | `C` (default) or `CXX` |
| `MODE` | `AUTO` (default), `GENERATE` or `STANDALONE` |
| `DISCOVER` | One CTest entry per `EXO_TEST` |
| `NO_CTEST` | Build the binary but register nothing |
| `PREFIX` | Prepended to registered test names |
| `WORKING_DIRECTORY`, `ARGS` | Applied to the registered tests |

## The two ways to build a test binary

### Self-registering (default)

Each `EXO_TEST` emits a constructor that registers the test before `main()`
runs, and `libexotic_main` supplies the `main()`. Nothing is generated, so
there is no Perl dependency and cross-compiling is unremarkable:

```sh
cc -o mytests -x c test_*.tcc -x none -lexotic_main -lexotic
```

Two things to know:

* `.tcc` is a **C++ header** extension as far as GCC and Clang are concerned, so
  the language has to be stated explicitly with `-x c` (or `-x c++`; MSVC uses
  `/TC` and `/TP`). `exotic_add_tests()` does this for you.
* Existing `.tcc` files do not include `<exotic/exotic.h>` themselves, because
  the generator used to include it for them. Add `-include exotic/exotic.h`
  (MSVC: `/FIexotic/exotic.h`) — again, `exotic_add_tests()` handles it.

### Generated (the original workflow)

```sh
exotic -o autotest.c test_magic.tcc
cc -o autotest autotest.c -lexotic
./autotest
```

`exotic --standalone` inlines the entire runtime into the generated file, so the
result compiles with no library at all — useful when shipping a self-contained
reproducer.

The generator `#include`s every `.tcc` into a single translation unit. That
means `static` helpers with the same name in two files collide; the
self-registering path compiles each file separately and does not have this
problem.

## Writing tests

```c
EXO_TEST(name, { ...; return 1; });   /* non-zero passes */
EXO_TEST_DISABLED(name, { ... });     /* still compiled, never run */
```

Top-level commas in the body are fine (`int a, b;`, `std::map<int,int> m;`).

Assertions report where they failed, which a bare `return 0` cannot:

```c
EXO_TEST(test_parser, {
	EXO_ASSERT(parse("x") != NULL);
	EXO_ASSERT_EQ_INT(count(), 3);
	EXO_ASSERT_STR_EQ(name(), "x");
	return 1;
});
```

```
* FAIL test 'test_parser'
    test_parser.tcc:3: assertion failed: count() == 3 (2 != 3)
```

Test names must be unique across all files in a binary, and must be valid C
identifiers. The generator reports duplicates by file and line.

## Running tests

```
Usage: mytests [OPTIONS] [TEST]...

  --help        -h    Show this message
  --version     -v    Show version
  --summary     -s    Show only summary
  --fail        -f    Show only test failures
  --pass        -p    Show only test passes
  --list-tests  -l    List the test names, one per line, and exit
  --filter=GLOB       Run only tests matching GLOB (repeatable)
  --tap               Write TAP version 13 to stdout
  --junit=FILE        Write a JUnit XML report to FILE
  --sort=ORDER        Test order: 'source' (default) or 'name'
  --fork              Run each test in its own process
```

Bare arguments select tests by name and accept `*` and `?`:

```sh
./mytests 'test_parser_*'
```

Exit status is 0 when everything passed, 1 when a test failed, and 2 for a usage
error or when the binary contains no tests at all.

### CI

GitLab and most other CI systems consume JUnit XML:

```sh
./mytests --junit=report.xml
```

Under CTest, `ctest --output-junit report.xml` produces the same thing, and with
`DISCOVER` each `EXO_TEST` appears as its own case.

`--fork` runs each test in a child process, so a segfault fails only that test
instead of ending the run. Without it, a crash still names the responsible test
on stderr.

## Compatibility

`EXO_TEST` requires a C99 or C++11 preprocessor (variadic macros). Test bodies
themselves can be anything the compiler accepts.

Self-registration uses `__attribute__((constructor))` on GCC/Clang, a static
object constructor in C++, and `.CRT$XCU` on MSVC. On a compiler with none of
those, use `MODE GENERATE`.

### Upgrading from 0.4

Existing `.tcc` files need no changes. Behaviour that did change:

* A binary containing no tests now exits 2 instead of 0, and the generator
  refuses to emit one (`--allow-empty` overrides this).
* An unknown command-line option exits 2 instead of 0.
* The exit status is 1 when tests fail, rather than the number of failures —
  which reported success whenever the count was a multiple of 256.
* `libexotic.so` now carries a soname (`libexotic.so.1`).

## License

MIT — see [LICENSE](LICENSE).
