# AGENTS.md

Guidance for AI coding agents working in the **Mtest (`mtest`)** repository.

## Project Overview

`mtest` (v0.1.0) is a POSIX-first **C++23 module testing library** designed natively for **CMake 4.5+** (`import std;` and `FILE_SET CXX_MODULES`).

It uses a strict **hybrid module + pure macro header** architecture supporting three consumer patterns:
- **Pure macro-free C++23 module API** (`import mtest;`): Zero-boilerplate registration (`mtest::Suite`, `mtest::Tests`, `mtest::test`, `mtest::constexpr_test`, `mtest::parameterized`, `mtest::typed`), matchers, sections, and `constexpr`-capable `expect*`/`require*` assertions.
- **Hybrid module + pure macro header** (`import mtest;` + `#include <mtest/macros.hpp>`): Pure preprocessor `#define` macros with short unprefixed aliases (`TEST`, `EXPECT`, `REQUIRE`, `SECTION`, `SUITE_BEGIN`, etc.) enabled by default (`MTEST_NO_SHORT_MACROS` to opt out). Compiles in consumer TUs even without `import std;`.
- **Named module Global Module Fragment (GMF)**: Including `<mtest/macros.hpp>` inside `module;` before `export module ...;` and `import mtest;`.
- **`src/mtest-platform_posix.cpp`** isolates all POSIX headers and syscalls inside a private module implementation unit (`module mtest;`).

---

## Architecture & Execution Model

### Public & Internal Module Dependency Graph

```text
export module mtest; (src/mtest.cppm)
 ├── :version                                                      (generated from src/mtest-version.cppm.in)
 ├── :types                                                        (src/mtest-types.cppm)
 ├── :format     ──▶ :types, :version                              (src/mtest-format.cppm)
 ├── :context    ──▶ :types                                        (src/mtest-context.cppm)
 ├── :matchers   ──▶ :types, :format                               (src/mtest-matchers.cppm)
 ├── :expr       ──▶ :types, :format                               (src/mtest-expr.cppm)
 ├── :assertions ──▶ :types, :format, :context, :expr, :matchers   (src/mtest-assertions.cppm)
 ├── :registry   ──▶ :types, :format, :assertions                  (src/mtest-registry.cppm)
 ├── :reporters  ──▶ :types                                        (src/mtest-reporters.cppm)
 └── :runner     ──▶ :types                                        (src/mtest-runner.cppm)

Private implementation units (`module mtest;`) ──▶ :platform (`module mtest:platform;`, PRIVATE)
 ├── src/mtest-platform_posix.cpp
 ├── src/mtest-reporters_impl.cpp
 └── src/mtest-runner_impl.cpp
```

### Registration & Scoping Model
1. **Singleton Registry (`src/mtest-registry.cppm`)**: Static-initialization helpers register `SuiteRecord` nodes and `TestEntry` items (`UniqueTask` type-erased callables) into `mtest::detail::Registry::instance()`. Duplicate test IDs (`suite::name`) are automatically disambiguated (`" #2"`, `" #3"`).
2. **Suite Inheritance**: Nested suites inherit parent name prefixes (`parent::child`), deduplicated tags, and skip flags/reasons via `SuiteRecord::parent_index`.
3. **Dual Scoping Mechanisms**:
   - *Module API*: `mtest::Suite` and `mtest::Tests` push onto `Registry::active_suite_stack_` via `SuiteScope` while running their setup lambda.
   - *Macros*: `MTEST_SUITE_BEGIN` opens a numbered namespace defining `mtest_active_suite_id()` / `mtest_active_suite()`, shadowing `mtest::detail::suite_fallback` for nested `AutoRegistrar` / `HookRegistrar` expansions.

### Assertions, Sections & `constexpr` Checks
- **Expression Decomposition (`src/mtest-expr.cppm`)**: `EXPECT(...)` / `REQUIRE(...)` expand to `ExprLhs{} <= expr`, returning `ExprLhsRef<T>` or `ExprResult` so comparison operands are formatted on failure while preserving short-circuit `&&`/`||` and single-operand boolean checks. Unparenthesized `&`, `|`, and `^` fail at compile time via C++23 `static_assert(false, ...)`.
- **Control-Flow Exceptions (`src/mtest-types.cppm`)**: `AbortTestException` (`REQUIRE`/`FATAL`) and `SkipTestException` (`SKIP`) intentionally do **not** inherit from `std::exception` so `expect_throws<std::exception>` never intercepts test control flow.
- **Compile-Time Evaluation (`src/mtest-assertions.cppm`)**: Inside `if consteval`, failing assertions invoke the non-`constexpr` sentinel `detail::constexpr_assertion_failed()`, which triggers a compile error during `consteval verify_consteval<Fn>()` inside `constexpr_test` / `CONSTEXPR_TEST`.
- **Sections (`src/mtest-context.cppm`)**: `TestContext` builds a persistent tree of `SectionNode`s and replays the test body across passes (`begin_pass()` / `end_pass()`), executing one uncompleted leaf path per pass to isolate local state without re-allocating separate tests.

### Test Runner, Lifecycle Hooks & Exit Codes (`src/mtest-runner_impl.cpp`)
1. `parse_args` parses CLI flags (exact ID, substring/glob `*`/`?` filters, repeatable `--tag`/`--exclude-tag`, `--reporter=console|json|junit|tap`, `--output`, `--color=auto|always|never`, `--shuffle`/`--seed` via `std::mt19937_64`, `--fail-fast`, `--ctest-skip-exit`, `-v`/`-q`).
2. `run_all` installs `CrashHandlerGuard`, pre-computes `suite_remaining_active` counts per suite in the ancestor chain of each non-skipped selected test, and iterates selected entries:
   - **`before_all`**: Runs top-down once per suite before its first active test; failures propagate to descendant tests via `suite_before_all_error`.
   - **`run_single_test` loop**: For each section pass, runs `before_each` hooks top-down, executes the test body inside `ActiveContextScope`, and runs `after_each` hooks bottom-up (unless skipped).
   - **`after_all`**: Runs bottom-up when `suite_remaining_active[sidx]` reaches `0`.
3. **Exit Codes**: `0` (all passed, or skipped without `--ctest-skip-exit`), `1` (any failure), `2` (invalid CLI option or `--output` open error), `77` (`--ctest-skip-exit` when all executed tests were skipped).

### POSIX Crash Diagnostics (`src/mtest-platform_posix.cpp`)
- `CrashHandlerGuard` registers `sigaction` (`SA_ONSTACK | SA_RESETHAND`) with a dynamically allocated `sigaltstack` (`max(SIGSTKSZ, 64 KiB)`) for `SIGSEGV`, `SIGABRT`, `SIGFPE`, and `SIGBUS`.
- `g_section_observer` updates a pre-formatted static 256-byte buffer (`g_active_test`, length guarded by `volatile sig_atomic_t`) via `set_active_crash_context`. On fatal signal, `crash_signal_handler` writes `[CRASH] signal <N> in test: <id>` via async-signal-safe `::write(STDERR_FILENO, ...)` and re-raises with `::raise(sig)`.

### CMake & CTest Discovery Pipeline (`cmake/`)
- `mtest_add_test` (`MtestHelpers.cmake`) auto-classifies `.cppm`/`.ixx`/`.mpp`/`.mxx` sources into `FILE_SET CXX_MODULES`, sets `cxx_std_23` / `CXX_EXTENSIONS OFF` / `CXX_SCAN_FOR_MODULES ON`, links `mtest::main` + `mtest::mtest`, and calls `mtest_discover_tests`.
- `mtest_discover_tests` (`MtestDiscovery.cmake`) writes per-config `*_discover_cfg_$<CONFIG>.cmake` and `*_include_$<CONFIG>.cmake` (registered in `TEST_INCLUDE_FILES`). At `POST_BUILD` (default) or `PRE_TEST`, `MtestDiscoverScript.cmake` runs `<exe> --list-tests-json` (15 s default timeout), parses JSON via `string(JSON ...)`, and emits positional `add_test("<name>" "<exe>" "--exact=<id>" "--ctest-skip-exit" ...)` entries with `SKIP_RETURN_CODE 77` and `LABELS` from suite names and tags.

---

## Build & Verification Commands

All builds require **CMake 4.5+** and a **Ninja** generator (`Ninja` or `Ninja Multi-Config`) on POSIX (`Clang >= 18.1.2`, Linux `GCC >= 15`, or macOS `GCC >= 16`).

```bash
# Configure, build, and run the full CTest suite
cmake -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++
cmake --build build
ctest --test-dir build --output-on-failure

# Verify package installation and all out-of-tree find_package(mtest) consumer examples
cmake --install build --prefix build/install_prefix
cmake -S examples -B build/example_build -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_PREFIX_PATH="$PWD/build/install_prefix"
cmake --build build/example_build
ctest --test-dir build/example_build --output-on-failure

# Or configure and test any single feature example standalone (e.g. matchers)
cmake -S examples/matchers -B build/example_matchers -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_PREFIX_PATH="$PWD/build/install_prefix"
cmake --build build/example_matchers
ctest --test-dir build/example_matchers --output-on-failure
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
- **`VERSION`** — Canonical SemVer `MAJOR.MINOR.PATCH` version file read and validated by `CMakeLists.txt` (tracked via `CMAKE_CONFIGURE_DEPENDS`).
- **`CMakeLists.txt`** — Top-level CMake 4.5+ build: `VERSION` parsing, Ninja/POSIX toolchain checks, `if(PROJECT_IS_TOP_LEVEL)` guards, `mtest` and `mtest_main` targets (`FILE_SET CXX_MODULES` + `HEADERS` including generated version files), and `MTEST_INSTALL` export/install rules (`SemanticVersion` compatibility).
- **`scripts/bump_version.sh`** — POSIX `sh` helper to inspect, increment (`major`/`minor`/`patch`), or set `VERSION` with strict SemVer validation, `--dry-run`, and optional `--sync-docs`.
- **`LICENSE`** — MIT License for the repository.
- **`README.md`** — End-user documentation covering requirements, `find_package`/`FetchContent` CMake integration, pure-module/hybrid/GMF usage, matchers, `constexpr`/parameterized/typed tests, POSIX crash diagnostics, and CLI options.
- **`AGENTS.md`** — Agent instructions, file inventory, module DAG, build/test commands, and architectural invariants.

### CMake Modules & Packaging (`cmake/`)
- **`cmake/MtestDiscovery.cmake`** — Implements `mtest_discover_tests(...)`, writing per-config discovery configs (`*_discover_cfg_$<CONFIG>.cmake`) and guarded `TEST_INCLUDE_FILES` wrappers (`*_include_$<CONFIG>.cmake` with `*_NOT_BUILT` fallback), supporting `POST_BUILD` and `PRE_TEST`.
- **`cmake/MtestDiscoverScript.cmake`** — Script executed during discovery with `-DCONFIG_FILE=...`: runs `<exe> --list-tests-json`, parses test metadata via `string(JSON ...)`, and writes positional `add_test(...)` + `LABELS` + `SKIP_RETURN_CODE 77` entries into `*_tests_$<CONFIG>.cmake`.
- **`cmake/MtestHelpers.cmake`** — Implements `mtest_add_test(...)` (auto-classifying positional `.cppm`/`.ixx`/`.mpp`/`.mxx` module sources vs regular sources, setting `cxx_std_23` / `CXX_EXTENSIONS OFF` / `CXX_SCAN_FOR_MODULES ON`, linking `mtest::main` + `mtest::mtest`, and wiring `mtest_discover_tests(...)`) plus the compatible `mtest_add_test_executable(...)` alias.
- **`cmake/mtestConfig.cmake.in`** — Package configuration template expanded to `mtestConfig.cmake`, loading `mtestTargets.cmake`, `MtestDiscovery.cmake`, and `MtestHelpers.cmake` for `find_package(mtest)` consumers.

### Public Headers (`include/mtest/`)
- **`include/mtest/macros.hpp`** — Pure preprocessor `#define` header (zero `#include`s, zero C++ declarations, zero `std::` identifiers) providing short macros by default (`SUITE_BEGIN`/`SUITE_END`, `TEST`, `FIXTURE`, `SECTION`, `BEFORE_*`/`AFTER_*`, `CONSTEXPR_TEST`, `PARAMETERIZED`, `TYPED`, `EXPECT*`, `REQUIRE*`, `FAIL`, `FATAL`, `SKIP`, `INFO`), `MTEST_*` prefixed equivalents, and `MTEST_NO_SHORT_MACROS` opt-out.
- **`include/mtest/version.hpp.in`** — Pure preprocessor template configured into `<mtest/version.hpp>` providing `MTEST_VERSION_MAJOR`, `MTEST_VERSION_MINOR`, `MTEST_VERSION_PATCH`, `MTEST_VERSION_STRING`, `MTEST_VERSION`, `MTEST_VERSION_ENCODE`, and `MTEST_VERSION_AT_LEAST`.

### C++23 Module Interfaces & Implementation Units (`src/`)

Keep the public partition import graph **strictly acyclic**:

- **`src/mtest-version.cppm.in`** (`:version`, generated to `mtest-version.cppm`) — Exports `Version`, `version()`, `version_major`, `version_minor`, `version_patch`, `version_string`, and `version_at_least()` with `constexpr` SemVer comparison and compatibility helpers.
- **`src/mtest-types.cppm`** (`:types`) — Re-exports `SourceLocation`, `StringView`, `SizeT`; defines enums (`TestStatus`, `FailureKind`, `ReporterKind`, `ColorMode`), non-`std::exception` control-flow unwind types (`AbortTestException`, `SkipTestException`), and metadata/result/option structs.
- **`src/mtest-format.cppm`** (`:format`) — Implements `stringify()` (primitives, escaped strings, `Version`, `optional`, `expected`, `variant`, bounded ranges, tuples, enums, `std::formattable`, pointers), dual Clang/GCC `constexpr type_name<T>()`, and JSON/XML/ANSI helpers *(imports `:types`, `:version`)*.
- **`src/mtest-context.cppm`** (`:context`) — Implements thread-local `TestContext`, Catch2-style persistent `SectionNode` tree, `SectionGuard`, `mtest::section()`, `mtest::info()` (plain `StringView` and `std::format` overloads), and the `g_section_observer` hook *(imports `:types`)*.
- **`src/mtest-matchers.cppm`** (`:matchers`) — Defines `Matcher<M, T>` concept, `constexpr`-capable comparison/predicate/string/range/`optional`/`expected` matchers, and variadic `all_of`/`any_of`/`not_` combinators *(imports `:types`, `:format`)*.
- **`src/mtest-expr.cppm`** (`:expr`) — `constexpr`-capable binary expression decomposer (`ExprLhs`, `ExprLhsRef<T>`, `ExprResult`) preserving short-circuit `&&`/`||`, supporting single-operand bool checks, and rejecting unparenthesized `&`/`|`/`^` via C++23 `static_assert(false, ...)` *(imports `:types`, `:format`)*.
- **`src/mtest-assertions.cppm`** (`:assertions`) — Exports `constexpr`-capable `expect*`, `require*` (including unified `expect(val, matcher)` / `require(val, matcher)`), exception assertions (`expect_throws` defaulting to any throw + `expect_no_throw`), `fail`/`fatal_fail`/`skip`, `record_assertion*` overloads, and `detail::constexpr_assertion_failed()` *(imports `:types`, `:format`, `:context`, `:expr`, `:matchers`)*.
- **`src/mtest-registry.cppm`** (`:registry`) — Implements Meyers singleton `Registry` with active suite stack (`SuiteScope`), hierarchical `SuiteRecord::parent_index`, `UniqueTask`, `detail::Registration`, `Suite`/`Tests` registration helpers, free lifecycle hooks (`before_all`/`after_all`/`before_each`/`after_each`), deduced/explicit fixtures (`test<Fixture>`, `test(name, [](F&){})`), `std::initializer_list` `parameterized`, `TypeList`-flattening `typed`, `constexpr_test`, lexical suite/hook registrars (`mtest_active_suite_id()`, `HookRegistrar`), and `AutoRegistrar` *(imports `:types`, `:format`, `:assertions`)*.
- **`src/mtest-reporters.cppm`** (`:reporters`) — Declares the abstract `Reporter` interface, `make_reporter`, and test/suite list emitters *(imports `:types`)*.
- **`src/mtest-runner.cppm`** (`:runner`) — Declares `parse_args` and `run_all` entry points *(imports `:types`)*.
- **`src/mtest.cppm`** (`export module mtest;`) — Primary module interface re-exporting `:types` through `:runner`.

Private internal partition and implementation units (never listed in `PUBLIC FILE_SET CXX_MODULES`):
- **`src/mtest-platform.cppm`** (`module mtest:platform;`) — Internal partition in `PRIVATE FILE_SET mtest_internal_modules` declaring OS helpers (`stdout_is_tty`, env/TERM checks, crash handler lifecycle, active crash context).
- **`src/mtest-platform_posix.cpp`** (`module mtest;`) — Private POSIX unit (`<signal.h>`, `<unistd.h>`) implementing `isatty`/`NO_COLOR`/`TERM=dumb` detection, dynamic `SIGSTKSZ` `sigaltstack`, and async-signal-safe `sigaction` crash diagnostics (`SIGSEGV`, `SIGABRT`, `SIGFPE`, `SIGBUS`).
- **`src/mtest-reporters_impl.cpp`** (`module mtest;`) — Implements `ConsoleReporter`, `JsonReporter`, `JunitReporter`, `TapReporter`, color resolution, and list emitters.
- **`src/mtest-runner_impl.cpp`** (`module mtest;`) — Implements CLI option parsing, wildcard/tag filtering, `--shuffle`/`--seed`, `--output`, `--fail-fast`, `run_single_test` boundary, section replay loop, hierarchical suite hook chains (`before_all`/`before_each`/`after_each`/`after_all`), and crash handler guard.
- **`src/mtest_main.cpp`** — Entry point for `mtest::main` defining `int main(int argc, char** argv)` calling `mtest::run_all(argc, argv)`.

### Self-Test Suite (`tests/`)
- **`tests/CMakeLists.txt`** — Configures `mtest_unit_tests`, `mtest_failure_modes`, `mtest_diagnostics::failure_modes_and_reporters`, `mtest_compile_fail_constexpr` (`EXCLUDE_FROM_ALL`), and `mtest_compile_fail::constexpr_assertion_failed`.
- **`tests/sample_math.cppm`** — Sample C++23 module under test (`export module sample_math;`) providing `safe_div`, `add`, `factorial`, `Point`, and `DivideByZeroError`.
- **`tests/test_module_api.cpp`** — Tests pure macro-free `import mtest;` API (`mtest::Suite`, `mtest::Tests`, nested suite inheritance, free hooks, deduced/explicit fixtures, unified `expect(val, matcher)`, `expect_throws`, skips, formatted `info`).
- **`tests/test_macros.cpp`** — Tests hybrid `<mtest/macros.hpp>` + `import mtest;` explicitly without `import std;` (default short macros, lexical/nested suites with tags & hooks, expression decomposition, bitwise parens, fixtures, 1/2-arg `EXPECT_THROWS`).
- **`tests/test_sections_fixtures.cpp`** — Tests default short-macro `SECTION` state isolation, functional `mtest::section`, and `after_all` leaf-visit verification.
- **`tests/test_constexpr.cpp`** — Tests `static_assert` checks on `mtest::type_name<T>()`, `CONSTEXPR_TEST` with tags and unified `EXPECT`/`EXPECT_EQ`/`EXPECT_THAT`, transient `constexpr std::vector`/`std::string`, and `mtest::constexpr_test`.
- **`tests/test_parameterized.cpp`** — Tests `PARAMETERIZED`, `TYPED` (including `TypeList` unpacking), and pure-module `std::initializer_list` / tuple-unpacked `parameterized` / `typed`.
- **`tests/test_matchers.cpp`** — Tests built-in matchers, `all_of`/`any_of`/`not_` combinators, custom matchers, unified `mtest::expect(val, matcher)`, and `std::formatter` integration with `mtest::stringify`.
- **`tests/test_gmf_module.cppm`** — Tests `<mtest/macros.hpp>` placed inside the Global Module Fragment (`module;`) of a named C++23 module (`export module test_gmf_module;`).
- **`tests/test_no_short_macros.cpp`** — Verifies `#define MTEST_NO_SHORT_MACROS` suppresses short aliases while keeping `MTEST_*` macros functional.
- **`tests/test_version.cpp`** — Verifies `<mtest/version.hpp>` preprocessor macros, `mtest::Version`, `mtest::version()`, `constexpr` SemVer compatibility rules, and `mtest::stringify(Version)`.
- **`tests/test_failure_modes.cpp`** — Standalone non-discovered executable (`NO_MAIN`, `NO_DISCOVER`) exercising failing `EXPECT`/`REQUIRE`, missing/uncaught exceptions, `--ctest-skip-exit`, invalid CLI flags, and `std::abort()` crash signals.
- **`tests/run_failure_modes.cmake`** — CTest driver script verifying exit codes (`1`, `2`, `77`), failure output diagnostics, `[CRASH]` stderr reporting, `--fail-fast`, and JSON/JUnit/TAP/`--shuffle` reporters.
- **`tests/compile_fail/constexpr_fail.cpp`** — Negative compile fixture intentionally failing `EXPECT_EQ(1 + 1, 3)` inside `CONSTEXPR_TEST`.
- **`tests/run_compile_fail.cmake`** — CTest driver script building `mtest_compile_fail_constexpr` and asserting build failure matching `"constexpr_assertion_failed"`.

### Out-of-Tree Consumer Examples (`examples/`)
- **`examples/CMakeLists.txt`** — Umbrella consumer driver configuring `find_package(mtest CONFIG REQUIRED)`, `CMAKE_EXPORT_COMPILE_COMMANDS ON`, and all eight standalone feature subdirectories.
- **`examples/.clangd`** — Points `clangd` (`CompileFlags.CompilationDatabase`) at `../build/example_build` so LSP inspection inside `examples/` resolves installed `mtest` and example module BMIs instead of the root `build/compile_commands.json`.
- **`examples/README.md`** — Guide listing all eight feature examples, umbrella/standalone build commands, and LSP `compile_commands.json` setup.
- **`examples/assertions/`** (`CMakeLists.txt`, `calc.cppm`, `assertions_test.cpp`) — Standalone `calc` static module library + `assertions_example_tests` demonstrating `expect*`/`require*`, `expect_near`, typed/untyped `expect_throws`, and `expect_no_throw`.
- **`examples/suites_and_hooks/`** (`CMakeLists.txt`, `session.cppm`, `suites_and_hooks_test.cpp`) — Standalone direct-`.cppm` `suites_hooks_example_tests` demonstrating nested `Suite` inheritance, `Tests`, standalone `test`, lifecycle hooks (`before_all`/`after_all`/`before_each`/`after_each`), `info`, and skips.
- **`examples/fixtures/`** (`CMakeLists.txt`, `ledger.cppm`, `fixtures_test.cpp`) — Standalone `ledger` static module library + `fixtures_example_tests` demonstrating deduced and explicit per-test fixtures with fresh state isolation.
- **`examples/sections/`** (`CMakeLists.txt`, `cart.cppm`, `sections_test.cpp`) — Standalone direct-`.cppm` `sections_example_tests` demonstrating nested Catch2-style functional `mtest::section` branching and leaf replay verification.
- **`examples/parameterized/`** (`CMakeLists.txt`, `math_utils.cppm`, `parameterized_test.cpp`) — Standalone direct-`.cppm` `parameterized_example_tests` demonstrating `mtest::parameterized` with initializer lists, ranges, tuple unpacking, and heterogeneous tuples.
- **`examples/typed/`** (`CMakeLists.txt`, `ring_buffer.cppm`, `typed_test.cpp`) — Standalone direct-`.cppm` `typed_example_tests` demonstrating `mtest::typed<Ts...>` and `mtest::TypeList` on generic `RingBuffer<T, Capacity>`.
- **`examples/constexpr/`** (`CMakeLists.txt`, `cx_math.cppm`, `constexpr_test.cpp`) — Standalone `cx_math` static module library + `constexpr_example_tests` demonstrating `mtest::constexpr_test`, `type_name<T>()`, and C++23 `constexpr std::vector`/`std::string`.
- **`examples/matchers/`** (`CMakeLists.txt`, `semver.cppm`, `matchers_test.cpp`) — Standalone `semver` static module library + `matchers_example_tests` demonstrating built-in/combinator/`optional`/`expected` matchers, custom `Matcher`, and `std::formatter` integration with `stringify`.

---

## Naming Convention & Architectural Invariants

Do **not** break these rules when making changes:

1. **Naming conventions**:
   - **Macros**: `CAPITAL_SNAKE_CASE` (`SUITE_BEGIN`, `TEST`, `EXPECT_EQ`, `MTEST_NO_SHORT_MACROS`, etc.).
   - **Functions & variables**: `small_snake_case` (`expect_eq`, `before_each`, `run_all`, etc.).
   - **Types, concepts, enums, and type aliases**: `CamelCase` (`Suite`, `Tests`, `TypeList`, `TestOptions`, `Reporter`, `Matcher`, etc.).
2. **Pure `import std;` in all `.cppm` files**: Never add `#include <...>` headers (standard or POSIX) to any `.cppm` module file. Isolate OS/POSIX APIs strictly inside `src/mtest-platform_posix.cpp`.
3. **No `PUBLIC` -> `PRIVATE` module dependencies**: Never `import :platform;` from any `PUBLIC` `.cppm` interface unit. Only `PRIVATE` `.cpp` implementation units (`module mtest;`) may import `:platform`.
4. **Pure preprocessor `<mtest/macros.hpp>`**:
   - Zero `#include` directives, zero C++ declarations, and zero `std::` identifiers inside `include/mtest/macros.hpp`.
   - Every type, function, or helper referenced by a macro expansion (e.g., `::mtest::StringView`, `::mtest::SizeT`, `::mtest::SourceLocation`, `::mtest::detail::make_params`, `::mtest::detail::make_test_options`, `::mtest::detail::make_suite_options`, `::mtest::detail::register_lexical_suite`, `::mtest::detail::HookRegistrar`) must be exported from `mtest` and qualified with `::mtest::` or `::mtest::detail::` so tests compile even without `import std;` in the consumer TU.
   - Use `__COUNTER__` passed once into an `*_IMPL(id, ...)` helper macro so multiple expansions on one line or inside user wrapper macros never collide.
5. **Lexical suite scoping**: `MTEST_SUITE_BEGIN` / `MTEST_SUITE_END` (`SUITE_BEGIN` / `SUITE_END`) rely on namespace-scoped `mtest_active_suite()` and `mtest_active_suite_id()` lookup (`::mtest::detail::suite_fallback`). Do not reintroduce mutable global suite stacks for macros.
6. **Strict C++23 compliance (`cxx_std_23`, `CXX_EXTENSIONS OFF`)**: Do not use C++26 features (e.g., use C++23 `static_assert(false, ...)` in template operators rather than `= delete("reason")`).
7. **`consteval` / `constexpr` portability**:
   - Keep `mtest::type_name<T>()` `constexpr` (not `consteval`) to avoid cross-module unresolved symbol references on runtime code paths, and maintain both Clang (`[T = ...]`) and GCC (`[with T = ...]`) parser branches.
   - Keep `expect*`, `require*`, `record_assertion*`, `check_binary`, `check_near`, and `check_matcher` calling `detail::constexpr_assertion_failed()` inside `if consteval` without referencing `stringify` on the compile-time path; the negative compile test asserts the compiler diagnostic contains `"constexpr_assertion_failed"`.
   - Keep `constexpr_test` executing `Fn{}()` inside `consteval verify_consteval<Fn>()`.
8. **Control-flow & async-signal safety**:
   - `AbortTestException` and `SkipTestException` must **not** inherit from `std::exception` (so `expect_throws<std::exception>` never intercepts `REQUIRE` / `SKIP`).
   - Signal handlers in `src/mtest-platform_posix.cpp` must call only async-signal-safe primitives (`::write(STDERR_FILENO, ...)` + `::raise(sig)`), reading only from pre-formatted static buffers, and allocating `sigaltstack` dynamically with `SIGSTKSZ`.
   - Preserve the `run_single_test(...)` boundary in `src/mtest-runner_impl.cpp` for future `fork()`/`waitpid()` isolation.
9. **Single source of truth for versioning**: Never hardcode `mtest`'s version literal (`0.1.0`) in C++ code or `CMakeLists.txt` messages—update `VERSION` (or use `scripts/bump_version.sh`) so `CMakeLists.txt`, `mtest:version`, `<mtest/version.hpp>`, `--version`, JSON output, and `mtestConfigVersion.cmake` stay synchronized.

---

## CMake & CTest Rules

- Guard all global CMake state (`CMAKE_CXX_STANDARD`, `CMAKE_CXX_EXTENSIONS`, `CMAKE_CXX_SCAN_FOR_MODULES`, `include(CTest)`) with `if(PROJECT_IS_TOP_LEVEL)`.
- Inside `TEST_INCLUDE_FILES` (`cmake/MtestDiscovery.cmake`, `cmake/MtestDiscoverScript.cmake`), CTest requires positional `add_test("<name>" "<exe>" ...)` syntax—never `add_test(NAME ... COMMAND ...)`.
- Keep per-config discovery files (`${target}_tests_$<CONFIG>.cmake`, `${target}_include_$<CONFIG>.cmake`, `${target}_discover_cfg_$<CONFIG>.cmake`) and the `*_NOT_BUILT` fallback guard intact.
- Keep `mtest_add_test` (and `mtest_add_test_executable`) linking both `mtest::main` and `mtest::mtest` directly so `find_package(mtest)` consumers synthesize `mtest` module BMIs.
- When modifying assertions, CLI options, reporters, or discovery, keep `tests/run_failure_modes.cmake` and `tests/run_compile_fail.cmake` passing and update tests accordingly.
