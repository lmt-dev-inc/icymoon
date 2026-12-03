# IcyMoon

## Architecture

How the project is designed and why.

- [Overview](architecture/index.md): libraries and applications of the project, how they depend on each other, shared design patterns and the run-time flow of a frame.
- [Camera](architecture/camera.md): camera, map camera controller and ANARI adapter, how changes flow between them, navigation and how to use the camera with a renderer.
- [Vulkan](architecture/vulkan.md): the Vulkan library, its interfaces, device creation, memory, synchronization, tests and known limitations.

## Standards

Rules that code must follow, checked in code review.

- [Code Standards](standards/code_standards.md): rules for C++ code, Slang shaders and CMake scripts, and options to enforce them automatically.
- [Math Conventions](standards/math_conventions.md): coordinate spaces and their axes, and how matrices are stored and multiplied in C++ and in shaders.

## Development

How to work on the project.

- [GitHub Actions](development/github_actions.md): how the workflows are organized, and how to add configurations, triggers and checks.

## Work in progress

Temporary documents: reviews, plans and trackers, to delete once their content is done or moved into the documents above.

- [Architecture Review](work_in_progress/architecture_review.md): inconsistencies in the current architecture, preparation for new renderers, and a roadmap of proposed changes.
- [Vulkan Renderer Plan](work_in_progress/vulkan_renderer_plan.md): milestones to build a Vulkan renderer with Slang shaders and replace ANARI.
