# MuseScore Fermata

Tagline: Music beyond notation.

## Project Objective

Extend MuseScore into a richer environment for music
composition, visualization, performance, education
and creative coding.

## Architecture

- Retain the original MuseScore C++ architecture.
- Continue using Qt and QML.
- Do not rewrite existing subsystems unnecessarily.
- Prefer modular, independently testable features.
- Minimize modifications to upstream source files.
- Maintain compatibility with MuseScore file formats.
- Preserve upstream licensing and attribution.

## Repository Rules

- Work directly within this Git repository.
- Inspect git status before modifying files.
- Never overwrite unrelated user changes.
- Create feature branches for substantial changes.
- Do not push or merge without user authorization.
- Never force-push or discard uncommitted changes.

## Development Rules

- Understand existing architecture before implementing.
- Reuse existing MuseScore APIs wherever practical.
- Compile and test all modified components.
- Never claim a successful build unless verified.
- Document architectural decisions and limitations.
- Report any untested functionality.

## Deliverables

For each implementation, report:

1. Features implemented.
2. Files modified.
3. Build and test results.
4. Known issues and limitations.
5. Git branch and commit information.
6. Recommended next steps.