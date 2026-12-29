# Camera Navigation Progress

Tracks the work on milestone 5 of the [Vulkan Renderer Plan](vulkan_renderer_plan.md#5-camera-navigation), which holds the design and its reasons (see also [Camera](vulkan_renderer_plan.md#camera)). Delete this file when the milestone is done.

## Done

- [x] **Rays through NDC positions** (#169): `createRayFromNdc` in `im3e_utils`, and `createCameraRayFromNdc` in [camera.h](../../im3e/scene/lib/include/im3e/scene/camera.h).

## Current branch: map navigation (#170)

- [x] Add `MapCameraNavigator` to `im3e_scene`, in [map_camera_navigator.h](../../im3e/scene/lib/include/im3e/scene/map_camera_navigator.h), with `pan`, `orbit` and `scaleDistance`.
- [x] Test it with a real camera, in `test_map_camera_navigator.cpp`.
- [x] Update the plan.

## Next stories

- [ ] **Viewport size in mouse events.** Independent.
  - Add it to `IGuiEventListener::MouseMoveEvent`, set by `ImguiRenderPanel`, so that listeners can compute the aspect ratio that `MapCameraNavigator::pan` needs. `AnariMapCamera` ignores it.
- [ ] **Map camera controls**, in `im3e_guis`, used by the viewer. Depends on the navigator and the viewport size.
  - An `IGuiEventListener` with the bindings of [AnariMapCamera](../../im3e/anari/src/anari_map_camera.cpp), which moves the camera with a `MapCameraNavigator`, and its settings as properties.
  - The tilt range is one of these settings, but the configuration of the navigator can't change after its construction yet.
  - The viewer needs an initial camera above the ground that looks at the planes: the default camera is at ground level and looks at the horizon.
- [ ] **Documentation.** Depends on the controls.
  - Update [camera.md](../architecture/camera.md), [index.md](../architecture/index.md), and "Use in GUI events" in [math_conventions.md](../standards/math_conventions.md#use-in-gui-events), which mentions `ICamera::createViewRayFromNdc`.

## Decisions

- `ICamera` is the single source of truth: the navigator and the controls keep no target, distance, heading or tilt, only settings.
- Navigation is a class, `MapCameraNavigator`, rather than free functions: its name says which kind of navigation it is, and it holds the settings that would otherwise be parameters. Other kinds, e.g. for point clouds, get their own navigator, without a common interface for now.
- *Navigators* move a camera, in `im3e_scene`. *Controls* map mouse input to a navigator, in `im3e_guis`.
- `scaleDistance` isn't called zoom, which is kept for a change of focal length.
- The target is at most 10 times the height of the camera above the ground away, including when the camera doesn't look at the ground. This adapts to the scale of the scene without a setting.
- The application creates the controls and gives them to the render panel, which doesn't know cameras.
- The ground is a horizontal plane, at height 0 by default. Picking the scene at the start of a drag comes [later](vulkan_renderer_plan.md#later).

## Open questions

- Should `IGuiEventListener` move out of `gui.h` into its own header, so that listeners don't include Vulkan? Optional.
- Should a right button drag also orbit? The render panel only reacts to the left and middle buttons today. Optional.
- Should the view-projection calculation, duplicated in the frame pipeline and its integration test, become a function of `im3e_scene`? Optional, not needed for rays.
