# Math Conventions

Conventions that C++ code and shaders must share: coordinate spaces, their axes, and how matrices are stored and multiplied. A value crossing from one to the other, such as a matrix pushed to a shader, is only correct when both sides follow them.

- [Math Conventions](#math-conventions)
  - [Clip space and normalized device coordinates](#clip-space-and-normalized-device-coordinates)
    - [Use in GUI events](#use-in-gui-events)
  - [Matrices](#matrices)

## Clip space and normalized device coordinates

**Clip coordinates** are the 4D homogeneous coordinates `(x, y, z, w)` produced by the projection matrix (`PerspectiveProjection` in `im3e/anari/src/perspective_projection.h`) applied to view-space positions. Dividing by `w` (the perspective divide) gives **normalized device coordinates (NDC)**, where the visible volume is a fixed box whatever the camera, viewport size or resolution.

IcyMoon follows GLM's right-handed convention, with depth in [0, 1] (`GLM_FORCE_DEPTH_ZERO_TO_ONE` in the root `CMakeLists.txt`):

| Axis | Range in NDC | Direction                                               |
| ---- | ------------ | ------------------------------------------------------- |
| x    | [-1, 1]      | -1 is the left edge of the viewport, +1 the right edge  |
| y    | [-1, 1]      | **positive up**: -1 is the bottom edge, +1 the top edge |
| z    | [0, 1]       | 0 is the near plane, 1 the far plane                    |

Graphics APIs and libraries use different conventions, so be careful when you cross a boundary:

- **Vulkan**: NDC y points **down**. Vulkan pipelines that render with these matrices must flip y, for example with a negative viewport height.
- **ImGui and window pixels**: the origin is at the top-left corner and y points **down**, in pixels. Converting to NDC needs a scale, an offset and a y flip (see below).

### Use in GUI events

`IGuiEventListener` (`im3e/api/gui.h`) receives mouse movements in NDC units rather than in pixels. Listeners therefore do not depend on the GUI library, the panel size or the display scaling. They can also map positions straight into the scene by casting a view ray through them (`ICamera::createViewRayFromNdc`), which is how `MapCameraController::pan` keeps the ground point under the cursor (see [Camera](../architecture/camera.md#navigation)).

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
