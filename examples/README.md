# mtest Pure-Module Examples

Each subdirectory is a self-contained CMake 4.5+ consumer project using `find_package(mtest CONFIG REQUIRED)` and the macro-free C++23 module API (`import mtest;` + `import std;`).

## Directory Guide

| Example | Focus | CMake Integration Pattern |
|---|---|---|
| [assertions/](assertions/) | `expect*` / `require*`, `expect_near`, typed/any `expect_throws`, `expect_no_throw` | Separate `STATIC` module library (`LIBS calc`) |
| [suites_and_hooks/](suites_and_hooks/) | Nested `Suite`, `Tests`, standalone `test`, lifecycle hooks, `info`, `skip` | Direct `.cppm` source in `mtest_add_test` |
| [fixtures/](fixtures/) | Deduced & explicit per-test fixtures, isolation, fixture + hook interaction | Separate `STATIC` module library (`LIBS ledger`) |
| [sections/](sections/) | Functional `mtest::section` branching, nested sections, leaf re-execution | Direct `.cppm` source in `mtest_add_test` |
| [parameterized/](parameterized/) | `parameterized` (`initializer_list`, ranges, tuple unpacking, heterogeneous tuples) | Direct `.cppm` source in `mtest_add_test` |
| [typed/](typed/) | `typed<Ts...>` and `TypeList` generic tests on a templated C++23 module | Direct `.cppm` source in `mtest_add_test` |
| [constexpr/](constexpr/) | `constexpr_test`, `if consteval` assertions, `type_name<T>()`, `constexpr` STL | Separate `STATIC` module library (`LIBS cx_math`) |
| [matchers/](matchers/) | Built-in matchers, `optional`/`expected` matchers, custom `Matcher`, `std::formatter` | Separate `STATIC` module library (`LIBS semver`) |

## Building All Examples Together

From the repository root, install `mtest` first and then configure `examples/`:

```bash
cmake -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++
cmake --build build
cmake --install build --prefix build/install_prefix

cmake -S examples -B build/example_build -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_PREFIX_PATH="$PWD/build/install_prefix"
cmake --build build/example_build
ctest --test-dir build/example_build --output-on-failure
```

## Building Any Example Standalone

Every feature directory can also be configured, built, and tested independently:

```bash
cmake -S examples/matchers -B build/example_matchers -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_PREFIX_PATH="$PWD/build/install_prefix"
cmake --build build/example_matchers
ctest --test-dir build/example_matchers --output-on-failure
```

## LSP / `compile_commands.json` Support

Both [examples/CMakeLists.txt](CMakeLists.txt) and every standalone example `CMakeLists.txt` enable `CMAKE_EXPORT_COMPILE_COMMANDS ON` so configuring and building generates `compile_commands.json` (together with C++23 module `.modmap` files).

- **`clangd`**: [examples/.clangd](.clangd) points `CompileFlags.CompilationDatabase` to `../build/example_build`, so `clangd` resolves `import mtest;`, `import std;`, and example modules automatically when opening any file under `examples/`.
- **Other LSP servers**: Point your LSP client at `build/example_build/compile_commands.json` (or symlink `ln -sfn ../build/example_build/compile_commands.json examples/compile_commands.json`, which is ignored by `.gitignore`).
