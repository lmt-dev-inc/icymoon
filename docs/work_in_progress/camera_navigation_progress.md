# Camera Navigation Progress

Tracks the work on milestone 5 of the [Vulkan Renderer Plan](vulkan_renderer_plan.md#5-camera-navigation), which holds the design and its reasons (see also [Camera](vulkan_renderer_plan.md#camera)). Delete this file when the milestone is done.

## Current branch: rays through NDC positions (#169)

Done:

- [x] Update the plan.
- [x] Implement `createRayFromNdc(inverseProjection, ndcPoint)` in `im3e_utils`.

To do:

- [x] Add `test_ray.cpp` to `test_im3e_utils`, with matrices built by hand:
  - [x] identity matrix: the ray through (0, 0) starts at (0, 0, 1) and points along (0, 0, -1), as depth is reversed;
  - [x] translation and non-uniform scale: the origin follows, and the direction is normalized;
  - [x] corners (±1, ±1).
- [x] Add `createCameraRayFromNdc(camera, aspectRatio, ndcPoint)` to [camera.h](../../im3e/scene/lib/include/im3e/scene/camera.h):
  1. create the ray in view space, with `createRayFromNdc(glm::inverse(calculatePerspectiveProjection(camera, aspectRatio)), ndcPoint)`;
  2. transform it to world space: `origin = position + orientation * viewOrigin`, `direction = orientation * viewDirection`.
- [x] Test it in `test_camera.cpp`:
  - [x] default camera, center ray: starts at (0, 0, -near) and points along (0, 0, -1);
  - [x] top right corner, NDC (1, -1), for two aspect ratios: points along (tan(fovY / 2) * aspectRatio, tan(fovY / 2), -1), normalized;
  - [x] camera with a position and an orientation;
  - [x] camera far from the origin, e.g. (3700, 5000, 4000), with a tight tolerance on the direction: fails if the view-projection matrix is inverted instead;
  - [X] aspect ratio of 0 throws.
- [x] Build and run the unit tests.

## Next stories

- [ ] **Map navigation functions**, in `im3e_scene`. Depends on the rays.
  - Pan, zoom and orbit as free functions that change the pose of an `ICamera`, with the ground height as a parameter.
  - The math can be adapted from the [ANARI controller](../../im3e/anari/src/map_camera_controller.cpp).
- [ ] **Viewport size in mouse events.** Independent.
  - Add it to `IGuiEventListener::MouseMoveEvent`, set by `ImguiRenderPanel`. `AnariMapCamera` ignores it.
- [ ] **Map camera controls**, in `im3e_guis`, used by the viewer. Depends on the two stories above.
  - An `IGuiEventListener` with the bindings of [AnariMapCamera](../../im3e/anari/src/anari_map_camera.cpp), and its settings as properties.
- [ ] **Documentation.** Depends on the controls.
  - Update [camera.md](../architecture/camera.md), [index.md](../architecture/index.md), and "Use in GUI events" in [math_conventions.md](../standards/math_conventions.md#use-in-gui-events), which mentions `ICamera::createViewRayFromNdc`.

## Decisions

- `ICamera` is the single source of truth: the controls keep no target, distance, heading or tilt, only settings.
- No `MapCameraController` class in the new code: navigation functions in `im3e_scene`, mouse bindings in `im3e_guis`.
- The application creates the controls and gives them to the render panel, which doesn't know cameras.
- The ground is the horizontal plane at height 0. Picking the scene at the start of a drag comes [later](vulkan_renderer_plan.md#later).

## Open questions

- What do zoom and orbit pivot around when the camera's forward direction doesn't meet the ground? Suggestion: a point at a fixed distance in front of the camera.
- Should `IGuiEventListener` move out of `gui.h` into its own header, so that listeners don't include Vulkan? Optional.
- Should a right button drag also orbit? The render panel only reacts to the left and middle buttons today. Optional.
- Should the view-projection calculation, duplicated in the frame pipeline and its integration test, become a function of `im3e_scene`? Optional, not needed for rays.
