# MSAA to-do list

Steps to add multi-sample anti-aliasing to the Vulkan renderer, as planned in milestone 6 of [vulkan_renderer_plan.md](vulkan_renderer_plan.md). Each step builds and passes the tests on its own.

Done before this list: the render target's color image has the format of the output image (`IFramePipeline::resize()` takes the format), so it can be resolved without a format conversion.

## 1. Multisampled images

- [ ] Add a sample count to `ImageConfig` (`im3e/vulkan/image.h`), `VK_SAMPLE_COUNT_1_BIT` by default.
- [ ] Use it in `VkImageCreateInfo::samples` in [vulkan_images.cpp](../../im3e/vulkan/lib/src/vulkan_images.cpp), instead of the hard-coded `VK_SAMPLE_COUNT_1_BIT`.
- [ ] Update the unit tests that check `samples` in [test_vulkan_images.cpp](../../im3e/vulkan/test/unit/test_vulkan_images.cpp), and add one with a sample count other than 1.
- [ ] Optional: let multisampled attachments use `VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT` with lazily allocated memory, as they are never read after the render pass. It saves memory on tiled GPUs.

## 2. Supported sample counts

- [ ] Query the sample counts the device supports for the render target: `framebufferColorSampleCounts & framebufferDepthSampleCounts` from `VkPhysicalDeviceLimits`. MSAA is not a feature to enable at device creation.
- [ ] Decide where it lives: on `IDevice` (and `MockDevice`), or a helper in `im3e_vulkan` taking the physical device.
- [ ] Add a helper that picks the highest supported count not above a requested one, e.g. 4 requested on a device supporting 1 and 2 gives 2.
- [ ] Unit tests for both.

## 3. Sample count in the graphics pipeline

- [ ] Add a sample count to `GraphicsPipelineConfig` ([shader_utils.h](../../im3e/vulkan/lib/include/im3e/vulkan/shader_utils.h)), 1 by default.
- [ ] Use it in `rasterizationSamples` in [shader_utils.cpp](../../im3e/vulkan/lib/src/shader_utils.cpp).
- [ ] Add the sample count to `VulkanRenderTargetFormat`, or next to it, so that the plane renderer and the render target get the same value.
- [ ] Pass it from `createVulkanPlaneRenderer` to the pipeline config.
- [ ] Unit tests in [test_shader_utils.cpp](../../im3e/vulkan/test/unit/test_shader_utils.cpp) and [test_vulkan_plane_renderer.cpp](../../im3e/render/vulkan/test/unit/test_vulkan_plane_renderer.cpp).

## 4. Multisampled render target with resolve

In [vulkan_render_target.cpp](../../im3e/render/vulkan/lib/src/vulkan_render_target.cpp):

- [ ] When the sample count is above 1, create a multisampled color image and a multisampled depth buffer, plus the single-sampled color image to resolve into. With a count of 1, keep today's images.
- [ ] Resolve in the render pass: set `resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT`, `resolveImageView` and `resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL` on the color attachment, and `storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE` for the multisampled color.
- [ ] Add a barrier for the resolve image before rendering (color attachment output stage and write access, `COLOR_ATTACHMENT_OPTIMAL` layout).
- [ ] Blit the resolve image to the output image, as today.
- [ ] Depth needs no resolve: its `storeOp` stays `DONT_CARE`.
- [ ] Check that an sRGB resolve averages in linear space (Vulkan spec, or compare edge pixels with the validation layers on).
- [ ] Unit tests in [test_vulkan_render_target.cpp](../../im3e/render/vulkan/test/unit/test_vulkan_render_target.cpp): images created with and without MSAA, resolve settings in `VkRenderingInfo`, barriers.

## 5. Sample count in the frame pipeline

- [ ] Give `VulkanFramePipeline` a sample count, 4 by default, lowered to what the device supports (step 2).
- [ ] Pass it to the plane renderer and the render target in `resize()`.
- [ ] Recreate the plane renderer when the sample count changes, as for the format.
- [ ] Unit tests in [test_vulkan_frame_pipeline.cpp](../../im3e/render/vulkan/test/unit/test_vulkan_frame_pipeline.cpp).

## 6. Integration tests

- [ ] Check that the existing tests in [integration_vulkan_frame_pipeline.cpp](../../im3e/render/vulkan/test/integration/integration_vulkan_frame_pipeline.cpp) still pass: their checked pixels are on both sides of the edges, which MSAA now blends. Move them away from the edges, or run them with a sample count of 1.
- [ ] Add a test with MSAA that checks an edge pixel is a blend of the two colors.
- [ ] Make sure CI's software rasterizer supports the sample count used (4 is the safe choice).

## 7. Sample count as a property

- [ ] Expose the sample count as a `Property` of the frame pipeline, limited to the supported counts. A plain min/max isn't enough: valid values are powers of two the device supports.
- [ ] Rebuild at a safe point when it changes: the graphics pipeline and the render target can't be destroyed while frames in flight use them (see the precondition of `IFramePipeline::resize()`).
- [ ] Show it in the GUI.

## Later

- [ ] Resolve directly into the output image and drop the blit. The formats already match. The output images then need `VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT`: the render panel's output and the test output images.
- [ ] Remove this file once MSAA is done, and move what's worth keeping to [docs/architecture/](../architecture/).
