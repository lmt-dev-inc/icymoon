# Vulkan

This document gives an overview of `im3e_vulkan`, the library that holds the Vulkan code of the project: its role, its main abstractions and the design choices behind them. The headers document the functions themselves. It ends with the known limitations, as input for the planned Vulkan renderer.

- [Vulkan](#vulkan)
  - [Overview](#overview)
  - [Public headers](#public-headers)
    - [Interfaces and helper functions](#interfaces-and-helper-functions)
  - [Device creation](#device-creation)
  - [Function loading](#function-loading)
  - [Memory and images](#memory-and-images)
  - [Commands and synchronization](#commands-and-synchronization)
  - [Lifetimes of GPU resources](#lifetimes-of-gpu-resources)
  - [Frame pipelines](#frame-pipelines)
  - [Tests](#tests)
  - [Known limitations](#known-limitations)

## Overview

[im3e/vulkan/](../../im3e/vulkan/) is the GPU layer of the project. It is the only library that creates Vulkan objects behind interfaces; the GUI, the renderers (ANARI and the native Vulkan renderer, see [Vulkan renderer](index.md#vulkan-renderer-im3e_render_vulkan)) and the integration test fixtures use these interfaces. The lower-level libraries (utilities, properties, scene, geo) don't depend on Vulkan.

It follows the layout of [Library folders](../standards/code_standards.md#library-folders):

```
im3e/vulkan/                group
  lib/                      im3e_vulkan
    include/im3e/vulkan/    public headers
    src/                    implementation, private interfaces (IVulkanLoader, IVulkanMemoryAllocator)
  mock/                     mock_im3e_vulkan: mocks of the public interfaces, for the tests of any library
  test/
    common/                 test_common_im3e_vulkan: mocks of the private interfaces, for the tests of im3e_vulkan
    unit/                   test_im3e_vulkan
    integration/            integration_im3e_vulkan
```

### Interfaces and helper functions

An interface only declares the functions that need the state of its implementation. A function that can be written with the public functions of an interface is a free function taking the interface, rather than a member of it. For example, creating a fence only needs the Vulkan device and function tables of `IDevice`, so it is a free function of `sync_utils.h`, while the image factory and the command queue are owned by the device, so they stay members of `IDevice`.

This keeps the interfaces and their mocks small, and keeps `device.h` from including the headers of every helper, such as `im3e_shader` for shader modules. Tests check the helpers through the Vulkan calls they make, as for any other Vulkan code.

The headers form three levels, so that each one includes the headers it needs without cycles:

1. `utils.h` holds what the interfaces themselves use. It doesn't depend on any interface of `im3e_vulkan`.
2. The interface headers: `device.h`, `image.h`, `command_buffer.h`, `frame_pipeline.h`.
3. Helpers built on the interfaces, in headers named after what they cover, with a `_utils` suffix, such as `sync_utils.h`. A header named after the interface, such as `device_utils.h`, is avoided, as most helpers take an `IDevice` and it would collect unrelated functions.

Helpers are implemented in `.cpp` files rather than inline: the work Vulkan does in them, such as creating an object or waiting for the GPU, costs far more than calling the helper. Only trivial functions and templates are defined in headers.

## Device creation

`createDevice` creates the whole Vulkan stack: instance, physical device selection and logical device.

- **Vulkan 1.3** is required. New pipelines use dynamic rendering rather than `VkRenderPass` objects, which only the ImGui back-end still uses.
- **Validation:** in debug, the instance enables the Khronos validation layer and forwards its messages to the logger at their severity, so validation errors make integration tests fail. When the layer isn't installed, the device is created without it and a warning is logged.
- **Physical device selection** keeps the devices that support the requirements, and prefers discrete GPUs, then integrated GPUs, then the others, such as CPU implementations.

## Function loading

The whole project is compiled with `VK_NO_PROTOTYPES`: no code calls Vulkan through symbols exported by the Vulkan library. Every call goes through the function tables of `vulkan_functions.h`, which the device provides.

A private loader opens the system Vulkan library at run time and fills these tables, including the functions VMA needs. This keeps Vulkan an optional run-time dependency, and makes every Vulkan call mockable in unit tests.

## Memory and images

- **VMA** (Vulkan Memory Allocator) allocates memory, behind a private interface. Its Vulkan functions also come from the loader.
- **The image factory** creates device-local images, host-visible images that the CPU can map (e.g. to save the output of a failed pipeline integration test), and proxy images for images the device does not own, such as swapchain images.
- **Image metadata** tracks the current layout and last access of each image. Barriers therefore only need the destination state: the source state comes from the metadata, which the barrier then updates.
- **Image views:** each image creates a view of itself in its own format when it is created, returned by `getView()`, so that a view lives as long as its image (see [Lifetimes of GPU resources](#lifetimes-of-gpu-resources)). Vulkan only allows views of images with a sampled, storage or attachment usage, so images with transfer usages only have none, and `getView()` returns null. `createView(vkFormat)` creates other views of a mutable-format image, e.g. a UNORM view of an sRGB image. A view holds its image's memory, so it stays valid after the `IImage` is destroyed.

## Commands and synchronization

- Command buffers are **scoped**: they are submitted when they go out of scope, either waiting for completion (sync) or not (async). A future backed by the submission's fence waits for asynchronous commands.
- Image barriers are also scoped: the images added to a barrier recorder get their barriers recorded together, with `synchronization2`, when it goes out of scope.
- Submissions can wait on and signal semaphores, to synchronize with the swapchain for presentation.

## Lifetimes of GPU resources

The GPU executes commands after the code that recorded them has returned. A CPU object that owns a Vulkan resource, such as an image, a view or a pipeline, must therefore stay alive until every submitted command that uses it has finished executing, not only until the commands are recorded.

The engine guarantees it by waiting for the queue to be idle before releasing resources, at a few points:

- **The `Presenter`'s destructor** waits before the frame pipeline, and everything it owns, is destroyed.
- **`Presenter::reset()`** waits before recreating the swapchain and calling `resize()` on its frame pipeline. This is why `IFramePipeline::resize()` requires that no command is still executing: pipelines may destroy and recreate their resources there, and their nested pipelines theirs, through `onWindowResized`.

Between these points, a resource is safe if its owner lives at least until the next of them: an object owned by a frame pipeline, or recreated by `resize()`. This is why images own their views (see [Memory and images](#memory-and-images)): a view created while recording a frame and destroyed at the end of the function would be destroyed before the GPU uses it.

A resource created for a single frame, such as a staging buffer for an upload, has no such owner yet. It needs one that outlives the frame, e.g. one resource per frame in flight, reused when that frame's commands have completed, or a command buffer that holds it until its fence signals. The command buffers don't offer the latter yet.

## Frame pipelines

`IFramePipeline` is the central abstraction for rendering: it records the commands that render a frame into an output image, and adapts to resizes. The ImGui GUI, the ANARI renderer, the Vulkan renderer and the test pipelines implement it, and they can be nested: the ImGui pipeline draws a render panel, which runs a renderer's pipeline into an offscreen image. See [Run-time flow of a frame](index.md#run-time-flow-of-a-frame).

## Tests

- **Unit tests** run without a GPU: the mocked loader returns mocked Vulkan functions, so every Vulkan call can be checked with GoogleMock. The mocks of the private interfaces are in `test_common_im3e_vulkan`; other libraries test against the mocks of the public interfaces in `mock_im3e_vulkan`.
- **Integration tests** need a Vulkan driver and the validation layers. They use the fixtures of `im3e_test_utils`, which create a device with validation enabled, fail if it isn't, and can run a frame pipeline into an image to compare its pixels.

## Known limitations

- **`IDevice` exposes raw Vulkan handles and function tables.** Users call Vulkan directly, so the interfaces don't hide Vulkan from them.
- **Single queue.** `IDevice` has one command queue, used for graphics, transfers and presentation.
- **The window application creates the device.** A host application can't provide its own device, nor create one without GLFW.
- **Few rendering resources yet.** Buffers, descriptor sets and depth images are added by the milestones of the [Vulkan Renderer Plan](../work_in_progress/vulkan_renderer_plan.md) that need them.
