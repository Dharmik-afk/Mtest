# mtest

**mtest** is a POSIX-first C++23 module testing library built natively for **CMake 4.5+** (`import std;` and `FILE_SET CXX_MODULES`).

It uses a **hybrid module + pure macro header** architecture:
- **`export module mtest;`** exports all runtime types, functional assertions, matchers, section state machines, suites, parameterized/typed/compile-time runners, reporters, and the CLI runner using `import std;` strictly in every module interface.
- **`<mtest/macros.hpp>`** exposes preprocessor `#define` macros only—containing zero `#include` directives, zero C++ declarations, and zero `std::` identifiers—so consumers can write ergonomic test suites even without `import std;`.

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

To install `mtest` and build the standalone consumer example under `examples/`:

```bash
cmake --install build --prefix build/install_prefix
cmake -S examples -B build/example_build -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_PREFIX_PATH="$PWD/build/install_prefix"
cmake --build build/example_build
ctest --test-dir build/example_build --output-on-failure
```

### Build Options

| Option | Default | Description |
|---|---|---|
| `MTEST_BUILD_TESTS` | `${PROJECT_IS_TOP_LEVEL}` | Build the `tests/` suite (`mtest_unit_tests`, `mtest_failure_modes`, negative-compile check) |
| `MTEST_INSTALL` | `${PROJECT_IS_TOP_LEVEL}` | Install targets, C++23 module files, headers, and CMake config/discovery scripts |

---

## CMake Integration

### Installed Package (`find_package`)

`find_package(mtest CONFIG REQUIRED)` provides `mtest::mtest`, `mtest::main`, `mtest_add_test_executable(...)`, and `mtest_discover_tests(...)`:

```cmake
cmake_minimum_required(VERSION 4.5)
project(my_project LANGUAGES CXX)

include(CTest)
find_package(mtest CONFIG REQUIRED)

mtest_add_test_executable(my_tests
    SOURCES my_tests.cpp
    LIBS my_module_lib
)
```

Or configure the executable manually:

```cmake
add_executable(my_tests my_tests.cpp)
target_link_libraries(my_tests PRIVATE mtest::main mtest::mtest my_module_lib)
target_compile_features(my_tests PRIVATE cxx_std_23)
set_target_properties(my_tests PROPERTIES CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES ON)

mtest_discover_tests(my_tests)
```

> **Note**: When linking manually without `mtest_add_test_executable`, list `mtest::mtest` directly alongside `mtest::main` so CMake 4.5+ synthesizes the imported `mtest` module BMIs for your test target.

### `FetchContent`

Global CMake mutations (`CMAKE_CXX_STANDARD`, `CMAKE_CXX_EXTENSIONS`, `CMAKE_CXX_SCAN_FOR_MODULES`, `include(CTest)`) are guarded behind `if(PROJECT_IS_TOP_LEVEL)`, so `FetchContent` / `add_subdirectory` never overrides a parent project's toolchain settings:

```cmake
include(FetchContent)
FetchContent_Declare(
    mtest
    GIT_REPOSITORY https://github.com/your-org/mtest.git
    GIT_TAG        v0.1.0
)
FetchContent_MakeAvailable(mtest)

mtest_add_test_executable(my_tests SOURCES my_tests.cpp)
```

> **Shared-library note (`BUILD_SHARED_LIBS=ON`)**: `mtest` and `mtest_main` are static libraries using a Meyers singleton registry (`mtest::detail::registry::instance()`). Register tests in executables or static/object libraries linked into the test executable; do not link static `mtest` separately into both a `.so` and the executable.

### CMake Helper Reference

- **`mtest_add_test_executable(target [NO_MAIN] [NO_DISCOVER] [SOURCES ...] [MODULE_SOURCES ...] [LIBS ...] [WORKING_DIRECTORY dir] [TEST_PREFIX p] [TEST_SUFFIX s] [DISCOVERY_MODE POST_BUILD|PRE_TEST] [EXTRA_ARGS ...] [PROPERTIES k v ...])`**
  Creates a C++23 module-scanning executable, attaches any `MODULE_SOURCES` as `FILE_SET CXX_MODULES`, links `mtest::main` + `mtest::mtest` (or only `mtest::mtest` with `NO_MAIN`), and calls `mtest_discover_tests` unless `NO_DISCOVER` is specified.
- **`mtest_discover_tests(target [TEST_PREFIX p] [TEST_SUFFIX s] [WORKING_DIRECTORY dir] [DISCOVERY_TIMEOUT sec] [DISCOVERY_MODE POST_BUILD|PRE_TEST] [EXTRA_ARGS ...] [PROPERTIES k v ...])`**
  Queries `<target> --list-tests-json` and emits per-config CTest registrations into `<target>_tests_$<CONFIG>.cmake`, wrapped by a guarded `<target>_include_$<CONFIG>.cmake` file in `TEST_INCLUDE_FILES`. Sets `SKIP_RETURN_CODE 77` and maps test suites/tags to CTest `LABELS`.

---

## Usage Guide

### 1. Hybrid Macro + Module Usage (`.cpp`)

`<mtest/macros.hpp>` works before or after `import mtest;` and does **not** require `import std;` in the test file:

```cpp
import mtest;
#include <mtest/macros.hpp>

struct math_fixture {
    int base = 10;
};

MTEST_SUITE_BEGIN("arithmetic")

MTEST_CASE("expression decomposition", "[smoke][math]") {
    int a = 3;
    int b = 4;
    MTEST_EXPECT(a + 1 == b);
    MTEST_EXPECT(a < b);
    MTEST_EXPECT_FALSE(a == b);
    MTEST_REQUIRE_EQ(a * b, 12);
}

MTEST_FIXTURE(math_fixture, "fixture inheritance") {
    MTEST_INFO("mutating fixture base");
    base += 5;
    MTEST_EXPECT_EQ(base, 15);
}

MTEST_SUITE_END()
```

Optional short macro aliases (`SUITE_BEGIN`, `SUITE_END`, `TEST_CASE`, `TEST_FIXTURE`, `SECTION`, `EXPECT`, `REQUIRE`, `EXPECT_EQ`, etc.) are available by defining `MTEST_SHORT_MACROS` before including `<mtest/macros.hpp>`:

```cpp
import mtest;
#define MTEST_SHORT_MACROS
#include <mtest/macros.hpp>
```

> **Bitwise operators in `MTEST_EXPECT` / `MTEST_REQUIRE`**: Because C++ `<=` binds tighter than `&`, `|`, and `^`, unparenthesized bitwise expressions are rejected at compile time with `static_assert`. Parenthesize them explicitly: `MTEST_EXPECT((flags & mask) != 0);`.

### 2. Tests Inside C++23 Module Units (`.cppm`)

When placing tests inside a named module unit, include `<mtest/macros.hpp>` inside the **Global Module Fragment** (`module;`) before `export module`:

```cpp
module;
#include <mtest/macros.hpp>

export module my_module_tests;
import mtest;

MTEST_CASE("inside named module") {
    MTEST_EXPECT(6 * 7 == 42);
}
```

### 3. Pure Macro-Free Module API

```cpp
import mtest;
import std;

const mtest::suite math_suite("math", [](mtest::suite_builder& s) {
    s.before_each([] { /* per-test setup */ });
    s.after_each([] { /* per-test teardown */ });

    s.test("addition", [] {
        mtest::expect_eq(1 + 2, 3);
        mtest::require_ne(1 + 2, 4);
        mtest::expect_throws<std::runtime_error>([] { throw std::runtime_error("err"); });
    }, {.tags = {"smoke"}});
});
```

### 4. Nested Sections

Both `MTEST_SECTION("...")` and functional `mtest::section("...", [&] { ... })` isolate local state per leaf path (Catch2-style re-execution):

```cpp
import mtest;
import std;
#include <mtest/macros.hpp>

MTEST_CASE("vector sections") {
    std::vector<int> v{1, 2};
    MTEST_SECTION("push_back") {
        v.push_back(3);
        MTEST_EXPECT_EQ(v.size(), 3uz);
    }
    MTEST_SECTION("clear") {
        v.clear();
        MTEST_EXPECT(v.empty());
    }
}
```

### 5. Compile-Time (`constexpr`) Tests

`MTEST_CONSTEXPR_TEST` and `mtest::constexpr_test` evaluate stateless/NTTP callables at compile time (`consteval`) **and** execute them at runtime for CTest reporting. Failing `MTEST_CONSTEXPR_EXPECT` / `MTEST_CONSTEXPR_EXPECT_EQ` fails compilation via `mtest::detail::constexpr_assertion_failed()`:

```cpp
import mtest;
import std;
#include <mtest/macros.hpp>

MTEST_CONSTEXPR_TEST("compile-time vector", []() constexpr {
    std::vector<int> v{1, 2, 3};
    MTEST_CONSTEXPR_EXPECT_EQ(v.size(), 3uz);
});

// Pure module NTTP overload inside a suite setup:
const mtest::suite constexpr_suite("compile_time", [](mtest::suite_builder& s) {
    s.constexpr_test<[]() constexpr {
        mtest::constexpr_expect(mtest::type_name<int>() == "int");
    }>("nttp check");
});
```

### 6. Parameterized & Type-Driven Tests

```cpp
import mtest;
import std;
#include <mtest/macros.hpp>

using numeric_types = mtest::type_list<int, long, float, double>;

MTEST_PARAMETERIZED("positive integers", int n, 1, 2, 3, 5) {
    MTEST_EXPECT(n > 0);
}

MTEST_TYPED("zero initialized", T, int, unsigned, double) {
    MTEST_EXPECT_EQ(T{}, T{0});
}

MTEST_TYPED_LIST("arithmetic", T, numeric_types) {
    MTEST_EXPECT(std::is_arithmetic_v<T>);
}
```

In the pure module API, `mtest::parameterized(name, container_or_tuples, fn)` also supports `std::apply`-style tuple unpacking (`[](int a, int b, int sum) { ... }`).

### 7. Matchers & Formatting

Built-in matchers (`mtest::`):
- **Comparisons & Predicates**: `eq`, `ne`, `lt`, `le`, `gt`, `ge`, `near(target, tol)`, `is_true`, `is_false`, `is_null`, `not_null`
- **Strings & Ranges**: `contains`, `starts_with`, `ends_with`, `size_is`, `is_empty`, `each(matcher)`
- **Optional & Expected**: `has_value()`, `has_value(matcher)`, `has_error()`, `has_error(matcher)`
- **Combinators**: `all_of(...)`, `any_of(...)`, `not_(...)`

Custom types with a `std::formatter<T>` specialization are automatically formatted by `mtest::stringify(val)`. Custom matchers satisfy the `mtest::matcher<M, T>` concept (`match(const T&)` + `describe()`, with optional `describe_mismatch(const T&)`).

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

- [CMakeLists.txt](CMakeLists.txt): Top-level CMake 4.5+ build, toolchain validation, and install/export rules
- [cmake/](cmake/): `MtestDiscovery.cmake`, `MtestDiscoverScript.cmake`, `MtestHelpers.cmake`, `mtestConfig.cmake.in`
- [include/mtest/macros.hpp](include/mtest/macros.hpp): Pure macro header
- [src/](src/): Module interface `mtest`, partitions (`:types`, `:format`, `:context`, `:matchers`, `:expr`, `:assertions`, `:registry`, `:reporters`, `:runner`), private POSIX layer (`:platform` + `mtest-platform_posix.cpp`), implementation units, and `mtest_main.cpp`
- [tests/](tests/): Self-tests, negative-compile test (`run_compile_fail.cmake`), and diagnostics/reporter verification (`run_failure_modes.cmake`)
- [examples/](examples/): Standalone out-of-tree `find_package(mtest)` consumer example
- [LICENSE](LICENSE): MIT License

---

## License

Licensed under the [MIT License](LICENSE).
