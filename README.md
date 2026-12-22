# mtest

**mtest** is a POSIX-first C++23 module testing library built natively for **CMake 4.5+** (`import std;` and `FILE_SET CXX_MODULES`).

It uses a **hybrid module + pure macro header** architecture:
- **`export module mtest;`** provides zero-boilerplate pure C++23 test registration (`Suite`, `Tests`, `test`, fixtures, `constexpr_test`, `parameterized`, `typed`), `constexpr`-capable assertions (`expect*`, `require*`), matchers, section tracking, reporters, and the CLI runner using `import std;`.
- **`<mtest/macros.hpp>`** exposes preprocessor `#define` macros only—containing zero `#include` directives, zero C++ declarations, and zero `std::` identifiers—with `CAPITAL_SNAKE_CASE` short macros (`TEST`, `EXPECT`, `REQUIRE`, `SECTION`, `SUITE_BEGIN`, etc.) enabled by default (`MTEST_NO_SHORT_MACROS` to opt out).

### Output Preview

```text
[==========] Running 3 tests.
[       OK ] macros_hybrid::expression decomposition without import std (8.6 us)
[       OK ] macros_hybrid::fixture inheritance works (2.3 us)
[       OK ] macros_hybrid::exception assertion macros (2.57 ms)
[==========] 3 tests ran (2.67 ms total).
[  PASSED  ] 3 tests (17 assertions).

[  FAILED  ] failure_modes::expect_failure_continues (28.5 us)
  tests/test_failure_modes.cpp:9: failure
    expression : 2 == 3
    with value : 2 == 3

[CRASH] signal 6 in test: failure_modes::abort_crash
```

---

## Requirements

- **CMake**: `4.5+` (uses native CMake 4.5 `import std;` without experimental UUID flags)
- **Generator**: `Ninja` or `Ninja Multi-Config`
- **Platform**: POSIX (Linux, Android/Termux, macOS)
- **Compiler**: Clang `18.1.2+` (libc++ / libstdc++), GCC `15+` (Linux), or GCC `16+` (macOS)

> **Troubleshooting `import std;` discovery**: If CMake 4.5+ cannot auto-locate your toolchain's standard library module metadata (`libc++.modules.json` or `libstdc++.modules.json`), pass `-DCMAKE_CXX_STDLIB_MODULES_JSON=/path/to/libc++.modules.json` at configure time.

---

## Building & Running Tests

```bash
cmake -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++
cmake --build build
ctest --test-dir build --output-on-failure
```

To install `mtest` and build all standalone pure-module consumer examples under `examples/`:

```bash
cmake --install build --prefix build/install_prefix
cmake -S examples -B build/example_build -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_PREFIX_PATH="$PWD/build/install_prefix"
cmake --build build/example_build
ctest --test-dir build/example_build --output-on-failure
```

Each feature example (`assertions`, `suites_and_hooks`, `fixtures`, `sections`, `parameterized`, `typed`, `constexpr`, `matchers`) is also an independent CMake project and can be configured directly (e.g., `cmake -S examples/matchers -B build/example_matchers ...`); see [examples/README.md](https://github.com/Dharmik-afk/Mtest/blob/main/examples/README.md) for the full guide.

### Build Options

| Option | Default | Description |
|---|---|---|
| `MTEST_BUILD_TESTS` | `${PROJECT_IS_TOP_LEVEL}` | Build the `tests/` suite (`mtest_unit_tests`, `mtest_failure_modes`, negative-compile check) |
| `MTEST_INSTALL` | `${PROJECT_IS_TOP_LEVEL}` | Install targets, C++23 module files, headers, and CMake config/discovery scripts |

---

## CMake Integration

### Installed Package (`find_package`)

`find_package(mtest CONFIG REQUIRED)` provides `mtest::mtest`, `mtest::main`, `mtest_add_test(...)`, `mtest_add_test_executable(...)`, and `mtest_discover_tests(...)` with CMake `SemanticVersion` package compatibility (`0.x.y` pins minor compatibility; `>=1.x.y` pins major compatibility):

```cmake
cmake_minimum_required(VERSION 4.5)
project(my_project LANGUAGES CXX)

include(CTest)
find_package(mtest CONFIG REQUIRED)

mtest_add_test(my_tests my_module.cppm my_tests.cpp LIBS my_lib)
```

Or configure the executable manually:

```cmake
add_executable(my_tests my_tests.cpp)
target_link_libraries(my_tests PRIVATE mtest::main mtest::mtest my_lib)
target_compile_features(my_tests PRIVATE cxx_std_23)
set_target_properties(my_tests PROPERTIES CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES ON)

mtest_discover_tests(my_tests)
```

> **Note**: When linking manually without `mtest_add_test`, list `mtest::mtest` directly alongside `mtest::main` so CMake 4.5+ synthesizes the imported `mtest` module BMIs for your test target.

### `FetchContent`

Global CMake mutations (`CMAKE_CXX_STANDARD`, `CMAKE_CXX_EXTENSIONS`, `CMAKE_CXX_SCAN_FOR_MODULES`, `include(CTest)`) are guarded behind `if(PROJECT_IS_TOP_LEVEL)`, so `FetchContent` / `add_subdirectory` never overrides a parent project's toolchain settings:

```cmake
include(FetchContent)
FetchContent_Declare(
    mtest
    GIT_REPOSITORY https://github.com/Dharmik-afk/Mtest.git
    GIT_TAG        v0.1.0
)
FetchContent_MakeAvailable(mtest)

mtest_add_test(my_tests my_tests.cpp)
```

> **Shared-library note (`BUILD_SHARED_LIBS=ON`)**: `mtest` and `mtest_main` are static libraries using a Meyers singleton registry (`mtest::detail::Registry::instance()`). Register tests in executables or static/object libraries linked into the test executable; do not link static `mtest` separately into both a `.so` and the executable.

### CMake Helper Reference

- **`mtest_add_test(target [sources...] [NO_MAIN] [NO_DISCOVER] [SOURCES ...] [MODULE_SOURCES ...] [LIBS ...] [WORKING_DIRECTORY dir] [TEST_PREFIX p] [TEST_SUFFIX s] [DISCOVERY_MODE POST_BUILD|PRE_TEST] [EXTRA_ARGS ...] [PROPERTIES k v ...])`**
  Creates a C++23 module-scanning executable. Positional files ending in `.cppm`, `.ixx`, `.mpp`, or `.mxx` are automatically placed into `FILE_SET CXX_MODULES`; all other sources are added as `PRIVATE` sources (explicit `SOURCES` and `MODULE_SOURCES` keywords are also supported). Links `mtest::main` + `mtest::mtest` (or only `mtest::mtest` with `NO_MAIN`) and calls `mtest_discover_tests` unless `NO_DISCOVER` is specified.
  `mtest_add_test_executable(...)` is retained as a compatible alias.
- **`mtest_discover_tests(target [TEST_PREFIX p] [TEST_SUFFIX s] [WORKING_DIRECTORY dir] [DISCOVERY_TIMEOUT sec] [DISCOVERY_MODE POST_BUILD|PRE_TEST] [EXTRA_ARGS ...] [PROPERTIES k v ...])`**
  Queries `<target> --list-tests-json` and emits per-config CTest registrations into `<target>_tests_$<CONFIG>.cmake`, wrapped by a guarded `<target>_include_$<CONFIG>.cmake` file in `TEST_INCLUDE_FILES`. Sets `SKIP_RETURN_CODE 77` and maps test suites/tags to CTest `LABELS`.

---

## Usage Guide

### 1. Pure Macro-Free Module API (Recommended)

`mtest::Suite` and `mtest::Tests` establish an implicit active-suite registration scope, so tests, fixtures, hooks, parameterized tests, and compile-time tests require zero wrapper structs or builder prefixes (`CamelCase` types, `small_snake_case` functions):

```cpp
import mtest;
import std;

using namespace mtest;

struct DbFixture {
    int port = 5432;
};

const Suite math("math", "[smoke]", [] {
    before_each([] { /* per-test setup */ });
    after_each([] { /* per-test teardown */ });

    test("addition", [] {
        expect_eq(1 + 2, 3);
        require_ne(1 + 2, 4);
        expect(1 + 2, all_of(gt(0), lt(10)));
        expect_throws<std::runtime_error>([] { throw std::runtime_error("err"); });
        expect_throws([] { throw 42; }); // any exception
    });

    test("deduced fixture", [](DbFixture& db) {
        expect_eq(db.port, 5432);
    });

    test<DbFixture>("explicit fixture", "[fixture]", [](auto& db) {
        expect_gt(db.port, 0);
    });

    Suite("nested", [] {
        test("inherits parent hooks, tags, and name", [] {
            expect(true);
        });
    });
});

// Unnamed file-level test group (supports before_each/after_each too)
const Tests standalone = [] {
    test("quick check", "[fast]", [] {
        expect_eq(2 * 3, 6);
    });
};

// Single standalone namespace-scope test
const auto one_off = test("single test", [] {
    expect(true);
});
```

> **Lifetime note for `Suite` / `Tests` setup lambdas**: Test and hook lambdas run later during test execution after static initialization completes. Keep shared mutable state at namespace/static storage duration or use per-test fixtures (`test("...", [](MyFixture& f) { ... })`) instead of capturing stack-local variables from the setup lambda by reference.

### 2. Hybrid Macro + Module Usage (`.cpp`)

`<mtest/macros.hpp>` works before or after `import mtest;` and does **not** require `import std;` in the test file. `CAPITAL_SNAKE_CASE` short macros are enabled by default:

```cpp
import mtest;
#include <mtest/macros.hpp>

struct MathFixture {
    int base = 10;
};

SUITE_BEGIN("arithmetic", "[math]")

TEST("expression decomposition", "[smoke]") {
    int a = 3;
    int b = 4;
    EXPECT(a + 1 == b);
    EXPECT(a < b);
    EXPECT_FALSE(a == b);
    REQUIRE_EQ(a * b, 12);
    EXPECT_THROWS(throw 1);                      // any exception
    EXPECT_THROWS(throw 1, int);                 // specific exception type
}

FIXTURE(MathFixture, "fixture inheritance") {
    INFO("mutating fixture base");
    base += 5;
    EXPECT_EQ(base, 15);
}

SUITE_END()
```

If short macros (`TEST`, `EXPECT`, `REQUIRE`, `SECTION`, `INFO`, etc.) conflict with another library in a translation unit, opt out and use `MTEST_*` prefixes instead:

```cpp
#define MTEST_NO_SHORT_MACROS
#include <mtest/macros.hpp>
import mtest;
```

> **Bitwise operators in `EXPECT` / `REQUIRE`**: Because C++ `<=` binds tighter than `&`, `|`, and `^`, unparenthesized bitwise expressions are rejected at compile time with `static_assert`. Parenthesize them explicitly: `EXPECT((flags & mask) != 0);`.

### 3. Tests Inside C++23 Module Units (`.cppm`)

When placing macro tests inside a named module unit, include `<mtest/macros.hpp>` inside the **Global Module Fragment** (`module;`) before `export module`:

```cpp
module;
#include <mtest/macros.hpp>

export module my_module_tests;
import mtest;

TEST("inside named module") {
    EXPECT(6 * 7 == 42);
}
```

### 4. Nested Sections & Formatted Logging

Both `SECTION("...")` and functional `mtest::section("...", [&] { ... })` isolate local state per leaf path (Catch2-style re-execution). `info(...)` / `INFO(...)` also support C++23 `std::format` arguments:

```cpp
import mtest;
import std;
#include <mtest/macros.hpp>

TEST("vector sections") {
    std::vector<int> v{1, 2};
    INFO("initial size={}", v.size());

    SECTION("push_back") {
        v.push_back(3);
        EXPECT_EQ(v.size(), 3uz);
    }
    SECTION("clear") {
        v.clear();
        EXPECT(v.empty());
    }
}
```

### 5. Compile-Time (`constexpr`) Tests

All core assertions (`expect`, `require`, `expect_eq`/`ne`/`lt`/`le`/`gt`/`ge`/`near`, `EXPECT`, `EXPECT_EQ`, etc., and built-in matchers) are `constexpr` using `if consteval`. Failing any assertion inside `constexpr_test` or `CONSTEXPR_TEST` fails compilation via `mtest::detail::constexpr_assertion_failed()`:

```cpp
import mtest;
import std;
#include <mtest/macros.hpp>

CONSTEXPR_TEST("compile-time vector", "[constexpr]", [] {
    std::vector<int> v{1, 2, 3};
    EXPECT_EQ(v.size(), 3uz);
    EXPECT(v.front() == 1);
});

const mtest::Tests cx_suite = [] {
    mtest::constexpr_test("pure module constexpr check", [] {
        mtest::expect_eq(6 * 7, 42);
        mtest::expect(mtest::type_name<int>() == "int");
        mtest::expect(42, mtest::gt(40));
    });
};
```

### 6. Parameterized & Type-Driven Tests

`mtest::parameterized` accepts `std::initializer_list` literals (`{1, 2, 3}`), ranges, and `std::tuple` packs (with `std::apply`-style unpacking). Both `mtest::typed<NumericTypes>` and `TYPED("...", T, NumericTypes)` unpack `TypeList` aliases automatically:

```cpp
import mtest;
import std;
#include <mtest/macros.hpp>

using NumericTypes = mtest::TypeList<int, long, float, double>;

PARAMETERIZED("positive integers", int n, 1, 2, 3, 5) {
    EXPECT(n > 0);
}

TYPED("zero initialized", T, int, unsigned, double) {
    EXPECT_EQ(T{}, T{0});
}

TYPED("arithmetic", T, NumericTypes) {
    EXPECT(std::is_arithmetic_v<T>);
}

const mtest::Tests param_suite = [] {
    mtest::parameterized("initializer list", "[smoke]", {1, 2, 3}, [](int n) {
        mtest::expect_gt(n, 0);
    });

    mtest::parameterized(
        "tuple cases",
        {std::tuple{1, 2, 3}, std::tuple{4, 5, 9}},
        [](int a, int b, int sum) {
            mtest::expect_eq(a + b, sum);
        });

    mtest::typed<NumericTypes>("pure module typed", []<typename T>() {
        mtest::expect(std::is_arithmetic_v<T>);
    });
};
```

### 7. Matchers & Formatting

Built-in matchers (`mtest::`):
- **Comparisons & Predicates**: `eq`, `ne`, `lt`, `le`, `gt`, `ge`, `near(target, tol)`, `is_true`, `is_false`, `is_null`, `not_null`
- **Strings & Ranges**: `contains`, `starts_with`, `ends_with`, `size_is`, `is_empty`, `each(matcher)`
- **Optional & Expected**: `has_value()`, `has_value(matcher)`, `has_error()`, `has_error(matcher)`
- **Combinators**: `all_of(...)`, `any_of(...)`, `not_(...)`

Custom types with a `std::formatter<T>` specialization are automatically formatted by `mtest::stringify(val)`. Custom matchers satisfy the `mtest::Matcher<M, T>` concept (`match(const T&)` + `describe()`, with optional `describe_mismatch(const T&)`).

---

## Versioning (SemVer `MAJOR.MINOR.PATCH`)

`mtest` follows Semantic Versioning (`MAJOR.MINOR.PATCH`) with [VERSION](https://github.com/Dharmik-afk/Mtest/blob/main/VERSION) as the single source of truth:

- **CMake & Packaging**: `CMakeLists.txt` reads and validates `VERSION`, tracks it via `CMAKE_CONFIGURE_DEPENDS`, generates the versioned module/header files, and writes `mtestConfigVersion.cmake` using `COMPATIBILITY SemanticVersion` (`0.x.y` matches same minor; `>=1.x.y` matches same major).
- **C++23 Module API (`import mtest;`)**: Exposes `constexpr`-capable `mtest::Version`, `mtest::version()`, `mtest::version_major`, `mtest::version_minor`, `mtest::version_patch`, `mtest::version_string`, `mtest::version_at_least(maj, min, pat)`, and `Version::is_compatible_with(...)` (plus `mtest::stringify(ver)`).
- **Preprocessor Macros (`#include <mtest/version.hpp>`)**: Pure preprocessor header (zero `#include`s, zero C++ declarations) defining `MTEST_VERSION_MAJOR`, `MTEST_VERSION_MINOR`, `MTEST_VERSION_PATCH`, `MTEST_VERSION_STRING`, `MTEST_VERSION`, `MTEST_VERSION_ENCODE(maj, min, pat)`, and `MTEST_VERSION_AT_LEAST(maj, min, pat)`.
- **Bumping Versions**: Use `./scripts/bump_version.sh`:
  ```bash
  ./scripts/bump_version.sh --current
  ./scripts/bump_version.sh patch --dry-run
  ./scripts/bump_version.sh minor --sync-docs
  ./scripts/bump_version.sh 1.0.0 --sync-docs
  ```

---

## POSIX Crash Diagnostics

During test execution, `mtest` installs `sigaction` handlers (`SA_ONSTACK | SA_RESETHAND`) with a dynamically sized `sigaltstack` for `SIGSEGV`, `SIGABRT`, `SIGFPE`, and `SIGBUS`. On fatal signals, an async-signal-safe handler writes `[CRASH] signal <N> in test: <active_test_and_section>` to `stderr` and re-raises the signal to preserve exit status `128 + sig` and core dumps.

---

## CLI Options & Exit Codes

- `--help`, `--version`
- `--list-tests`, `--list-tests-json`, `--list-suites`
- `--filter=<substr_or_glob>` (`*`, `?`), `--exact=<id>`
- `--tag=<tag>`, `--exclude-tag=<tag>` (repeatable)
- `--reporter=<console|json|junit|tap>`, `--output=<path>`
- `--color=<auto|always|never>` (honors `NO_COLOR`, `TERM=dumb`, file redirection, and `isatty`)
- `--shuffle`, `--seed=<u64>` (implies `--shuffle`), `--fail-fast`, `--ctest-skip-exit`
- `-v` / `--verbose`, `-q` / `--quiet`

**Exit codes**:
- `0`: All executed tests passed (or skipped without `--ctest-skip-exit`)
- `1`: One or more tests failed
- `2`: Invalid CLI flag or unreadable/unwritable `--output` path
- `77`: All executed tests skipped when `--ctest-skip-exit` is passed

---

## Repository Layout

- [VERSION](https://github.com/Dharmik-afk/Mtest/blob/main/VERSION): Canonical `MAJOR.MINOR.PATCH` version source of truth
- [CMakeLists.txt](https://github.com/Dharmik-afk/Mtest/blob/main/CMakeLists.txt): Top-level CMake 4.5+ build, version validation, toolchain validation, and install/export rules
- [cmake/](https://github.com/Dharmik-afk/Mtest/tree/main/cmake): `MtestDiscovery.cmake`, `MtestDiscoverScript.cmake`, `MtestHelpers.cmake`, `mtestConfig.cmake.in`
- [include/mtest/](https://github.com/Dharmik-afk/Mtest/tree/main/include/mtest): Pure macro header (`macros.hpp`) and generated version macro header template (`version.hpp.in`)
- [scripts/](https://github.com/Dharmik-afk/Mtest/tree/main/scripts): Version bump helper (`bump_version.sh`)
- [src/](https://github.com/Dharmik-afk/Mtest/tree/main/src): Module interface `mtest`, partitions (`:version` via `mtest-version.cppm.in`, `:types`, `:format`, `:context`, `:matchers`, `:expr`, `:assertions`, `:registry`, `:reporters`, `:runner`), private POSIX layer (`:platform` + `mtest-platform_posix.cpp`), implementation units, and `mtest_main.cpp`
- [tests/](https://github.com/Dharmik-afk/Mtest/tree/main/tests): Self-tests, negative-compile test (`run_compile_fail.cmake`), diagnostics/reporter verification (`run_failure_modes.cmake`), and macro opt-out tests
- [examples/](https://github.com/Dharmik-afk/Mtest/tree/main/examples): Feature-split standalone out-of-tree `find_package(mtest)` consumer examples (`assertions/`, `suites_and_hooks/`, `fixtures/`, `sections/`, `parameterized/`, `typed/`, `constexpr/`, `matchers/`) with an umbrella `CMakeLists.txt` and [examples/README.md](https://github.com/Dharmik-afk/Mtest/blob/main/examples/README.md)
- [LICENSE](https://github.com/Dharmik-afk/Mtest/blob/main/LICENSE): MIT License
