# AGENTS.md

Guidance for AI coding agents working in the **Mtest (`mtest`)** repository.

## Project Overview

`mtest` is a POSIX-first **C++23 module testing library** designed natively for **CMake 4.5+** (`import std;` and `FILE_SET CXX_MODULES`).

It uses a strict **hybrid module + pure macro header** architecture:
- **`src/mtest.cppm`** (`export module mtest;`) and its `export module mtest:*` partitions provide all C++ types, assertions, matchers, section tracking, registry, reporters, and CLI runner.
- **`include/mtest/macros.hpp`** contains pure preprocessor `#define` macros only.
- **`src/mtest-platform_posix.cpp`** isolates all POSIX headers and syscalls inside a private module implementation unit (`module mtest;`).

---

## Build & Verification Commands

All builds require **CMake 4.5+** and a **Ninja** generator (`Ninja` or `Ninja Multi-Config`) on POSIX (`Clang >= 18.1.2`, Linux `GCC >= 15`, or macOS `GCC >= 16`).

```bash
# Configure, build, and run the full CTest suite
cmake -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++
cmake --build build
ctest --test-dir build --output-on-failure

# Verify package installation and out-of-tree find_package(mtest) consumer build
cmake --install build --prefix build/install_prefix
cmake -S examples -B build/example_build -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_PREFIX_PATH="$PWD/build/install_prefix"
cmake --build build/example_build
ctest --test-dir build/example_build --output-on-failure
```

Useful direct CLI checks:
```bash
./build/tests/mtest_unit_tests --list-tests-json
./build/tests/mtest_unit_tests --reporter=junit --output=build/report.xml
./build/tests/mtest_unit_tests --reporter=json
./build/tests/mtest_unit_tests --reporter=tap --shuffle --seed=42
```

---

## Complete Repository File Map

### Root & Documentation
- **`.gitignore`** — Excludes build directories (`build/`, `cmake-build-*/`, `install_prefix/`) and editor/tooling caches.
- **`CMakeLists.txt`** — Top-level CMake 4.5+ build: Ninja/POSIX toolchain checks, `if(PROJECT_IS_TOP_LEVEL)` guards, `mtest` and `mtest_main` targets (`FILE_SET CXX_MODULES` + `HEADERS`), and `MTEST_INSTALL` export/install rules.
- **`LICENSE`** — MIT License for the repository.
- **`README.md`** — End-user documentation covering requirements, `find_package`/`FetchContent` CMake integration, hybrid/GMF/pure-module usage, matchers, `constexpr`/parameterized/typed tests, POSIX crash diagnostics, and CLI options.
- **`AGENTS.md`** — Agent instructions, file inventory, module DAG, build/test commands, and architectural invariants.

### CMake Modules & Packaging (`cmake/`)
- **`cmake/MtestDiscovery.cmake`** — Implements `mtest_discover_tests(...)`, writing per-config discovery configs (`*_discover_cfg_$<CONFIG>.cmake`) and guarded `TEST_INCLUDE_FILES` wrappers (`*_include_$<CONFIG>.cmake` with `*_NOT_BUILT` fallback), supporting `POST_BUILD` and `PRE_TEST`.
- **`cmake/MtestDiscoverScript.cmake`** — Script executed during discovery with `-DCONFIG_FILE=...`: runs `<exe> --list-tests-json`, parses test metadata via `string(JSON ...)`, and writes positional `add_test(...)` + `LABELS` + `SKIP_RETURN_CODE 77` entries into `*_tests_$<CONFIG>.cmake`.
- **`cmake/MtestHelpers.cmake`** — Implements `mtest_add_test_executable(...)`: sets `cxx_std_23` / `CXX_EXTENSIONS OFF` / `CXX_SCAN_FOR_MODULES ON`, attaches `MODULE_SOURCES`, links `mtest::main` + `mtest::mtest` (or `mtest::mtest` with `NO_MAIN`), and wires `mtest_discover_tests(...)`.
- **`cmake/mtestConfig.cmake.in`** — Package configuration template expanded to `mtestConfig.cmake`, loading `mtestTargets.cmake`, `MtestDiscovery.cmake`, and `MtestHelpers.cmake` for `find_package(mtest)` consumers.

### Public Macro Header (`include/mtest/`)
- **`include/mtest/macros.hpp`** — Pure preprocessor `#define` header (zero `#include`s, zero C++ declarations, zero `std::` identifiers) providing `MTEST_*` suite, test, fixture, section, constexpr, parameterized, typed, and assertion macros plus opt-in `MTEST_SHORT_MACROS`.

### C++23 Module Interfaces & Implementation Units (`src/`)

Keep the public partition import graph **strictly acyclic**:

- **`src/mtest-types.cppm`** (`:types`) — Re-exports `source_location`, `string_view`, `size_t`; defines enums (`test_status`, `failure_kind`, `reporter_kind`, `color_mode`), non-`std::exception` control-flow unwind types (`abort_test_exception`, `skip_test_exception`), and metadata/result/option structs.
- **`src/mtest-format.cppm`** (`:format`) — Implements `stringify()` (primitives, escaped strings, `optional`, `expected`, `variant`, bounded ranges, tuples, enums, `std::formattable`, pointers), dual Clang/GCC `constexpr type_name<T>()`, and JSON/XML/ANSI helpers *(imports `:types`)*.
- **`src/mtest-context.cppm`** (`:context`) — Implements thread-local `test_context`, Catch2-style persistent `section_node` tree, `section_guard`, `mtest::section()`, `mtest::info()`, and the `g_section_observer` hook *(imports `:types`)*.
- **`src/mtest-matchers.cppm`** (`:matchers`) — Defines `matcher<M, T>` concept, comparison/predicate/string/range/`optional`/`expected` matchers, and variadic `all_of`/`any_of`/`not_` combinators *(imports `:types`, `:format`)*.
- **`src/mtest-expr.cppm`** (`:expr`) — Binary expression decomposer (`expr_lhs`, `expr_lhs_ref<T>`, `expr_result`) preserving short-circuit `&&`/`||`, supporting single-operand bool checks, and rejecting unparenthesized `&`/`|`/`^` via C++23 `static_assert(false, ...)` *(imports `:types`, `:format`)*.
- **`src/mtest-assertions.cppm`** (`:assertions`) — Exports `expect*`, `require*`, `expect_that`/`require_that`, exception assertions (`expect_throws`/`expect_any_throw`/`expect_no_throw`), `fail`/`fatal_fail`/`skip`, `record_assertion*` overloads, and `if consteval` `constexpr_expect*` calling `constexpr_assertion_failed()` *(imports `:types`, `:format`, `:context`, `:expr`, `:matchers`)*.
- **`src/mtest-registry.cppm`** (`:registry`) — Implements Meyers singleton `registry`, `unique_task` type-erased callable, `suite`/`suite_builder` lifecycle hooks, `suite_fallback::mtest_active_suite()`, `type_list`, `make_params`, `parameterized`, `typed`, `constexpr_test`, and `auto_registrar` *(imports `:types`, `:format`, `:assertions`)*.
- **`src/mtest-reporters.cppm`** (`:reporters`) — Declares the abstract `reporter` interface, `make_reporter`, and test/suite list emitters *(imports `:types`)*.
- **`src/mtest-runner.cppm`** (`:runner`) — Declares `parse_args` and `run_all` entry points *(imports `:types`)*.
- **`src/mtest.cppm`** (`export module mtest;`) — Primary module interface re-exporting `:types` through `:runner`.

Private internal partition and implementation units (never listed in `PUBLIC FILE_SET CXX_MODULES`):
- **`src/mtest-platform.cppm`** (`module mtest:platform;`) — Internal partition in `PRIVATE FILE_SET mtest_internal_modules` declaring OS helpers (`stdout_is_tty`, env/TERM checks, crash handler lifecycle, active crash context).
- **`src/mtest-platform_posix.cpp`** (`module mtest;`) — Private POSIX unit (`<signal.h>`, `<unistd.h>`) implementing `isatty`/`NO_COLOR`/`TERM=dumb` detection, dynamic `SIGSTKSZ` `sigaltstack`, and async-signal-safe `sigaction` crash diagnostics (`SIGSEGV`, `SIGABRT`, `SIGFPE`, `SIGBUS`).
- **`src/mtest-reporters_impl.cpp`** (`module mtest;`) — Implements `console_reporter`, `json_reporter`, `junit_reporter`, `tap_reporter`, color resolution, and list emitters.
- **`src/mtest-runner_impl.cpp`** (`module mtest;`) — Implements CLI option parsing, wildcard/tag filtering, `--shuffle`/`--seed`, `--output`, `--fail-fast`, `run_single_test` boundary, section replay loop, suite hooks, and crash handler guard.
- **`src/mtest_main.cpp`** — Entry point for `mtest::main` defining `int main(int argc, char** argv)` calling `mtest::run_all(argc, argv)`.

### Self-Test Suite (`tests/`)
- **`tests/CMakeLists.txt`** — Configures `mtest_unit_tests`, `mtest_failure_modes`, `mtest_diagnostics::failure_modes_and_reporters`, `mtest_compile_fail_constexpr` (`EXCLUDE_FROM_ALL`), and `mtest_compile_fail::constexpr_assertion_failed`.
- **`tests/sample_math.cppm`** — Sample C++23 module under test (`export module sample_math;`) providing `safe_div`, `add`, `factorial`, `point`, and `divide_by_zero_error`.
- **`tests/test_module_api.cpp`** — Tests pure macro-free `import mtest;` API (`mtest::suite`, suite hooks, `expect*`/`require*`, exceptions, skips).
- **`tests/test_macros.cpp`** — Tests hybrid `<mtest/macros.hpp>` + `import mtest;` explicitly without `import std;` (lexical/nested suites, expression decomposition, bitwise parens, fixtures, exceptions).
- **`tests/test_sections_fixtures.cpp`** — Tests opt-in `MTEST_SHORT_MACROS`, nested `SECTION` state isolation, functional `mtest::section`, and `after_all` leaf-visit verification.
- **`tests/test_constexpr.cpp`** — Tests `static_assert` checks on `mtest::type_name<T>()`, `MTEST_CONSTEXPR_TEST` (including transient `constexpr std::vector`/`std::string`), `MTEST_CONSTEXPR_EXPECT*`, and NTTP `mtest::constexpr_test<Fn>`.
- **`tests/test_parameterized.cpp`** — Tests `MTEST_PARAMETERIZED`, `MTEST_TYPED`, `MTEST_TYPED_LIST`, and pure-module `parameterized`/`typed` overloads.
- **`tests/test_matchers.cpp`** — Tests built-in matchers, `all_of`/`any_of`/`not_` combinators, custom matchers, and `std::formatter` integration with `mtest::stringify`.
- **`tests/test_gmf_module.cppm`** — Tests `<mtest/macros.hpp>` placed inside the Global Module Fragment (`module;`) of a named C++23 module (`export module test_gmf_module;`).
- **`tests/test_failure_modes.cpp`** — Standalone non-discovered executable (`NO_MAIN`, `NO_DISCOVER`) exercising failing `EXPECT`/`REQUIRE`, missing/uncaught exceptions, `--ctest-skip-exit`, invalid CLI flags, and `std::abort()` crash signals.
- **`tests/run_failure_modes.cmake`** — CTest driver script verifying exit codes (`1`, `2`, `77`), failure output diagnostics, `[CRASH]` stderr reporting, `--fail-fast`, and JSON/JUnit/TAP/`--shuffle` reporters.
- **`tests/compile_fail/constexpr_fail.cpp`** — Negative compile fixture intentionally failing `MTEST_CONSTEXPR_EXPECT_EQ(1 + 1, 3)`.
- **`tests/run_compile_fail.cmake`** — CTest driver script building `mtest_compile_fail_constexpr` and asserting build failure matching `"constexpr_assertion_failed"`.

### Out-of-Tree Consumer Example (`examples/`)
- **`examples/CMakeLists.txt`** — Standalone consumer build verifying installed `find_package(mtest CONFIG REQUIRED)` and `mtest_add_test_executable`.
- **`examples/calc.cppm`** — Example C++23 module (`export module calc;`) consumed by `calc_tests`.
- **`examples/calc_test.cpp`** — Example consumer test executable exercising suites, `constexpr_test`, matchers, and exception assertions against installed `mtest`.

---

## Critical Architectural Invariants

Do **not** break these rules when making changes:

1. **Pure `import std;` in all `.cppm` files**: Never add `#include <...>` headers (standard or POSIX) to any `.cppm` module file. Isolate OS/POSIX APIs strictly inside `src/mtest-platform_posix.cpp`.
2. **No `PUBLIC` -> `PRIVATE` module dependencies**: Never `import :platform;` from any `PUBLIC` `.cppm` interface unit. Only `PRIVATE` `.cpp` implementation units (`module mtest;`) may import `:platform`.
3. **Pure preprocessor `<mtest/macros.hpp>`**:
   - Zero `#include` directives, zero C++ declarations, and zero `std::` identifiers inside `include/mtest/macros.hpp`.
   - Every type, function, or helper referenced by a macro expansion (e.g., `::mtest::string_view`, `::mtest::size_t`, `::mtest::source_location`, `::mtest::detail::make_params`, `::mtest::detail::make_test_options`) must be exported from `mtest` and qualified with `::mtest::` or `::mtest::detail::` so tests compile even without `import std;` in the consumer TU.
   - Use `__COUNTER__` passed once into an `*_IMPL(id, ...)` helper macro so multiple expansions on one line or inside user wrapper macros never collide.
4. **Lexical suite scoping**: `MTEST_SUITE_BEGIN` / `MTEST_SUITE_END` rely on namespace-scoped `mtest_active_suite()` lookup (`::mtest::detail::suite_fallback`). Do not reintroduce mutable global suite stacks.
5. **Strict C++23 compliance (`cxx_std_23`, `CXX_EXTENSIONS OFF`)**: Do not use C++26 features (e.g., use C++23 `static_assert(false, ...)` in template operators rather than `= delete("reason")`).
6. **`consteval` / `constexpr` portability**:
   - Keep `mtest::type_name<T>()` `constexpr` (not `consteval`) to avoid cross-module unresolved symbol references on runtime code paths, and maintain both Clang (`[T = ...]`) and GCC (`[with T = ...]`) parser branches.
   - Keep `constexpr_expect` / `constexpr_expect_eq` calling `detail::constexpr_assertion_failed()` inside `if consteval` without referencing `stringify` on the compile-time path; the negative compile test asserts the compiler diagnostic contains `"constexpr_assertion_failed"`.
   - Keep `constexpr_test` executing `Fn{}()` inside `consteval verify_consteval<Fn>()` (by type) or `verify_consteval_nttp<Fn>()` (by NTTP).
7. **Control-flow & async-signal safety**:
   - `abort_test_exception` and `skip_test_exception` must **not** inherit from `std::exception` (so `expect_throws<std::exception>` never intercepts `REQUIRE` / `SKIP`).
   - Signal handlers in `src/mtest-platform_posix.cpp` must call only async-signal-safe primitives (`::write(STDERR_FILENO, ...)` + `::raise(sig)`), reading only from pre-formatted static buffers, and allocating `sigaltstack` dynamically with `SIGSTKSZ`.
   - Preserve the `run_single_test(...)` boundary in `src/mtest-runner_impl.cpp` for future `fork()`/`waitpid()` isolation.

---

## CMake & CTest Rules

- Guard all global CMake state (`CMAKE_CXX_STANDARD`, `CMAKE_CXX_EXTENSIONS`, `CMAKE_CXX_SCAN_FOR_MODULES`, `include(CTest)`) with `if(PROJECT_IS_TOP_LEVEL)`.
- Inside `TEST_INCLUDE_FILES` (`cmake/MtestDiscovery.cmake`, `cmake/MtestDiscoverScript.cmake`), CTest requires positional `add_test("<name>" "<exe>" ...)` syntax—never `add_test(NAME ... COMMAND ...)`.
- Keep per-config discovery files (`${target}_tests_$<CONFIG>.cmake`, `${target}_include_$<CONFIG>.cmake`, `${target}_discover_cfg_$<CONFIG>.cmake`) and the `*_NOT_BUILT` fallback guard intact.
- Keep `mtest_add_test_executable` linking both `mtest::main` and `mtest::mtest` directly so `find_package(mtest)` consumers synthesize `mtest` module BMIs.
- When modifying assertions, CLI options, reporters, or discovery, keep `tests/run_failure_modes.cmake` and `tests/run_compile_fail.cmake` passing and update tests accordingly.
