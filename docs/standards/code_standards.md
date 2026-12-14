# Code Standards

Rules for the C++ code (`im3e/`, `applications/`), Slang shaders and CMake scripts (`cmake/`) of IcyMoon. Third-party code under `external/` is excluded.

The project follows the [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines). This document records the project's own choices and additions on top of them; where the two differ, this document takes precedence. Rules refer to guidelines by number where relevant, e.g. [ES.20](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#res-always).

Each rule says whether it is checked automatically today. Rules without automation are enforced in code review; [Enforcement](#enforcement) explores how to automate them later.

- [Code Standards](#code-standards)
  - [Formatting](#formatting)
  - [Compiler warnings](#compiler-warnings)
  - [Namespaces](#namespaces)
  - [Naming](#naming)
  - [Functions](#functions)
  - [Initialization](#initialization)
  - [Library folders](#library-folders)
    - [Targets and groups](#targets-and-groups)
    - [Libraries](#libraries)
    - [Families of libraries](#families-of-libraries)
    - [Internal libraries](#internal-libraries)
    - [Executables](#executables)
    - [Include directories](#include-directories)
    - [Public headers](#public-headers)
    - [Shaders](#shaders)
  - [Files and includes](#files-and-includes)
  - [Error handling](#error-handling)
  - [Text encoding and paths](#text-encoding-and-paths)
  - [Library code](#library-code)
  - [Tests](#tests)
  - [CMake scripts](#cmake-scripts)
  - [Enforcement](#enforcement)
    - [Where checks could run](#where-checks-could-run)
    - [Tools per rule](#tools-per-rule)

## Formatting

- Code is formatted with clang-format, using `.clang-format` at the root of the repository: 4-space indentation, 120-column limit, braces on their own line for classes, functions and control statements.
- VS Code formats on save (`.vscode/settings.json`).

*Automated:* in the editor only. Nothing checks it in CI yet.

## Compiler warnings

- Warnings are errors: `/W4 /WX` with msvc and clang-cl, `-Wall -Wextra -pedantic -Werror` with gcc (root `CMakeLists.txt`).
- Fix the code rather than disabling a warning. When a warning must be disabled, do it in `CMakeLists.txt` with a comment explaining why (see `-Wno-deprecated` for OpenUSD).
- Disabled on purpose: `-Wmissing-field-initializers` with gcc, and `-Wmissing-designated-field-initializers` with clang, so that designated initializers can omit fields (see [Initialization](#initialization)). The clang option requires clang 19 or later.

*Automated:* yes, by the compilers.

## Namespaces

- **Never use `using namespace std;`, or `using namespace` with any namespace inside `std`** (`std::filesystem`, `std::chrono`...). Always write the `std::` prefix.
- The only exceptions are the literal namespaces, which are needed for literal suffixes that can't take a prefix: `std::literals`, `std::string_literals`, `std::string_view_literals`, `std::chrono_literals`.

  ```cpp
  using namespace std::string_view_literals;  // OK: enables "Root"sv
  using namespace std::chrono_literals;       // OK: enables 100ms
  using namespace std::filesystem;            // Not allowed: write std::filesystem::path
  ```
- Code lives in the `im3e` namespace. Sub-namespaces group related free functions, e.g. `im3e::path` (`im3e/utils/core/path_utils.h`).
- `.cpp` files may use `using namespace im3e;`. Headers never use `using namespace`.
- Implementation details of a `.cpp` file go in an anonymous namespace.
- Calls to standard functions are always qualified, including those that would compile without the prefix through argument-dependent lookup (`std::move`, `std::pow`, `std::back_inserter`...). Without the prefix, a call can silently resolve to another function: unqualified `pow(float, float)` calls the C function `::pow(double, double)`.
- The exception is the fixed-width integer types of `<cstdint>`, which are written without the prefix: `uint32_t`, `int64_t`, `uintptr_t`... Include `<cstdint>` for them, not `<stdint.h>`. Strictly, `<cstdint>` only guarantees the `std::` names, but every standard library we build with also declares the global ones. This also applies to generated code.

*Automated:* no.

## Naming

| Element                                             | Convention         | Example                       |
| --------------------------------------------------- | ------------------ | ----------------------------- |
| Files                                               | `snake_case`       | `vulkan_command_queue.cpp`    |
| Classes, structs, enums                             | `PascalCase`       | `VulkanCommandQueue`          |
| Interfaces (abstract classes)                       | `I` + `PascalCase` | `ICommandQueue`               |
| Functions and methods                               | `camelCase`        | `startScopedCommand`          |
| Private methods                                     | `_` + `camelCase`  | `_releaseCompletedCommands`   |
| Enum values                                         | `PascalCase`       | `CommandExecutionType::Async` |
| Constants (`constexpr`, `const` at namespace scope) | `PascalCase`       | `DefaultFrameInFlightCount`   |
| Member variables                                    | `m_` + name        | `m_name`                      |
| Vulkan handles and structs                          | `vk` prefix        | `vkDevice`, `vkCreateInfo`    |

The prefixes combine: a member Vulkan handle is `m_vk...`.

The leading `_` marks methods that only the class itself can call. It applies to `private` methods only: `protected` methods are an interface for derived classes and are named like public ones. The `_` is always followed by a lowercase letter: names starting with `_` + uppercase letter, or containing `__`, are reserved by the C++ standard.

Names don't encode whether a variable is a pointer or a reference: `device`, not `pDevice` or `rDevice`. The use site already shows the indirection (`device->` vs `device.`), and the compiler rejects a mismatch. A prefix, on the other hand, isn't checked, and turning a value into a pointer, or the reverse, means renaming every use. The `m_` prefix stays because scope isn't visible at the use site.

Existing code still uses `p` and `r` prefixes (`pDevice`, `m_rDevice`, `rpChild`...). It's migrated progressively; new code doesn't use them.

The exception is code that repeats the signature of a Vulkan function, such as the mocks and lambdas of `mock_vulkan_functions.h`: it keeps Vulkan's parameter names (`pCreateInfo`, `pAllocator`...), so that it can be copied from the Vulkan headers and compared with them.

*Automated:* no. clang-tidy's `readability-identifier-naming` can enforce it later (see [Enforcement](#enforcement)).

## Functions

- Function names start with a verb that describes what they do: `convertLinearToSrgb`, not `linearToSrgb`; `createImageView`, not `imageView`. Accessors and predicates follow the same rule with their usual verbs: `getName`, `setLayout`, `isReadOnly`, `hasValue`.
- Functions that return a value use a trailing return type. Functions that return nothing are written `void`.

  ```cpp
  auto getVkCommandBuffer() const -> VkCommandBuffer;
  void waitIdle();
  ```
- Don't write `this->` to access members: the `m_` and `_` prefixes already distinguish them. Use it only where C++ requires it, to access a member of a base class that depends on a template parameter.

  ```cpp
  _releaseCompletedCommands();                     // not this->_releaseCompletedCommands();
  auto self = shared_from_this();                  // not this->shared_from_this();
  [this](auto w, auto h) { _onWindowResized(w, h); }  // members are accessible through the [this] capture
  ```
- Free functions declared in a header are defined with their qualified name: `auto im3e::getCurrentExecutableFolder() -> std::filesystem::path { ... }`.
- Public APIs are documented with `///` comments (`/// @brief ...`).

*Automated:* no.

## Initialization

- Initialize every object ([ES.20](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#res-always)). Use braces: `VkFence vkFence{};`.
- Designated initializers may omit fields. Omitted fields take their default member initializer, or are value-initialized (zero for numbers, pointers and enums, default constructor for classes). This keeps initializations of large C structs, like Vulkan's, to the fields that matter:

  ```cpp
  VkCommandPoolCreateInfo vkCreateInfo{
      .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
      .queueFamilyIndex = queueFamilyIndex,
  };  // pNext is nullptr
  ```
- Give the members of our own structs a default member initializer when zero isn't the right default, so that the default is stated once, at the definition ([C.48](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rc-in-class-initializer)): `uint32_t frameInFlightCount{1U};`.

*Automated:* partially. The compilers warn about uninitialized variables they can detect.

## Library folders

### Targets and groups

Every folder under `im3e/` is either a **target** folder or a **group** folder, never both. A folder that is both makes it unclear which files belong to which target, and lets the folder tree contradict the dependencies, e.g. when a target depends on another target nested in its own folder.

- A **target folder** defines one CMake target in its `CMakeLists.txt`, and contains only the parts of that target:
  - `include/`: public headers, for targets that other targets link;
  - `src/`: implementation and private headers;
  - `data/`: files the target needs at run time, e.g. test data;
  - for executables, such as tests, the `.cpp` files directly in the folder, as nothing is public.
- A **group folder** contains only other folders, and a `CMakeLists.txt` that adds them with `add_subdirectory`. It has no code and no target.
- Folder names are singular and `snake_case`.

### Libraries

A library is a group: it keeps the library target together with the targets that exist for it, its mocks and its tests, because a change to a library usually changes them too.

```
im3e/scene/                                    group
  CMakeLists.txt                               adds lib/, and mock/ and test/ when tests are built
  lib/                                         im3e_scene
    CMakeLists.txt
    include/im3e/scene/camera.h
    src/camera.cpp
  mock/                                        mock_im3e_scene
    CMakeLists.txt
    include/im3e/scene/mock_camera.h
    src/mock_camera.cpp
  test/                                        group
    CMakeLists.txt
    common/                                    test_common_im3e_scene
      CMakeLists.txt
      include/im3e/scene/test/mock_camera_listener.h
      src/mock_camera_listener.cpp
    unit/                                      test_im3e_scene
      CMakeLists.txt
      test_camera.cpp
    integration/                               integration_im3e_scene
      CMakeLists.txt
      integration_camera.cpp
      data/
```

- **Created with `im3e_add_library`** (`cmake/im3e_libraries.cmake`), which makes the library `STATIC`, sets its include directories (see [Include directories](#include-directories)), and fails if the target name doesn't match the folder. All code is compiled as position-independent code (`CMAKE_POSITION_INDEPENDENT_CODE` in the root `CMakeLists.txt`), so that the static libraries can be linked into a shared library, such as the planned Python extension module.
- **Names come from paths.** The library target is `im3e_` followed by the library's path below `im3e/`, with `/` replaced by `_`, and its headers are included through that path: `im3e/render/anari/` is `im3e_render_anari`, and its headers are `<im3e/render/anari/...>`. The other targets are prefixed with their type: `mock_im3e_render_anari`, `test_im3e_render_anari` (unit tests), `integration_im3e_render_anari`. Sorted alphabetically, targets of the same type then sit together, in `bin/` as in `target_link_libraries`, where linked mocks are visible at a glance. Mock headers are included through the library's path, with the same prefix as their target: `<im3e/render/anari/mock_anari_renderer.h>`.
- **Each test type is its own target**, in its own folder under `test/`, with its own `ctest` label (see [Tests](#tests)). Adding a test type means adding a folder. Helpers shared by several test types of a library go in a `test/common/` target, `test_common_im3e_<path>`, a `STATIC` library excluded from coverage. Its headers are included through the library's path followed by `test/`: `<im3e/render/anari/test/...>`. Only the tests of that library link it.
- **Mocks only implement interfaces** from the library's public headers. Never replace a concrete class at link time (a "link seam"): it depends on link order and ODR (one-definition rule) details, breaks silently, and behaves differently between linkers. Mocks define their constructor and destructor in `src/`, so that the mock methods are compiled once rather than in every test, as the [gMock cookbook](https://google.github.io/googletest/gmock_cook_book.html#making-the-compilation-faster) recommends.
- **Mocks are created with `im3e_add_mock_library(... MOCKED <library>)`** (`cmake/im3e_tests.cmake`), which fails if the mock doesn't match its folder and the library of that folder, sets its include directories, and links GoogleMock and the mocked library.
- **Private interfaces isolate the parts of a library**, so that its unit tests can replace them, e.g. `IVulkanLoader` and `IVulkanMemoryAllocator` in `im3e_vulkan`. They are declared in `lib/src/`, and their mocks are test helpers in `test/common/`, not in `mock/`: other libraries never see them. `test/common/` then makes `lib/src/` a public include directory, so that its users can include the mocked interfaces.

### Families of libraries

Several implementations of the same interfaces form a group, each in its own library, so that they sort together and a consumer only links the backend it uses. The library holding what they share is named `api` when it only holds interfaces, and after its role otherwise.

```
im3e/
  scene/        library  im3e_scene
  render/       group
    api/        library  im3e_render_api     renderer-neutral interfaces
    anari/      library  im3e_render_anari
    vulkan/     library  im3e_render_vulkan
  gui/          group
    imgui/      library  im3e_gui_imgui      workspace and panels
    glfw/       library  im3e_gui_glfw
```

### Internal libraries

Library targets are `STATIC`. A part of a library that needs its own dependencies, tests or mocks, but has no user outside the library, is an **internal library**: an `OBJECT` library whose object files are archived into its owner's library. It keeps the part isolated, as a separate library would, without a separate library file to install and link.

Internal libraries live in the `internal/` group of their owner, and are laid out like any library. Their names come from their paths, so `internal` appears in their target names and include paths:

```
im3e/<library>/                                group
  lib/                                         im3e_<library>
  internal/                                    group, only internal libraries of im3e_<library>
    <component>/                               group
      lib/                                     im3e_<library>_internal_<component>
        CMakeLists.txt
        include/im3e/<library>/internal/<component>/<header>.h
        src/<source>.cpp
      mock/                                    mock_im3e_<library>_internal_<component>
        include/im3e/<library>/internal/<component>/mock_<header>.h
        src/mock_<source>.cpp
      test/
        unit/                                  test_im3e_<library>_internal_<component>
  mock/                                        mock_im3e_<library>
  test/
```

- **Self-contained:** an internal library only depends on what its owner depends on, never on its owner's own headers. A part that needs them is part of its owner: it stays in the owner's `src/`, behind a private interface when its tests need to replace it (see [Libraries](#libraries)). For example, the Vulkan loader fills the function tables that `im3e_vulkan` exposes publicly, so it is part of `im3e_vulkan`.
- **Created with `im3e_add_internal_library`** (`cmake/im3e_libraries.cmake`), which checks its name like `im3e_add_library`, and links it privately into its owner. The owner's `lib/` folder is added before `internal/`, as the owner must exist.
- **Only the owner uses it:** the owner's `src/` and tests, and the internal library's own mocks and tests. The owner's public headers never include it, and no other library links it. The owner links it privately, so its headers can't be found by the users of the owner.
- **A target links either the owner or the internal library, never both.** Both contain the same object files. The internal library's tests link the internal library only. Its mock only gets its headers (`$<COMPILE_ONLY:...>`), as the tests that use the mock link the owner: `im3e_add_mock_library` does it when `MOCKED` is an internal library.
- **The owner links the compiled third-party libraries that the internal library uses.** The internal library is left out of the owner's exported package, and so are its dependencies.
- **It is never installed.**
- When a second library needs it, it becomes a library of its own: move it out of `internal/`, and make it `STATIC`.

### Executables

Executables that are part of the libraries, such as the build tools used by their targets, live under `im3e/`. Each one is a group laid out like a library, so that its tests are next to it. Applications built on the libraries live in `applications/` instead.

```
im3e/shader/                                   group
  compiler/                                    group
    CMakeLists.txt                             adds app/, and test/ when tests are built
    app/                                       im3e_shader_compiler
      CMakeLists.txt
      im3e_shader_compiler.cpp
    test/                                      group
      CMakeLists.txt
      unit/                                    test_im3e_shader_compiler
        CMakeLists.txt
        test_shader_compiler.cpp
  lib/                                         im3e_shader
  test/
```

- **The executable is in `app/`**, which has no `include/` or `src/` folder: nothing is public, so its files are directly in the folder (see [Targets and groups](#targets-and-groups)).
- **Created with `im3e_add_executable`** (`cmake/im3e_executables.cmake`). It copies the DLLs the executable imports next to it on Windows. Build tools that find their DLLs another way pass `NO_RUNTIME_DLL_COPY`, e.g. `im3e_shader_compiler`, which runs with the folder of Slang on the `PATH`.
- **Names come from paths**, as for libraries: `app/` is left out like `lib/`, so `im3e/shader/compiler/app/` defines `im3e_shader_compiler`, and its tests are `test_im3e_shader_compiler`.
- **When its code needs unit tests of its own**, it moves to a library in `lib/` next to `app/`, and `app/` keeps only `main`.

### Include directories

Each target only exposes its own `include/` folder, so a target can only include the headers of the targets it links. The repository root is not an include directory.

| Target           | Public include directory                                                 | Private include directory                                           |
| ---------------- | ------------------------------------------------------------------------ | ------------------------------------------------------------------- |
| Library          | `lib/include/`                                                           | `lib/src/`                                                          |
| Internal library | `lib/include/`                                                           | `lib/src/`                                                          |
| Mock             | `mock/include/`                                                          | `mock/src/`                                                         |
| Test helpers     | `test/common/include/`, and `lib/src/` when they mock private interfaces | `test/common/src/`                                                  |
| Test executable  |                                                                          | `lib/src/`, only when the tests need the library's internal classes |

### Public headers

- One header per public concept, named after its main type: `camera.h` declares `Camera`. A small type that only exists to configure another one can share its header, e.g. `MapCameraState` in `map_camera_controller.h`.
- **No umbrella headers** (a header that includes all the public headers of a library). Code includes the headers it uses (see [Files and includes](#files-and-includes)), in `im3e/` as in applications, so that a change to a header only rebuilds the files that use it.

*Automated:* no. Once every library follows this layout, the build enforces the include directories.

### Shaders

Shaders are written in [Slang](https://shader-slang.org/) and compiled to SPIR-V at build time by `im3e_shader_compiler`. The SPIR-V is embedded in the binaries, so that no shader file has to be found at run time.

```
im3e/shader/
  lib/                                         im3e_shader
    include/im3e/shader/constants.slang        shared module: import im3e.shader.constants;
  test/
    unit/                                      test_im3e_shader
      CMakeLists.txt                           SHADERS test_constants.slang
      test_constants.slang                     shader: entry points
      test_constants.cpp                       #include "test_constants.slang.h"
```

- **Shaders are like `.cpp` files, modules are like headers.** A shader is a `.slang` file with entry points. A module has none, and is imported by shaders. Both must use the `.slang` extension, as `import` only finds files by that name, so their extension can't tell them apart.
- **Shaders are listed in `SHADERS`**, an argument of `im3e_add_library`, `im3e_add_internal_library`, `im3e_add_executable`, `im3e_add_unit_tests_executable` and `im3e_add_integration_tests_executable` ([cmake/im3e_shaders.cmake](../../cmake/im3e_shaders.cmake)). Each shader has its own build step, which runs again when the shader or a module it imports changes. Modules are listed in `SOURCES`, so that IDEs show them.
- **Shaders go in `src/`**, as they are private to their target, and so do the modules only their target uses.
- **Modules shared between libraries go in `include/`**, next to the public headers of the library that owns them, and are imported through their path with dots: `include/im3e/shader/constants.slang` is imported with `import im3e.shader.constants;`. General-purpose modules, used by libraries of different families, go in `im3e_shader`.
- **Imports follow includes.** The import paths of a shader are the include directories of its target (see [Include directories](#include-directories)): a shader can import the modules its target's C++ code could include headers from, and the shared modules of the libraries its target links. A target makes more modules importable by adding their folder with `target_include_directories`. A shader can't import a module with the same file name as itself, e.g. `import lighting;` in `lighting.slang`, as Slang looks in the shader's own folder first and finds the shader: import shared modules through their path, e.g. `import im3e.render.lighting;`.
- **Module file names are `snake_case`**, like other files. In the dotted form, Slang reads `_` in a name as `-`, but it still finds the `snake_case` file, as `import test_module;` in the tests of `im3e_shader_compiler` shows.
- **Each shader generates one function**, named after its file: `plane.slang` generates `plane.slang.h` and `plane.slang.cpp`, which declare and define `im3e::shaders::getPlaneShader()`, returning an `im3e::CompiledShader` (`<im3e/shader/compiled_shader.h>`). "Shader" isn't repeated: `test_shader.slang` generates `getTestShader()`, and a shader can't be named just `shader.slang`. The generated files are in a private include directory of the target: `#include "plane.slang.h"`.
- **Shader file names are unique across the project**, as every generated function is in `im3e::shaders`.
- **Debug builds keep debug information** in the SPIR-V, and don't optimize it, so that graphics debuggers can map it to the source.
- **Matrices are column-major**, as in GLM, and transform column vectors: `mul(matrix, vector)`. See [Matrices](math_conventions.md#matrices) in the math conventions.

*Automated:* partially. Configuring fails on a shader file name that isn't `snake_case`, is `shader.slang`, or is already used. The build fails on a module listed in `SHADERS`, as it has no entry points, and on an import that isn't found in the import paths.

## Files and includes

- Headers use `#pragma once`.
- Includes are grouped, with a blank line between groups:
  1. the header of the current `.cpp` file,
  2. private headers of the same target, from its `src/` folder (`"..."`). In a library's `test/common/` helpers, this group also holds the private headers of the library they mock, e.g. `#include "vulkan_extensions.h"` in `mock_vulkan_extensions.h` (see [Libraries](#libraries)),
  3. IcyMoon public headers (`<im3e/...>`), including those of the same library: a public header is always included through its full path, never with `"..."`,
  4. third-party headers (`<fmt/format.h>`, `<imgui.h>`...),
  5. standard library headers (`<filesystem>`, `<string>`...).
- Include what you use: every file includes the headers of everything it uses, even when another header already happens to include them. Standard libraries differ in which headers they include internally, so code relying on indirect includes compiles with one standard library and fails with another (libstdc++ on Linux vs Microsoft's on Windows).
- The exception is a type that the file only uses through a function declared in a header it includes: a parameter or the return type of that function. The header must already provide these types for the function to be usable, so it is part of its contract rather than an accident of its implementation:
  - the result of a call: code calling `IVulkanExtensions::getDeviceExtensions()` doesn't include `<vector>` for the vector it returns
  - the signature of an override: a mock of `IVulkanExtensions` doesn't include `<vector>` again for `getDeviceExtensions()`, as the header of the base class declares the same signature.
- Types that the file names itself, in a declaration or a signature of its own, still need their own include: a local `std::vector<std::string> names;`, a function taking a `const CompiledShader&`, or a type used in the body of an override.

*Automated:* no.

## Error handling

- Errors are reported with exceptions.
- Checks that throw when a condition fails use the helpers of `im3e/utils/core/throw_utils.h` (`throwIfNull`, `throwIfArgNull`, `throwIfFalse`) rather than an `if` followed by a `throw`. Vulkan results are checked with `throwIfVkFailed` (`im3e/vulkan/utils.h`).
- Constructors validate their dependencies with `throwIfArgNull`, e.g. `m_device(throwIfArgNull(std::move(device), "... requires a device"))`.

*Automated:* no.

## Text encoding and paths

- Text is UTF-8 in `std::string` / `std::string_view`. Use `std::wstring` only to call Windows APIs that require it.
- `std::filesystem::path` is UTF-16 on Windows: its `c_str()` returns `const wchar_t*`. To pass a path to a library that takes UTF-8 strings (GDAL, ImGui...), or to build a path from one, use `path::toUtf8()` / `path::fromUtf8()` from `im3e/utils/core/path_utils.h`.
- Don't use `std::filesystem::path::string()` to pass a path to a library: on Windows it converts to the process code page, which isn't UTF-8 and can't represent every character.
- To format a path, pass it to `fmt::format` directly and include `<fmt/std.h>`. Use `{:g}` for `/` separators on every OS.

*Automated:* no.

## Library code

IcyMoon is meant to be used as a library from other languages, Python first. Its code then runs inside someone else's process.

- Don't rely on process-wide settings that only our own executables would have: Windows application manifests, `setlocale`, the Windows code page.
- Don't change process-wide state from library code.

*Automated:* no.

## Tests

- Tests use GoogleTest and GoogleMock (`im3e/test_utils/test_utils.h`).
- Each test type is a target in its own folder of the library's `test/` group (see [Libraries](#libraries)), and its files are prefixed with the type, so that they are easy to tell apart when navigating: unit tests are in `test/unit/test_<name>.cpp`, integration tests in `test/integration/integration_<name>.cpp`. They are labelled `unit_test` and `integration_test` for `ctest -L`. Integration test executables with tests that open a window pass `REQUIRES_DISPLAY` to `im3e_add_integration_tests_executable`, which also labels them `display`, so that runs without a display, such as CI, can exclude them.
- Test suites are named after what they test with a `Test` suffix: `TEST(PathUtilsTest, toUtf8)`.
- Tests are named after the function they test, followed by `_` and a short reason for variants of that test: `convertLinearToSrgb`, then `convertLinearToSrgb_colorKeepsAlpha`. When a test covers several functions, its name starts with a subject that covers them: `convertSrgb_continuousAtThresholds` tests both sRGB conversions.
- Checks use `EXPECT_THAT` / `ASSERT_THAT` with matchers, not the comparison macros (`EXPECT_EQ`, `EXPECT_NE`, `EXPECT_TRUE`, `EXPECT_LT`...):

  ```cpp
  EXPECT_THAT(path::toUtf8(filePath), Eq(Utf8Path));  // not EXPECT_EQ(path::toUtf8(filePath), Utf8Path)
  EXPECT_THAT(std::filesystem::is_directory(folder), IsTrue());
  ASSERT_THAT(loader, NotNull());
  ```

  GoogleTest recommends this style. From its [FAQ](https://google.github.io/googletest/faq.html) ("Why does GoogleTest support `EXPECT_EQ(NULL, ptr)` and `ASSERT_EQ(NULL, ptr)` but not `EXPECT_NE(NULL, ptr)` and `ASSERT_NE(NULL, ptr)`?"):

  > with the growth of the gMock matcher library, we are encouraging people to use the unified `EXPECT_THAT(value, matcher)` syntax more often in tests. One significant advantage of the matcher approach is that matchers can be easily combined to form new matchers, while the `EXPECT_NE`, etc, macros cannot be easily combined.

  The comparison macros aren't deprecated, but matchers also give one form for every check and detailed failure messages. Common matchers are imported into `im3e` by `im3e/test_utils/test_utils.h`; add new ones there.
  References: [`EXPECT_THAT`](https://google.github.io/googletest/reference/assertions.html#EXPECT_THAT), [matchers reference](https://google.github.io/googletest/reference/matchers.html).
- Exceptions are checked with `EXPECT_THROW` / `EXPECT_NO_THROW`.

*Automated:* the labels, through `im3e_add_unit_tests_executable` and `im3e_add_integration_tests_executable` (`cmake/im3e_tests.cmake`).

## CMake scripts

CMake has no private functions: once a file is included, everything it defines can be called from anywhere. Like C++ modules, which keep public headers at the module root and implementation in `src/`, scripts make what is public visible from their location and name:

- `.cmake` files at the root of a folder are public: any `CMakeLists.txt` may include them and call their functions.
- Files in a `src/` subfolder are internal: only the scripts of the parent folder use them.
- Internal functions and macros are prefixed with `im3e_internal_`, and are defined in `src/`. The prefix shows misuse where the function is called. Don't use a leading `_` instead: when a command is redefined, CMake keeps the previous one under the name prefixed with `_`, which can clash.
- Scripts that are run rather than included (`cmake -P`, or loaded by CTest through `TEST_INCLUDE_FILES`) are internal and named with a `_script` suffix. Their header comment says what runs them and with which variables.
- Public scripts include internal ones relative to their own location: `include("${CMAKE_CURRENT_LIST_DIR}/src/<name>.cmake")`. Paths to files used later, e.g. a script run by a target, use `CMAKE_CURRENT_FUNCTION_LIST_DIR` from within the function.

For example, in `cmake/code_coverage/` (not all files are listed):

```
cmake/code_coverage/
  im3e_init_code_coverage.cmake                public: im3e_init_code_coverage()...
  src/
    im3e_llvm_code_coverage.cmake              internal: im3e_internal_init_llvm_code_coverage()
    im3e_llvm_coverage_report_script.cmake     internal: run by the im3e_coverage_report target
```

*Automated:* no.

## Enforcement

Nothing below is set up yet. This section lists the options for automating the rules, to choose from later.

### Where checks could run

- **`dev.py lint`**: a new command running all checks locally, like `dev.py install`.
- **CI**: a job in `.github/workflows/cmake-multi-platform.yml` running `dev.py lint`, so that pull requests can't break the rules.
- **Editor**: VS Code runs clang-format on save already, and can show clang-tidy findings while editing (C/C++ extension).
- **Pre-commit hook**: checks before each commit. Optional, as it slows down commits.

### Tools per rule

| Rule                                       | Tool                                                                                | Notes                                                                                                                                                                                                                                                                                                                               |
| ------------------------------------------ | ----------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Formatting                                 | `clang-format --dry-run --Werror`                                                   | Straightforward. Pin the clang-format version (currently 19, bundled with the Visual Studio Build Tools), as formatting differs between versions.                                                                                                                                                                                   |
| No `using namespace std`                   | Script (regular expression) in `dev.py lint`                                        | clang-tidy's `google-build-using-namespace` allows only literal namespaces, but it would also reject `using namespace im3e;`, which `.cpp` files use. A small script matches the rule exactly.                                                                                                                                      |
| No `using namespace` in headers            | clang-tidy `google-global-names-in-headers`                                         |                                                                                                                                                                                                                                                                                                                                     |
| Qualified standard calls                   | clang's `-Wunqualified-std-cast-call` (already on, `std::move`/`std::forward` only) | No tool covers all functions. Code review.                                                                                                                                                                                                                                                                                          |
| Unprefixed fixed-width integers            | Script (regular expression) in `dev.py lint`                                        | Flag `std::u?int(8\|16\|32\|64\|ptr\|max)_t`. clang-tidy's `modernize-deprecated-headers` rejects `<stdint.h>`.                                                                                                                                                                                                                     |
| Naming                                     | clang-tidy `readability-identifier-naming`                                          | Covers case styles and the `m_` prefix. It can't check the `vk` prefix, nor reject leftover `p`/`r` prefixes, which code review catches.                                                                                                                                                                                            |
| Leading `_` on private methods             | clang-tidy `readability-identifier-naming` (`PrivateMethodPrefix: _`)               | Exact match for the rule.                                                                                                                                                                                                                                                                                                           |
| `EXPECT_THAT` instead of comparison macros | Script (regular expression) in `dev.py lint`                                        | Flag `EXPECT_`/`ASSERT_` + `EQ`, `NE`, `TRUE`, `FALSE`, `LT`, `LE`, `GT`, `GE`, `STREQ`... in test files.                                                                                                                                                                                                                           |
| No `this->` unless required                | Script (regular expression) in `dev.py lint`                                        | No clang-tidy check removes it. A script can flag every `this->` outside templates for review.                                                                                                                                                                                                                                      |
| Trailing return types                      | clang-tidy `modernize-use-trailing-return-type`                                     | Also rewrites `void` functions, unlike our convention. Either adopt `auto f() -> void` or skip this check.                                                                                                                                                                                                                          |
| Library folders                            | Script in `dev.py lint`                                                             | Walk `im3e/`: a folder that defines a target may only contain `CMakeLists.txt`, `include/`, `src/`, `data/` and, for executables, `.cpp` files; any other folder may only contain folders and `CMakeLists.txt`. `im3e_add_library` already checks library names; the script can check the other target names and the include paths. |
| Internal libraries                         | `im3e_add_internal_library`, and a script in `dev.py lint`                          | The function checks that the owner is a `STATIC` library defined beforehand, and scopes the include directories. A script can flag `im3e_*_internal_*` targets linked from outside their owner's folder, `internal/` includes in public headers, and includes of the owner's headers from an internal library.                      |
| No umbrella headers                        | Script in `dev.py lint`                                                             | Flag headers directly in an `include/im3e/` folder: public headers are always one level deeper, in `include/im3e/<path>/`.                                                                                                                                                                                                          |
| Include what you use                       | clang-tidy `misc-include-cleaner`                                                   | Would have caught the missing includes found when porting to Windows. Can report many findings at first, and may report types covered by the exception for function signatures, which would need configuring or suppressing.                                                                                                        |
| Include order                              | clang-format `IncludeCategories`                                                    | Partially configured in `.clang-format`; would need to match the groups above.                                                                                                                                                                                                                                                      |
| Paths and encoding                         | Script flagging `.string().c_str()` and `.c_str()` on paths, or code review         | Hard to check reliably without type information.                                                                                                                                                                                                                                                                                    |
| Library code                               | Code review                                                                         |                                                                                                                                                                                                                                                                                                                                     |

clang-tidy needs the compile commands of a configured build, which CMake writes to `build/<preset>/compile_commands.json`. Running it only on changed files keeps it fast enough for CI.
