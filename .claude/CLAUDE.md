# IcyMoon

C++/CMake/Conan library. Documentation index: [docs/index.md](../docs/index.md).

## Building and testing

Use the `build-and-test` skill ([.claude/skills/build-and-test/SKILL.md](skills/build-and-test/SKILL.md)) to configure, build, run tests and validate changes. Use only the commands it describes.

## Working with tools

Permission rules match simple commands, and anything added to a command can require an approval. Keep approvals rare and easy to review:

- Read, search and edit files with the dedicated tools (Read, Grep, Glob, Edit, Write), not with shell commands such as `cat`, `grep`, `sed` or heredocs. For several changes, send several edits at once.
- Never use Python, or another script, to edit or search files. Python isn't pre-approved, for security reasons. If a task really needs a script, explain why before running it.
- Run one command per call. Don't add pipes, conditions, redirections or unrelated commands to filter or combine results.

## Rules

Code must follow the code standards. Reviews check changes against them:

@../docs/standards/code_standards.md

## Reference

Read these before changing the matching areas:

- Architecture overview and design patterns: [docs/architecture/index.md](../docs/architecture/index.md)
- Camera, Vulkan: [docs/architecture/](../docs/architecture/)
- Coordinate spaces, matrices in C++ and shaders: [docs/standards/math_conventions.md](../docs/standards/math_conventions.md)
- CI workflows: [docs/development/github_actions.md](../docs/development/github_actions.md)
