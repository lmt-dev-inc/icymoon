---
name: build-and-test
description: How to configure, build and run the tests of IcyMoon (C++/CMake/Conan) on Windows and Linux. Use when asked to build the project, compile a target, run unit or integration tests, or produce a coverage report, and to validate code changes.
allowed-tools: PowerShell(.venv\Scripts\Activate.ps1), PowerShell(cmake --preset *), PowerShell(cmake --build --preset win-clang-debug), PowerShell(ctest --preset win-clang-debug -LE display --no-tests=error --output-on-failure --quiet --output-log build/win-clang-debug/ctest.log), PowerShell(cmake --list-presets*), Bash(source .venv/bin/activate), Bash(cmake --preset *), Bash(cmake --build --preset lnx-gcc-debug), Bash(ctest --preset lnx-gcc-debug -LE display --no-tests=error --output-on-failure --quiet --output-log build/lnx-gcc-debug/ctest.log), Bash(cmake --list-presets*)
---

# Build and test IcyMoon

The build procedure is documented in the "How to Build" section of [README.md](../../../README.md): setup, `dev.py` commands, presets, compiling, running tests and coverage. Read the section you need there; this skill only adds what the README doesn't say.

## Default commands

Use these commands exactly as written: `.claude/settings.json` pre-approves them word for word, and any change to them can require the user's approval.

Windows (PowerShell):

```powershell
.venv\Scripts\Activate.ps1; cmake --preset win-clang-debug
.venv\Scripts\Activate.ps1; cmake --build --preset win-clang-debug
.venv\Scripts\Activate.ps1; ctest --preset win-clang-debug -LE display --no-tests=error --output-on-failure --quiet --output-log build/win-clang-debug/ctest.log
```

Linux (Bash):

```bash
source .venv/bin/activate && cmake --preset lnx-gcc-debug
source .venv/bin/activate && cmake --build --preset lnx-gcc-debug
source .venv/bin/activate && ctest --preset lnx-gcc-debug -LE display --no-tests=error --output-on-failure --quiet --output-log build/lnx-gcc-debug/ctest.log
```

- Building everything only recompiles what changed, and the tests take a few seconds, so these are the default even while iterating.
- The build configures again by itself when a CMake file changes. Configure explicitly only when there is no configured build yet, or to solve a problem.
- ctest prints nothing, and its exit code tells whether the tests passed. `--no-tests=error` makes it fail when it finds no tests, which it reports as a success otherwise. Always search the log with the Grep tool for `tests passed` too, and report the number of tests that ran. When tests fail, search it for the failures.

## Rules

- Activate `.venv` in the same command as every cmake/ctest call, because shell state doesn't persist between commands: `.venv\Scripts\Activate.ps1; cmake --build --preset <name>` in PowerShell, `source .venv/bin/activate && cmake --build --preset <name>` in Bash. Don't call `.venv\Scripts\cmake.exe` directly: the environment may need more than the cmake binary. Keep the activation even when `.venv` is already active: VS Code activates it, but other ways to run Claude may not. Stick to these commands; don't explore with other commands to work out how to build.
- Run one cmake or ctest command per call, with only the activation before it. Build first, then run the tests in a second call once the build has succeeded. Don't add pipes (`| Select-String`, `| tail`), conditions (`if ($?) { ... }`), redirections or other commands such as `git status`: the permission rules don't match them, so the user has to approve the whole command.
- Always go through presets (`--preset <name>`) for configure, build and test. **Never** run `cmake build/<dir>` or `cmake --build build/<dir>`: without the preset, CMake loses the Visual Studio environment and the Conan toolchain, wipes the cache, and later configures fail with "could not find anari".
- Run every command from the repository root.
- Pick the debug preset of the current OS unless told otherwise. `cmake --list-presets` shows the installed ones.

## Single targets and tests

Only when the default commands aren't enough, e.g. to debug one failing test, as these can require the user's approval:

- Build one target with `cmake --build --preset <name> --target <target>`. Test executable names come from the `TARGET` argument of `im3e_add_unit_tests_executable` / `im3e_add_integration_tests_executable` in the library's `test/*/CMakeLists.txt`.
- Select tests with `ctest --preset <name> -R <regex> --no-tests=error`, and add `--output-on-failure` to see why a test failed.
- ctest doesn't rebuild, and GTest discovery happens at build time: build before running ctest.

## Which tests to run

- **By default, and always before reporting a code change as done:** build everything, then run all the tests that don't open a window, unit and integration, as CI does. The [default commands](#default-commands) do this.
- **Never run tests labelled `display` without asking:** they open windows, which disrupts the user's work. This includes running `ctest` without `-LE display` or a filter that excludes them. When a change affects what they cover, say so and let the user run them. For this reason, only the exact default build and ctest commands are pre-approved: don't add a `ctest` or `cmake --build` wildcard to the permission rules, as `cmake --build` can also run all the tests with `--target test`. The user runs all the tests before creating a pull request.

## Troubleshooting

- **Configure fails with a Conan package not found (e.g. anari):** check that `build/<preset>/CMakeFiles/<cmake version>/CMakeSystem.cmake` includes `conan_toolchain.cmake`. If it doesn't, reconfigure with `cmake --preset <name> --fresh`.
- **`.venv` doesn't exist or `cmake` isn't found after activation:** run `python dev.py setup` (`python3` on Linux) and ask the user before doing so. The preset's own CMake path is `cmakeExecutable` in `build/<preset>/generators/CMakePresets.json`.
- **A test executable fails to start on Windows (missing DLL):** the DLLs are copied next to the executable at build time by `im3e_copy_runtime_dlls` ([cmake/im3e_runtime_dlls.cmake](../../../cmake/im3e_runtime_dlls.cmake)); rebuild the target.
