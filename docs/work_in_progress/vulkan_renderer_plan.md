# Vulkan Renderer Plan

This document plans the native Vulkan renderer that will replace ANARI, with shaders written in Slang. It builds on the [Architecture Review](architecture_review.md) and changes it on a few points (see [Changes to the Architecture Review](#changes-to-the-architecture-review)).

The renderer grows through visible steps: a triangle, then a camera, planes, mouse navigation, a terrain tile, lighting, and a streamed terrain. Infrastructure is added by the first milestone that needs it, and shaped by that use. Each milestone is meant to become one GitHub issue. Its work items are roughly one commit each, and every milestone leaves the project building with its tests passing. Names of new types and folders are proposals.

- [Vulkan Renderer Plan](#vulkan-renderer-plan)
  - [Goal](#goal)
  - [Design decisions](#design-decisions)
    - [Libraries](#libraries)
    - [Shaders](#shaders)
    - [Reflection](#reflection)
    - [Renderer](#renderer)
    - [Camera](#camera)
    - [ANARI](#anari)
  - [Changes to the Architecture Review](#changes-to-the-architecture-review)
  - [Milestones](#milestones)
    - [1. Shader compilation](#1-shader-compilation)
    - [2. Triangle](#2-triangle)
    - [3. Camera and reflection](#3-camera-and-reflection)
    - [4. Planes in a scene](#4-planes-in-a-scene)
    - [5. Camera navigation](#5-camera-navigation)
    - [6. Interactive integration tests](#6-interactive-integration-tests)
    - [7. One terrain tile](#7-one-terrain-tile)
    - [8. Lighting and basic PBR](#8-lighting-and-basic-pbr)
    - [9. Streamed terrain](#9-streamed-terrain)
    - [10. Remove ANARI](#10-remove-anari)
    - [11. Background tile loading](#11-background-tile-loading)
    - [12. Screen-space level of detail](#12-screen-space-level-of-detail)
  - [Testing](#testing)
    - [Splitting `im3e_test_utils`](#splitting-im3e_test_utils)
  - [Later](#later)

## Goal

Replace `AnariFramePipeline` with a lightweight rasterizer that can take prettier effects later, then delete ANARI. The new `viewer` application has to show:

- a height map streamed as tiles, at a level of detail chosen with a property;
- planes, to show that the renderer supports different types of objects;
- one directional light and basic PBR materials;
- the map camera and its mouse navigation;
- the properties and stats panels.

Out of scope: ray tracing, real-time simulation, Python bindings, and large-terrain precision (see [Later](#later)). WebGPU will only be considered once the project is mature and published.

## Design decisions

### Libraries

| Library                    | Folder                      | Content                                                                   | Created in milestone |
| -------------------------- | --------------------------- | ------------------------------------------------------------------------- | -------------------- |
| `im3e_shader`              | `im3e/shader/`              | C++ types for compiled shaders and reflection data, shared Slang modules. | 1                    |
| `im3e_vulkan`              | `im3e/vulkan/`              | Gains shader modules, pipelines, depth images and buffers.                | exists               |
| `im3e_guis`                | `im3e/guis/`                | Gains the map camera controls.                                            | exists               |
| `im3e_render_vulkan`       | `im3e/render/vulkan/`       | Frame pipeline, object renderers and their shaders.                       | 2                    |
| `im3e_scene`               | `im3e/scene/`               | Camera, then scene content: planes, terrains, light.                      | 3                    |
| `im3e_testing_interactive` | `im3e/testing/interactive/` | Runs the integration tests that render in a window.                       | 6                    |
| `im3e_terrain`             | `im3e/terrain/`             | Tile mesh generation, then tile selection and cache.                      | 7                    |

All follow the [library folder rules](../standards/code_standards.md#library-folders). `render/` is a group folder, as described in [Families of libraries](../standards/code_standards.md#families-of-libraries), so headers are included as `<im3e/render/vulkan/...>`. `testing/` is a group folder too, created by [splitting `im3e_test_utils`](#splitting-im3e_test_utils) before milestone 6.

`im3e_vulkan` links `im3e_shader` to create pipelines from its reflection data. `im3e_shader` itself depends on neither Vulkan nor Slang, as it only holds plain data, so simulation or another backend can use it too.

`im3e_terrain` is separate from `im3e_scene` because they answer different questions. The scene says what exists, as plain data: this height map, this plane. Streaming depends on a view: which tiles this camera needs, what is cached, what is being loaded. Two views of one scene need different tiles, so tile state can't be scene state. It is also separate from the renderer because it has no GPU code, and can be unit tested without mocking Vulkan.

### Shaders

- **Compiled at build time, through CMake.** The Slang library is used by a build tool only. It is not shipped with the project or its future Python module.
- **Compiled by a small tool of ours, `im3e_shader_compiler`,** in `im3e/shader/compiler/`, built on the Slang compilation API. It writes generated C++ with the SPIR-V and the reflection data, and a dependency file, which CMake passes to the build system through `add_custom_command(DEPFILE)`. This is preferred over `slangc` because reflection needs the API (see [Reflection](#reflection)), and it replaces a separate embedding step. The same code can later become a runtime compiler in `im3e_shader`, if hot reload or user-written shaders are wanted.
- **Entry-point files are like `.cpp` files, imported modules are like headers.** A `.slang` file with entry points goes in the `SHADERS` of its target, and the CMake function adds the build step. Imported modules go in `SOURCES`, like headers: they are shown in IDEs but not compiled on their own, and the dependency file makes their users rebuild when they change.
- **Why a separate `SHADERS` list.** Both kinds of files must have the `.slang` extension, since `import` only finds modules by that name, so the extension can't tell them apart as it does for C++. Detecting entry points in CMake would read every shader at configure time and rerun CMake on each edit. Letting the tool decide doesn't work either, as the outputs of a build step must be known at configure time. The tool fails on a file without entry points, so a module listed in `SHADERS` by mistake is reported.
- **Shaders live where they are used.** Entry-point files go in the `src/` folder of their library. Modules shared between libraries go in the `include/` folder of the library that owns them, and general-purpose ones in `im3e_shader`, under `include/im3e/shader/`.
- **Imports follow the link graph.** The import paths of a shader are the include directories of its target, so a target can only import the shared modules of libraries it links, as for headers.
- **Shaders are embedded in the binaries**, so that no shader file has to be found at run time (finding X3 of the review).

### Reflection

Reflection data is produced at build time and embedded with the SPIR-V, as plain C++ data. Code creating a pipeline only states what the shader can't know: the render state and the attachment formats.

| Written by hand today                  | Comes from reflection                                  | Milestone |
| -------------------------------------- | ------------------------------------------------------ | --------- |
| Shader stages and entry point names    | Entry points of the compiled shader                    | 3         |
| Pipeline layout, push constant ranges  | Parameters of the shader                               | 3         |
| C++ struct matching the push constants | Generated struct, with `static_assert`s on its offsets | 4         |
| Vertex input attributes                | Vertex inputs of the entry point                       | 7         |
| Descriptor set layouts                 | `ParameterBlock<T>` parameters of the shader           | 8         |

The tool uses the Slang reflection API rather than `slangc -reflection-json`. The JSON would need a parser for a format we found no specification for, and the Slang user guide directs reflection users to the API.

### Renderer

- **Dynamic rendering** rather than render pass objects. It is core in Vulkan 1.3, which the device already requires.
- **The pipeline owns its color and depth images, in the format of the output image.** Rendering in the output format avoids quantizing colors to UNORM before they are encoded to sRGB, which caused banding in dark colors. `IFramePipeline::resize` takes the output format for this. The output image of `ImguiRenderPanel` has the `COLOR_ATTACHMENT` usage, so that the color image can be resolved into it (see MSAA below).
- **Geometry comes from the shader until real data needs a buffer.** The triangle and planes are generated in the vertex shader from `SV_VertexID`. Terrain tiles are the first use of buffers.
- **Push constants carry per-draw data.** Vulkan only guarantees 128 bytes, so data shared by a frame moves to a parameter block when lighting needs it.
- **Each object type has a small private renderer** (plane, terrain) inside `im3e_render_vulkan`, with its own shader and pipeline. New object types add one.
- **Uploads are recorded in the frame's command buffer.** The device has a [single queue](../architecture/vulkan.md#known-limitations), so a separate transfer path would not gain anything yet.
- **Anti-aliasing is MSAA, from milestone 4.** The color and depth images the pipeline owns are multisampled, and dynamic rendering resolves the color image directly into the output image (`resolveImageView`). With a sample count of 1, the color image is blitted to the output image instead. The sample count is render state, given at pipeline creation like the attachment formats. It comes from `VulkanRenderConfig`, given to `createVulkanRenderEngine` and shared by the frame pipelines of the engine.
- **Y is flipped in the projection matrix**, so that NDC point down as in Vulkan, as described in [Projection matrices](../standards/math_conventions.md#projection-matrices). Viewports keep a positive height.

### Camera

The camera is created by the application and given to the frame pipeline, so that it can be configured, driven from outside (controllers, animation, GUI), and shared between views, e.g. two render panels comparing two visualizations of one scene. Only what describes the camera itself is shared. What depends on a viewport is computed by each view.

- **The camera holds its pose and its lens:** position and orientation, vertical field of view, near and far distances, published as properties. It has no aspect ratio, so that views of different sizes can share it. The field of view is vertical: a wider view shows more to the sides.
- **Per-view values are computed, not stored.** The projection matrix, the view frustum and the rays through NDC positions are free functions of the camera and an aspect ratio, in `im3e_scene`. Each user computes them from its own viewport: the frame pipeline to render and cull, the input handling of a render panel to navigate. Rays are created in `im3e_utils` from an inverse projection matrix, which works for any projection, including a future orthographic one. Camera rays are created in view space, then transformed to world space with the pose of the camera: inverting the view-projection matrix instead loses precision when the camera is far from the world's origin. The lens parameters are grouped, so that other projections have a place to go. They are added with their first users: the projection matrix with the frame pipeline, the rays with navigation in milestone 5, the frustum with tile selection in milestone 9.
- **The orientation is a quaternion.** Direction, up and right are derived from it, so they stay orthonormal, and the camera can be animated like other objects of the scene. They remain visible as read-only properties. The pose is published as a position property and a quaternion orientation property, and the camera computes its view matrix from them. A camera has no scale.
- **No change callback.** The current camera takes a single `onChanged` callback, set by its creator, which can't serve several readers. The new camera has none: the frame pipeline reads it and computes its matrices every frame. Change notification is added when a reader needs it, through the property system.
- **The camera is the only state of navigation** (milestone 5). Navigators read the pose of the camera, change it and write it back. Neither they nor the camera controls keep a copy of it: no target point, distance, heading or tilt. Controls can then be swapped, several can drive one camera, and edits made to the camera in the GUI are kept by the next navigation. Controls only publish settings as properties, such as speeds and the tilt range.
- **Navigators in the scene, mouse bindings in the GUI.** A navigator moves an `ICamera` in one way, and only holds settings. `MapCameraNavigator`, in `im3e_scene`, pans, orbits and changes the distance to a target on the ground, so that other controls, animations and tests can move a camera the same way. Other kinds of navigation, e.g. for point clouds, will be other navigators, as panning means something else for them. They share no interface until something needs one. The map camera controls, in `im3e_guis`, implement `IGuiEventListener`: they map mouse input to a `MapCameraNavigator`, and give it the aspect ratio of the viewport size of each event, so they don't depend on a viewport. The application creates them and gives them to the render panel, which owns them, so the panel doesn't need to know cameras. Mouse bindings leave the renderer.
- **The ground is a horizontal plane, at height 0 by default, for now.** Pan drags the point under the cursor along it. Orbiting and changing the distance use a target: the point where the forward direction meets the ground, or a point in front of the camera at 10 times its height above the ground, if the ground is farther or isn't met. A limit relative to the height adapts to the scale of the scene. Picking the scene under the cursor is planned for later (see [Later](#later)).
- **Per-view work, shared caches.** Work that depends on a frustum, such as tile selection, is done per view, as a wider view needs more tiles. Caches shared between views, such as loaded tiles, serve the requests of all views.
- **The current camera moves to ANARI.** `ICamera`, `PerspectiveProjection`, `ViewTransform`, `MapCameraController` and `MockCamera` are only used by `im3e_anari`. They become private to it, and are deleted with it in milestone 10. The new camera classes take their names in `im3e_scene`, without a suffix to remove later. `MapCameraController` is replaced by `MapCameraNavigator`, which keeps no pose, and the map camera controls.

### ANARI

- **Frozen.** `im3e/anari/` stays where it is and is not moved to `im3e/render/anari/`, or ported to the new scene.
- **Deleted at parity** (milestone 10).
- Logic the new renderer needs is rewritten in the new libraries, leaving ANARI untouched. The temporary duplication disappears with the deletion.
- Code that only ANARI uses moves into `im3e_anari` when the new libraries need its names, such as the current camera classes (see [Camera](#camera)).
- ANARI still has to compile when shared interfaces change, such as `IFramePipeline`. Changes to those are best kept for after milestone 10 where possible. Milestone 4 needed one: `IFramePipeline::resize` takes the output format, and `AnariFramePipeline` was updated for it.

## Changes to the Architecture Review

| Review                                                                       | This plan                                                                                                                                                         |
| ---------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Step 5: renderer-neutral interfaces replace `IAnari*`, ANARI is one backend. | No neutral interfaces and no `im3e_render_api` until a second backend exists. The review's own argument against early abstractions applies.                       |
| Step 5: the new renderer is validated by image comparison with ANARI.        | ANARI uses ray tracers (`visrtx`, `helide`), so a rasterizer can't match it pixel for pixel. Comparison is visual, and tests check the new renderer's own output. |
| Step 4: logic moves out of `AnariHeightField` and `AnariWorld`.              | The logic is rewritten in new libraries, and ANARI is left as it is until it is deleted.                                                                          |
| Target architecture: `im3e_render_anari`.                                    | Never created.                                                                                                                                                    |
| Target architecture: quad tree in `im3e_terrain`.                            | Kept, but only moved in milestone 10, as ANARI uses it until then.                                                                                                |
| Step 1: split `im3e_test_utils` into helpers and fixtures (finding T1).      | Split into three libraries under `im3e/testing/` before milestone 6 (see [Splitting `im3e_test_utils`](#splitting-im3e_test_utils)).                              |
| Open question: WebGPU as the main native API.                                | Closed for now: the renderer is Vulkan.                                                                                                                           |

Once this plan is accepted, the review's roadmap should point to it.

## Milestones

| #   | Milestone                     | Depends on | What can be observed                                                 |
| --- | ----------------------------- | ---------- | -------------------------------------------------------------------- |
| 1   | Shader compilation            |            | A `.slang` file builds like a `.cpp` file.                           |
| 2   | Triangle                      | 1          | A triangle in the viewer and in a headless test.                     |
| 3   | Camera and reflection         | 2          | Moving the triangle by editing the camera in the GUI.                |
| 4   | Planes in a scene             | 3          | Two intersecting planes, with correct depth, editable in the GUI.    |
| 5   | Camera navigation             | 4          | Orbiting the planes with the mouse.                                  |
| 6   | Interactive integration tests | 5          | An integration test of the planes, navigated and edited in a window. |
| 7   | One terrain tile              | 4          | The coarsest tile of a real height map.                              |
| 8   | Lighting and basic PBR        | 7          | Lit plane and terrain, with editable materials.                      |
| 9   | Streamed terrain              | 7          | Navigating a full height map, with a level of detail property.       |
| 10  | Remove ANARI                  | 5, 8, 9    | ANARI is gone from the code, the build and the dependencies.         |
| 11  | Background tile loading       | 9          | Tile loading no longer stalls frames.                                |
| 12  | Screen-space level of detail  | 11         | Detail depends on the distance to the camera.                        |

Mouse navigation comes after the planes, as a single triangle facing the camera gives it little to show: until milestone 5, the camera is moved by editing its properties. Milestone 6 also depends on [splitting `im3e_test_utils`](#splitting-im3e_test_utils), a separate issue. It comes before the terrain milestones so that their integration tests can be evaluated in a window, but none of them strictly needs it. Milestones 8 and 9 can be done in either order. Milestones 11 and 12 are not needed to remove ANARI.

### 1. Shader compilation

**Goal:** a `.slang` file listed in a target's shaders is compiled to SPIR-V and embedded in that target, with the same incremental behaviour as a `.cpp` file.

Work:

1. Make the Slang library available through Conan: `recipes/slang` packages the official release binaries for Windows and Linux.
2. Create `im3e_shader`, with the C++ type that gives access to a compiled shader.
3. Create `im3e_shader_compiler` in `im3e/shader/compiler/app/` (see [Executables](../standards/code_standards.md#executables)), which compiles one file with the Slang API, with all its entry points in one SPIR-V module.
   - It writes a `.h` and a `.cpp` that give access to the SPIR-V through the type of `im3e_shader`, and a dependency file listing the imported modules. Outputs are only rewritten when their content changes.
   - It prints the diagnostics of Slang as they are, with the file, line and column of each error, and returns non-zero on error.
   - `test_im3e_shader_compiler` tests it, with an `add_custom_command` written by hand for now. The command runs the tool with the `bin/` folder of Slang on the `PATH`, as Slang loads `slang-glslang` and its modules from its own folder.
   - The tests also read the dependency file: it must list the shader and the module it imports, with the generated files as targets. Escaping is tested in work item 4, with folders whose names have a space.
   - CTest tests run the tool on invalid inputs (a missing file, a module without entry points, a Slang error, an invalid function name), and check that it prints the error and returns non-zero. Two more run it successfully, with a function in a namespace and in the global namespace.
   - The tool is in the coverage report, from its runs under CTest. Its runs during the build aren't reported, as the coverage data of the build is deleted before the tests run.
   - Its arguments are parsed with CLI11, which also reads them as UTF-8 on Windows, where `argv` uses the process code page.
4. Add `cmake/im3e_shaders.cmake`, and give `im3e_add_library` and the test target functions a `SHADERS` argument for the `.slang` files with entry points. It replaces the command written by hand. Debug builds keep shader debug information.
   - A CTest test builds a small CMake project with two shaders, one importing a module, changes the module, and checks that only the importing shader is compiled again. The project has no C++ language, so the function must also be able to add the build step without a C++ target. Its folders have a space in their names, so that the build tool reads escaped paths from the dependency files.
5. Add a shared module to `im3e_shader`, and pass the include directories of the target to the tool as import paths, which hold the shared module folders of linked libraries.
6. Describe where shaders go in the [code standards](../standards/code_standards.md).

**Done when:**

- A unit test checks the SPIR-V magic number of an embedded shader that imports a shared module.
- Editing that shared module rebuilds only the shaders that import it.
- All Windows and Linux presets build.

### 2. Triangle

**Goal:** the whole path works, from a Slang shader to the screen and to a headless test. The triangle's vertices are hard-coded in its vertex shader.

Work:

1. Remove the ray tracing extensions. A rasterizer doesn't need them, and requiring them rejects many GPUs and CPU implementations such as lavapipe. Nothing uses them, so they are added back with their first user. Device selection checks instead that the device supports Vulkan 1.3.
2. Enable `dynamicRendering`, and add the Vulkan functions this milestone uses to the loader tables and `MockVulkanFunctions`.
3. Add shader modules and a minimal graphics pipeline to `im3e_vulkan`: no vertex input, no depth, empty pipeline layout.
4. Create `im3e/render/vulkan/`, with a frame pipeline implementing `IFramePipeline` that draws the triangle in its own color image and blits it to the output image. Handle `resize`.
5. Add a headless integration test with `PipelineIntegrationTest`, checking pixels inside and outside the triangle.
6. Create the `viewer` application in `applications/viewer/`, with the render and stats panels.

**Done when:**

- The viewer shows the triangle, and resizing the panel produces no validation errors.
- The integration test passes.
- `im3e_render_vulkan` doesn't link ANARI.

### 3. Camera and reflection

**Goal:** the triangle sits in the world, seen through a camera that the application creates, shares with the frame pipeline and edits in the GUI. Pipelines are created from reflection data. Mouse navigation waits for milestone 5.

Work:

1. Add entry points and push constants to the reflection output of the tool.
2. Create pipeline layouts and shader stages from reflection data in `im3e_vulkan`.
3. Move `ICamera`, `PerspectiveProjection`, `ViewTransform`, `MapCameraController` and `MockCamera` into `im3e_anari`, as private classes. Their unit tests go with them, in a unit test executable of `im3e_anari`. Nothing changes in behaviour.
4. Add the new `ICamera` to `im3e_scene`, as described in [Camera](#camera): pose and lens properties, and the view matrix computed from the pose.
5. Pass an `ICamera` to the frame pipeline, and push its view-projection matrix, computed with the aspect ratio of the viewport, with Y flipped.
6. Show the camera properties in a properties panel of the viewer.
7. Test the view matrix of the camera, and the matrix pushed by the frame pipeline.

**Done when:**

- Editing the position and orientation of the camera in the viewer moves the triangle.
- Unit tests check the reflection output of a known shader.
- Unit tests check the view matrix of the camera for known poses.
- An integration test checks the image from two camera positions.
- `im3e_render_vulkan` has no hand-written pipeline layout.
- The camera of `im3e_scene` has no aspect ratio.

### 4. Planes in a scene

**Goal:** the first real object type, in a scene owned by the application (finding O2 of the review).

Work:

1. Add a scene to `im3e_scene` that holds planes, each with a position, an orientation, a size and a color published as properties.
   - The scene holds one typed collection per object type: `IScene` creates and lists `IPlane`s, and milestone 7 adds terrains. Each collection goes to its own renderer, so the frame pipeline never asks what type an object is. There is no common `ISceneObject` base, or `IMesh` shared by all types, until code needs to treat objects generically. Planes and terrains have no mesh in the scene: plane corners come from the vertex shader, and terrain meshes are built per view.
   - Like `ICamera`, a plane stores its pose in properties and has typed setters and getters, including `getColor()`, so that the renderer doesn't look up properties by name. It doesn't return a mutable `Transform&`: edits through it would bypass the properties and any future change tracking. The color becomes a material in milestone 8.
   - A plane lies in its local XZ plane, centered on its origin, facing local +Y. Size is a 2D property along local X and Z, so there is no scale.
   - `PropertyGroup` takes its children at construction, so a scene group can't list planes added later. Decide how the properties panel shows the planes: a group per plane, or children that can be added to a group.
   - Matrices are computed every frame from the properties, with no change tracking: a few matrices per object cost far less than a frame. Change tracking comes with the first change that triggers expensive work, such as the uploads of milestone 7.
2. Have the frame pipeline take a scene and a camera.
3. Generate the C++ struct matching the push constants of a shader, with `static_assert`s on its offsets. The per-draw data of a plane is the first to need more than one matrix.
4. Add the private plane renderer, with its corners generated in the vertex shader. Generating them as a grid of 2 vertices per side (one quad, two triangles) from `SV_VertexID`, with the number of vertices per side as a parameter, keeps the [grid terrain option](#7-one-terrain-tile) open: a flat plane is a grid with zero heights.
5. Support depth images and add a depth attachment. Barriers currently hard-code the color aspect in [vulkan_command_buffer.cpp](../../im3e/vulkan/lib/src/vulkan_command_buffer.cpp).
6. Add MSAA, as described in [Renderer](#renderer): multisampled color and depth images, resolved into the output image, and the sample count in pipeline creation. The render engine takes the sample count in a `VulkanRenderConfig` when it is created, 4 by default, and lowers it to the highest count the device supports for both color and depth attachments (`framebufferColorSampleCounts` and `framebufferDepthSampleCounts`).

**Done when:**

- The viewer shows two intersecting planes with correct depth, and they can be edited in the properties panel.
- An integration test checks pixels on both sides of the intersection.
- An integration test checks that a pixel on the edge of a plane blends the plane and background colors, and that it doesn't with a sample count of 1.
- Unit tests cover the scene, and the scene doesn't include any renderer or graphics API header.
- `im3e_render_vulkan` has no hand-written push constant struct.

### 5. Camera navigation

**Goal:** the planes can be orbited, panned and zoomed with the mouse, by map camera controls that keep no state of their own, as described in [Camera](#camera).

Work:

1. Add ray creation from an inverse projection matrix and an NDC position to `im3e_utils`. NDC y points down, as in the projection matrices of the project, so the positions of GUI events are used as they are. Rays start on the near plane, at depth 1 as depth is [reversed](../standards/math_conventions.md#reversed-depth), and their direction goes through a point at depth 0.5. The far plane, at depth 0, is avoided: it is infinitely far for an infinite projection, and far from the camera with the far distance of 1,000,000.
2. Add the rays through NDC positions of a camera for an aspect ratio to `im3e_scene`, next to `calculatePerspectiveProjection`. They are created in view space, then transformed to world space with the pose of the camera (see [Camera](#camera)). They start at the position of the camera rather than on the near plane, which can be below the ground when the camera is close to it.
3. Add `MapCameraNavigator` to `im3e_scene`, which changes the pose of an `ICamera`:
   - `pan`, from two NDC positions and an aspect ratio: the position moves so that the ground point under the first position ends up under the second one, and the orientation doesn't change. Ground points are limited to 10 times the height of the camera, also for positions that show the sky, so that the camera doesn't jump when dragging close to the horizon;
   - `scaleDistance`, by a factor: the camera moves closer to its target or farther from it, no closer than its near distance, and the orientation doesn't change. It isn't called zoom, which is kept for a change of focal length;
   - `orbit`, by heading and tilt changes: the camera turns around its target, about the world's Y axis and its right axis. The tilt, the angle between the forward direction and straight down, stays within the range of the navigator's configuration, at most 84° so that the target remains a ground point. Looking above the horizon would need another navigator. Orbiting removes any roll.
   - The height of the ground is part of the configuration, and the target is defined in [Camera](#camera).
4. Add the viewport size to `IGuiEventListener::MouseMoveEvent`, set by `ImguiRenderPanel`, so that listeners can compute the aspect ratio. `AnariMapCamera` ignores it.
5. Add the map camera controls to `im3e_guis`: an `IGuiEventListener` that moves an `ICamera` with a `MapCameraNavigator`, with the bindings of `AnariMapCamera` (left drag pans, Ctrl + left drag orbits, the wheel changes the distance), and its settings published as properties: orbit and wheel speeds, and the tilt range.
6. Give the controls to the render panel of the viewer, and show their settings in the properties panel.
7. Update [Camera](../architecture/camera.md) to describe the new camera and its controls, and mark the current one as used by ANARI only, until milestone 10.

**Done when:**

- The planes can be orbited, panned and zoomed in the viewer, and the camera properties edited in the GUI are kept by the next navigation.
- Unit tests compute the rays of one camera for two aspect ratios, and of a camera far from the world's origin.
- Unit tests cover the navigator with a real camera, including roll removal, the tilt range, and a forward direction that doesn't meet the ground.
- Unit tests cover the bindings of the controls, with mouse events.
- The navigator and the controls store no camera pose.

### 6. Interactive integration tests

**Goal:** any integration test that renders can also be run in a window, to navigate its scene, edit its properties, and debug or profile it with tools such as Nsight Graphics or RenderDoc. Many rendering features, such as tile streaming or level of detail selection, are best judged by looking at them while moving around, which pixel checks can't do.

Tests stay in the integration test executable of their library, and are chosen with the filter of GoogleTest, so this scales with the number of libraries and tests:

```
integration_im3e_render_vulkan --gtest_filter=VulkanFramePipelineIntegration.drawsPlanes --interactive
```

This avoids a design where every test registers in one list, shown by one application: it puts all integration tests in one executable, and makes them tedious to browse. GoogleTest already names each test by executable, suite and name, and IDE extensions such as C++ TestMate for VS Code show them as a tree and launch one with extra arguments.

Requires [splitting `im3e_test_utils`](#splitting-im3e_test_utils) first, so that the new library is created in its final place, and the test functions already choose the GoogleTest `main`.

Work:

1. Have `PipelineIntegrationTest` run its frames through a runner interface, with a headless runner as the default, so that `im3e_testing_vulkan` doesn't depend on a GUI.
2. Let tests give the fixture their scene and camera, so that a runner can show them. Tests that don't still run in a window, without navigation or properties.
3. Create `im3e_testing_interactive` in `im3e/testing/interactive/`, with a windowed runner: a window with a render panel running the test's pipeline, the properties and stats panels, and the map camera controls of milestone 5 on the test's camera. The pipeline is resized with the panel. The library is named after what a test executable gains by linking it rather than after the GUI it uses.
4. Add a GoogleTest `main` to `im3e_testing_interactive`, which installs the windowed runner when `--interactive` is given. The test is reported as skipped once the window is closed, as its checks don't apply to an image that was resized and navigated.
5. Give `im3e_add_integration_tests_executable` an `INTERACTIVE` option that links this `main` instead of `gtest_main`, and use it for `integration_im3e_render_vulkan`. Executables without the option, and runs without `--interactive`, don't create a window, so headless runs such as CI are unchanged.
6. Describe how to run a test interactively in the development documents, including a VS Code launch configuration that asks for the test filter.

**Done when:**

- The integration test of the planes of milestone 4 runs in a window with `--interactive`, can be navigated, and its planes can be edited in the properties panel.
- Without `--interactive`, the integration tests create no window and pass as before.
- A frame of an interactive test can be captured with Nsight Graphics.
- Unit tests cover the choice of runner from the arguments.

### 7. One terrain tile

**Goal:** real data on screen: the coarsest tile of a height map, which covers the whole map. Tile shading only needs to make the shape readable at this point, for example by showing normals as colors.

**Decide first: CPU meshes or a shared grid.** The work items below assume the current approach, used by the ANARI viewer: one mesh per tile, built on the CPU. The other option is that every tile draws the same grid, generated from `SV_VertexID` or stored once, and the vertex shader reads heights from a per-tile texture (as in geometry clipmaps or CDLOD). The plane of milestone 4 is then the zero-height case of the terrain shader.

|                                | CPU meshes                                  | Shared grid and height texture                                         |
| ------------------------------ | ------------------------------------------- | ---------------------------------------------------------------------- |
| Upload per tile                | Positions (3 floats per sample) and indices | 1 float per sample                                                     |
| Buffers                        | Vertex and index buffers per tile           | One grid for all tiles, or none                                        |
| Invalid samples                | Skipped when building the mesh              | Handled on the GPU, by discarding fragments or collapsing triangles    |
| Needed in `im3e_vulkan`        | Buffers, vertex inputs from reflection      | Images, samplers and descriptor sets, moved up from milestone 8        |
| Level of detail (milestone 12) | A separate mesh per level                   | Simpler morphing between levels, and skirts                            |
| Unit testing                   | Meshes checked on the CPU                   | More of the logic is in shaders, so it is covered by integration tests |

With the grid, work items 1 to 3 become height textures and descriptors, and vertex inputs from reflection wait for their first user.

Work:

1. Create `im3e_terrain`, with tile mesh generation from an `IHeightMapTileSampler`: positions and indices, skipping invalid samples. Based on [anari_height_field_tile.cpp](../../im3e/anari/src/anari_height_field_tile.cpp), which doesn't change.
2. Add what this tile needs to `im3e_vulkan`: device-local vertex and index buffers, a staging upload recorded in a given command buffer, and buffer barriers.
3. Add vertex inputs to the reflection output, and use them in pipeline creation.
4. Add terrains to the scene, with change tracking so that the renderer knows when to upload. Version counters compared at frame boundaries are recommended over notifications, as the renderer syncs once per frame.
5. Add the private terrain renderer and its shader. Tiles only have positions, so normals are computed in the fragment shader from position derivatives.
6. Have the viewer load the height map given on the command line, rather than a hard-coded path as in the ANARI viewer.

**Done when:**

- The viewer shows the tile of a real height map, next to a plane.
- Unit tests with `MockHeightMap` cover mesh generation, including invalid samples.
- An integration test renders a small synthetic height map and checks its pixels.
- `im3e_terrain` doesn't link Vulkan.

### 8. Lighting and basic PBR

**Goal:** planes and terrain are lit by a directional light, with basic PBR materials. Based on the GLSL BRDF of a previous project.

Work:

1. Add a directional light to the scene, and a material (base color, metallic factor, roughness factor, emissive factor) to planes and terrains, published as properties.
2. Port the BRDF from GLSL to a Slang module, imported by the plane and terrain shaders.
3. Move data shared by the frame (camera, light) to a parameter block backed by one buffer per frame in flight. Camera, transform, light and material together exceed the 128 bytes of push constants that Vulkan guarantees, while transform and material alone fit, so they stay per-draw push constants. `prepareExecution` has no frame index, so the pipeline counts frames itself, using the count from `resize`.
4. Add descriptor set layouts from reflection, and the descriptor allocation this needs, to `im3e_vulkan`.

**Done when:**

- Changing the light and the materials in the properties panel updates the viewer.
- An integration test checks the shading of a plane for known light directions and materials, including an emissive one.

### 9. Streamed terrain

**Goal:** the viewer navigates a full height map, as the ANARI viewer does. Based on [anari_height_field.cpp](../../im3e/anari/src/anari_height_field.cpp), which doesn't change.

Work:

1. Add the view frustum of a camera for an aspect ratio to `im3e_scene`, as a free function next to the projection matrix, with unit tests for two aspect ratios.
2. Add tile selection from a `ViewFrustum` and a level of detail to `im3e_terrain`, using the quad tree of `im3e_geo`, and publish the level of detail as a property.
3. Add the tile cache: a fixed number of slots, reuse of tiles that are still loaded, and tiles to add and remove as output.
4. Remember empty tiles. Today a tile with no valid data is read again every frame, as `load` returns false and nothing records it.
5. Fix the culling problem noted in `AnariHeightField::updateAsync`: when zoomed out and switching levels of detail, some visible tiles are missing.
6. Add a GPU tile pool to the terrain renderer. Tile buffers are only reused once no frame in flight can use them.
7. Add stats spans.

**Done when:**

- The new viewer and the ANARI viewer show the same terrain, in a visual comparison from similar camera positions. The comparison is approximate: the two viewers have separate cameras, and the ANARI viewer isn't tested well enough to be a strict reference.
- Unit tests with `MockHeightMap` cover selection, reuse, eviction and empty tiles.
- Navigating and changing the level of detail produce no validation errors.

### 10. Remove ANARI

**Goal:** the new renderer is the only one.

Work:

1. Save screenshots of the ANARI viewer as a reference, in the GitHub issue rather than in the repository.
2. Delete `im3e/anari/` and `applications/anari/`, which also deletes the previous camera classes moved there in milestone 3.
3. Remove `recipes/anari`, the requirement in `conanfile.py`, `find_package(anari REQUIRED)`, and the ANARI parts of `cmake/im3e_runtime_dlls.cmake`.
4. Move the quad tree from `im3e_geo` to `im3e_terrain`.
5. Update the [architecture documents](../architecture/index.md), including [Camera](../architecture/camera.md), which no longer describes the previous camera.

**Done when:**

- A search for `anari` in code and build files finds nothing.
- All presets build from a clean Conan install.

### 11. Background tile loading

**Goal:** reading tiles no longer stalls frames. Tiles are currently read during `prepareExecution`, despite the name `updateAsync`.

Work:

1. Load tiles and generate their meshes on a worker thread. `IHeightMap` makes no thread-safety promise, so the worker should be the only user of the height map.
2. Hand finished tiles to the terrain renderer, and keep drawing the existing tiles until they arrive.
3. Limit the amount of data uploaded per frame.

**Done when:**

- Unit tests cover cancelling and replacing pending requests.
- The stats panel shows no tile reads on the render thread.

### 12. Screen-space level of detail

**Goal:** the level of detail of each tile depends on its screen-space error, replacing the single level chosen by a property.

Work:

1. Select tiles by screen-space error in `im3e_terrain`.
2. Hide the cracks between neighbouring tiles of different levels, with skirts or stitched indices.

**Done when:**

- Unit tests cover selection for known camera positions.
- No cracks are visible while navigating.

## Testing

- **Integration tests are headless, from milestone 2.** `createDevice` works without a window, and `DeviceIntegrationTest` already uses it that way. `PipelineIntegrationTest` runs an `IFramePipeline` into an image and checks pixels and pixel regions with a tolerance. Checked pixels stay away from edges, which MSAA blends, unless the test is about the edges. Validation errors are logged as errors, which fail the tests.
- **Integration tests run in CI on Linux, from milestone 2,** on lavapipe with the validation layer. Tests that open a window are labelled `display` and excluded (see [GitHub Actions](../development/github_actions.md#_buildyml)).
- **Unit tests** use `MockVulkanFunctions` and the mocks of each library, and run without a GPU.
- **Integration tests that render can run in a window, from milestone 6**, to evaluate features by navigating them, and to debug or profile them. The headless checks remain the automated tests.
- Comparing whole images against stored references can be added if pixel checks turn out not to be enough.

### Splitting `im3e_test_utils`

`im3e_test_utils` is used as it is until milestone 6. Before that milestone, a separate issue splits it into a group of libraries, which closes finding T1 of the review: today every test links Vulkan, GLFW and ImGui through it, including the unit tests of `im3e_utils`.

- **`im3e_testing_core`** in `im3e/testing/core/`: the GoogleTest names imported into `im3e` (`test_utils.h`), printers and matchers for GLM and standard types, `IntegrationTest`, and the test output path helper. Depends on GoogleTest, glm, fmt and `im3e_utils`.
- **`im3e_testing_vulkan`** in `im3e/testing/vulkan/`: printers for Vulkan types, `DeviceIntegrationTest` and `PipelineIntegrationTest`, and later the runner interface of milestone 6 and the benchmark runner. Depends on `im3e_testing_core` and `im3e_vulkan`.
- **`im3e_testing_interactive`** in `im3e/testing/interactive/`, created by milestone 6: the windowed runner and its GoogleTest `main`. Depends on `im3e_testing_vulkan` and `im3e_guis`.

Design points:

- **`vulkan` and `interactive` stay separate.** `im3e_guis` depends on `im3e_vulkan`, so Vulkan fixtures that linked it would make the integration tests of `im3e_vulkan` link a library built on top of it. Executables without the `INTERACTIVE` option of milestone 6 must also not link GLFW and ImGui.
- **`im3e_guis` is dropped.** `im3e_test_utils` links it publicly, but none of its files includes a header of it.
- **The GoogleTest `main` comes from the test functions.** `im3e_test_utils` links `GTest::gtest_main` publicly, so every test executable gets its `main`, and `im3e_testing_interactive` couldn't provide another one. `im3e_add_unit_tests_executable` and `im3e_add_integration_tests_executable` link `gtest_main` instead, and milestone 6 makes the second one link the interactive `main` when asked.
- **`IntegrationTest` needs the loggers of `im3e_utils`**, so `im3e_testing_core` links `im3e_utils`, and the unit tests of `im3e_utils` use a test library built on top of the library they test. That is much less than today. `IntegrationTest` can move to a library of its own if that becomes a problem.
- **The issue touches every test.** About 80 files include `<im3e/test_utils/...>` or link `im3e_test_utils`, and the [code standards](../standards/code_standards.md#tests) and architecture documents name them.

## Later

Not part of this plan, but known to be coming:

- **Precision on large terrains.** Depth precision and floating-point precision will both become problems, and need a design for coordinate spaces, including how GPS or equivalent coordinates fit in when overlaying data from different sources.
- **Picking the ground under the cursor.** Navigation uses the horizontal plane at height 0 (milestone 5), so the point under the cursor slides when the ground is higher or lower, as over terrain. A drag should pick the scene once, when it starts, and drag along the horizontal plane at the height of the picked point: picking at every move makes the plane jump as the ground under the cursor changes. Picking can intersect rays with the scene on the CPU, planes exactly and terrain with the height map and its quad tree, or read the depth buffer back. `IGuiEventListener` then needs an event for the start of a drag. The same pick can give the target to orbit around and move towards.
- **Compute shaders and simulation.** Compute pipelines are added to `im3e_vulkan` with their first user. `im3e_shader` and the reflection path already work for them.
- **Prettier rendering effects**, such as shadows or image-based lighting, as new features of the renderer.
- **Post-process or temporal anti-aliasing** (FXAA, SMAA, TAA), if MSAA isn't enough. MSAA only smooths geometric edges: distant terrain can still shimmer from shading aliasing, e.g. normals computed per fragment from position derivatives.
- **Benchmarks of integration tests**, as a third runner in `im3e_testing_vulkan`, next to the headless and windowed ones of milestone 6: rendering a number of frames headless and reporting GPU timings from timestamp queries.
- **WebGPU**, once the project is mature and published.
