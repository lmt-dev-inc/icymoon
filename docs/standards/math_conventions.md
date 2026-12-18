# Math Conventions

Conventions that C++ code and shaders must share: coordinate spaces, their axes, and how matrices are built, stored and multiplied. A value crossing from one to the other, such as a matrix pushed to a shader, is only correct when both sides follow them.

- [Math Conventions](#math-conventions)
  - [World and object axes](#world-and-object-axes)
  - [Clip space and normalized device coordinates](#clip-space-and-normalized-device-coordinates)
    - [Reversed depth](#reversed-depth)
    - [Use in GUI events](#use-in-gui-events)
  - [Projection matrices](#projection-matrices)
  - [Matrices](#matrices)
  - [ANARI (legacy)](#anari-legacy)

## World and object axes

IcyMoon follows the conventions of [glTF](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#coordinate-system-and-units), which agree with GLM's:

- **The world is right-handed, with +Y up.** Data that uses another convention, such as Z-up terrain or USD stages, is converted when it is loaded.
- **An orientation is a rotation** from the local axes of an object to the axes of its parent, or of the world. It has no direction of its own: which local axis an object faces along depends on the kind of object.
- **Cameras and lights look along their local -Z axis**, with local +Y up and local +X to the right, as glTF's [cameras](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#cameras) and [lights](https://github.com/KhronosGroup/glTF/blob/main/extensions/2.0/Khronos/KHR_lights_punctual/README.md#adding-light-instances-to-nodes). A camera's local space is the view space described below. Its forward direction in the world is `orientation * glm::vec3{0.0F, 0.0F, -1.0F}`, and `glm::quatLookAtRH(direction, up)` builds its orientation.
- **Other objects face their local +Z axis**, with local +Y up, as the front of a glTF asset does. Their right is then local -X. This only matters for objects that have a front.

The two conventions differ on purpose. A camera looking down -Z maps what is in front of it to negative z in view space, as projection matrices expect. An object facing +Z shows its front to a camera that has no rotation and stands on the +Z side of the object, looking back at it.

## Clip space and normalized device coordinates

**Clip coordinates** are the 4D homogeneous coordinates `(x, y, z, w)` produced by the projection matrix applied to view-space positions. Dividing by `w` (the perspective divide) gives **normalized device coordinates (NDC)**, where the visible volume is a fixed box whatever the camera, viewport size or resolution.

View space is the local space of the camera (see [World and object axes](#world-and-object-axes)): x points right, y up, and the camera looks down -z, as in GLM. NDC follow Vulkan, with **y pointing down** and depth in [0, 1]:

| Axis | Range in NDC | Direction                                                 |
| ---- | ------------ | --------------------------------------------------------- |
| x    | [-1, 1]      | -1 is the left edge of the viewport, +1 the right edge    |
| y    | [-1, 1]      | **positive down**: -1 is the top edge, +1 the bottom edge |
| z    | [0, 1]       | **reversed**: 1 is the near plane, 0 the far plane        |

Projection matrices therefore map y pointing up in view space to y pointing down in NDC: a point at the top of the field of view lands at y = -1 (see [Projection matrices](#projection-matrices)). From clip space on, everything agrees on y pointing down:

- **Vulkan**: NDC, framebuffers and `SV_Position` in shaders. Pipelines need no flip: viewports have a positive height.
- **Images**: row 0 is the top row, in Vulkan images as in ImGui textures.
- **ImGui and window pixels**: the origin is at the top-left corner, in pixels. Converting to NDC is a scale and an offset (see below).

### Reversed depth

Depth is reversed ("reversed-Z"): 1 at the near plane, 0 at the far plane. Scenes range from centimetres to hundreds of kilometres, and reversed depth keeps distant surfaces apart where the usual direction would make them z-fight.

A perspective projection stores depth along a 1/distance curve, which spends most of the [0, 1] range just past the near plane. With 0 at near, distant geometry is squeezed into values close to 1. Floats are coarsest there, so distant surfaces up to tens of metres apart can't be told apart. With 1 at near, distant geometry gets values close to 0, where floats are finest. The two effects then roughly cancel: the smallest resolvable distance is about `1.2e-7 × distance`, e.g. about 1 mm at 10 km, whatever the near distance.

This only works with a float depth format:

- **Depth buffers are `VK_FORMAT_D32_SFLOAT`.** Integer formats, such as `D24_UNORM`, have equal steps everywhere, so reversing gains nothing.
- **Depth is cleared to 0**, the far plane, and tested with `VK_COMPARE_OP_GREATER` (or `GREATER_OR_EQUAL`): closer is greater.
- **The projection matrix reverses depth**.

### Use in GUI events

`IGuiEventListener` (`im3e/api/gui.h`) receives mouse movements in NDC units rather than in pixels, with y pointing down. Listeners therefore do not depend on the GUI library, the panel size or the display scaling. They can also map positions straight into the scene by casting a view ray through them (`ICamera::createViewRayFromNdc`), which is how `MapCameraController::pan` keeps the ground point under the cursor (see [Camera](../architecture/camera.md#navigation)).

## Projection matrices

Projection matrices produce the clip space described above, with y pointing down and reversed depth. They are only built by our own functions, which return them ready to use: callers never flip y or depth.

Internally, these functions use GLM, whose projection functions (`glm::perspective`, `glm::ortho`, `glm::frustum`, `glm::infinitePerspective`...) produce OpenGL's clip space, where y points **up**. GLM's depth range is already [0, 1], as the root `CMakeLists.txt` defines `GLM_FORCE_DEPTH_ZERO_TO_ONE`, but GLM has no option for the direction of y, nor for reversed depth. So each of our functions:

- flips y in GLM's result: `matrix[1][1] *= -1.0F`;
- passes the near and far distances to GLM swapped, e.g. `glm::perspective(fovY, aspectRatio, far, near)`, which produces reversed depth.

- **Don't call GLM's projection functions directly** outside our projection functions: their result doesn't follow our convention.
- **Don't use `glm::project` and `glm::unProject`**: they expect OpenGL window coordinates, whose origin is at the bottom-left corner.
- **Don't copy y flips from OpenGL code.** Code written for OpenGL often flips y to compensate for its bottom-left origin, e.g. `uv.y = 1.0 - uv.y`. Here, NDC map to texture coordinates with `uv = ndc * 0.5 + 0.5`, without a flip.
- **Winding is as in OpenGL.** Triangles listed counter-clockwise as seen from the camera, in y-up view space, are counter-clockwise on screen: they are front faces with `VK_FRONT_FACE_COUNTER_CLOCKWISE`.

## Matrices

Matrices are GLM matrices in C++, and `floatNxM` matrices in Slang. Both sides use **column vectors** and store matrices **column-major**, so that a matrix copied as raw memory from C++ to a shader, e.g. as a push constant, means the same on both sides:

- GLM stores matrices column-major.
- `im3e_shader_compiler` compiles every shader with Slang's column-major layout (`defaultMatrixLayoutMode` in [im3e_shader_compiler.cpp](../../im3e/shader/compiler/app/im3e_shader_compiler.cpp)). Slang's own default is row-major, which would transpose every matrix coming from C++. Don't override the layout in a shader (`row_major`).

| Operation              | C++ (GLM)                     | Slang                               |
| ---------------------- | ----------------------------- | ----------------------------------- |
| Transform a vector     | `matrix * vector`             | `mul(matrix, vector)`               |
| Combine transforms     | `projection * view * model`   | `mul(projection, mul(view, model))` |
| Access by single index | `matrix[i]` is **column** `i` | `matrix[i]` is **row** `i`          |

The last row is the one difference left: GLM indexes columns first, Slang (like HLSL) rows first. Code that indexes matrices, rather than multiplying them, must account for it.

Angles are in radians, on both sides.

## ANARI (legacy)

`im3e_anari` predates these conventions in two places, until it is deleted (milestone 10 of the [Vulkan Renderer Plan](../work_in_progress/vulkan_renderer_plan.md)):

- `PerspectiveProjection::getMatrix()` returns GLM's matrix unchanged, in OpenGL's clip space with y up. ANARI doesn't use it: it receives the camera's parameters (field of view, aspect ratio, position, direction...) and builds its own projection. Don't use this matrix to render.
- ANARI images are stored bottom row first. `AnariFramePipeline` flips their rows when copying them to a Vulkan image.

Its camera follows the NDC of GUI events above: `createViewRayFromNdc` takes NDC with y pointing down.
