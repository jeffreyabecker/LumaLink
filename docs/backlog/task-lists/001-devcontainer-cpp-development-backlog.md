# LumaLink Devcontainer for C++ Development Backlog

Purpose: add a VS Code devcontainer that supports native C++ build and debug workflows, plus browser access to the web-server surface from outside the container.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/vision-plan/09-build-system.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/usage/web-ui-authoring-guidance.md`
- `docs/usage/frontend-http-api-baseline.md`
- `CMakePresets.json`
- `modules/frontend_core/web/package.json`
- `.vscode/tasks.json`

## Problem Statement

The repository currently has a strong native build and web development workflow on the host machine, but it does not yet provide a checked-in devcontainer for VS Code-based C++ development.

We need a containerized setup that can:

- build and debug the native C++ application from inside the container,
- preserve the existing CMake preset workflow instead of inventing a parallel build system,
- expose the backend HTTP service so the host browser can reach it,
- expose the Vite dev server so frontend work remains usable from outside the container,
- keep the setup reproducible for new contributors and CI-adjacent local validation.

## Recommended End State

The target shape is:

1. A checked-in `.devcontainer/` definition based on a Linux image with the native toolchain installed.
2. The container defaults directly to the existing `linux-gcc-debug` preset, not a separate bespoke CMake flow.
3. Native debugging works through VS Code with `gdb` or an equivalent debugger supported by the container image.
4. The backend HTTP server listens on a container-reachable interface and is exposed through forwarded or published ports.
5. The Vite dev server also binds to a container-reachable interface so the host browser can open the UI directly.
6. The devcontainer opens ready for C++ work, native app debugging, native tests, and web UI iteration without manual setup steps.

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| DCC-DEC-1 | done | Should the container image use a broad Ubuntu base with manual package installs, or a Microsoft/devcontainer-style base image with features layered on top? | Selected: use a plain Linux base image with explicit package installs so the toolchain remains easy to audit and keep aligned with the repo's native Linux build path |
| DCC-DEC-2 | done | Should the default workflow target `linux-gcc-debug` directly, or should the container override any environment variables to make that preset implicit? | Selected: target `linux-gcc-debug` directly and keep the container aligned with the Linux CMake path; no MSVC-specific container workflow is needed |
| DCC-DEC-3 | done | Should the backend bind address be configurable through an existing runtime option, or should the devcontainer workflow add a dedicated host-binding flag if one does not already exist? | Selected: use the existing `--http-port` host-binding seam in `native_runtime` so the service can be reached from outside the container |
| DCC-DEC-4 | done | Should the Vite dev server be launched by a checked-in VS Code task, the package script, or a devcontainer post-start command? | Selected: launch the browser-facing workflow through a checked-in VS Code task, with the package script remaining the lower-level primitive |
| DCC-DEC-5 | done | Should the container be optimized for native app debugging only, or also for native tests in the same image? | Selected: support native tests in the same image as part of the first pass, because the Linux preset already carries both workflows |

## Phase 1 - Container And Toolchain Design

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| DCC-01 | done | Define the devcontainer scope, host OS assumptions, and supported developer workflow | none | The container is explicitly scoped to Linux-hosted native development with browser access to exposed services and includes both native app and native test workflows; the documentation also leaves room for future embedded toolchains and debugger support in a separate lane |
| DCC-02 | done | Choose the plain Linux base image and install set for CMake, Ninja, GCC, GDB, Python, and Node | DCC-01 | The selected image can build the repo's native app and native test targets and run the web dev scripts without missing toolchain pieces; the chosen base should stay easy to extend later if embedded toolchains or cross-debuggers need to be layered on in a follow-on scope |
| DCC-03 | done | Decide how the container will expose debug and web ports to the host | DCC-01 | The plan names the backend port, Vite port, and the required bind behavior for each service, with the backend using the existing `--http-port` seam and the web task using the container-facing Vite port from the current workflow plan |
| DCC-04 | done | Verify which container privileges or security settings are needed for debugger attachment | DCC-02 | The chosen container settings include ptrace-friendly debugger access for gdb, such as `SYS_PTRACE` plus an unconfined seccomp profile, so source-level debugging works in the container |

## Phase 2 - Devcontainer Bootstrap

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| DCC-10 | todo | Add `.devcontainer/devcontainer.json` with the workspace mount, forwarded ports, and startup defaults | DCC-02, DCC-03 | VS Code can reopen the repo in the container with the expected ports published and the right workspace path |
| DCC-11 | todo | Add a container Dockerfile or feature set that installs the repo's native and web prerequisites on the chosen Linux base image | DCC-02 | The container image includes everything needed to configure, build, and debug the native app plus the web frontend |
| DCC-12 | todo | Add any required container environment variables for CMake, Node, and runtime URL configuration | DCC-10 | The devcontainer starts with the same assumptions the repo's scripts expect during local development |
| DCC-13 | todo | Add post-create or post-start setup steps for dependency installation and web-tooling readiness | DCC-11 | A fresh container can open into a working state without manual package bootstrapping |

## Phase 3 - Native Build And Debug Workflow

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| DCC-20 | todo | Confirm the container uses the existing Linux CMake preset and native build commands | DCC-10 | The devcontainer builds the same targets through the checked-in `linux-gcc-debug` workflow rather than a separate container-specific build path |
| DCC-21 | todo | Add or validate VS Code launch configuration for debugging the native app inside the container | DCC-04, DCC-20 | A developer can start the native app under the debugger from VS Code in the container |
| DCC-22 | todo | Validate source-level debugging, breakpoint hit behavior, and symbol resolution in the container image | DCC-21 | Native breakpoints and stepping work in the containerized debug session |
| DCC-23 | todo | Confirm the native test workflow still works from the container even if app debugging is the primary first pass | DCC-20 | Native tests remain available through the same container image and preset flow and are part of the first-pass devcontainer scope |

## Phase 4 - Web Server Exposure And Frontend Workflow

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| DCC-30 | todo | Ensure the backend HTTP server binds to an interface reachable from outside the container | DCC-03 | The host browser can reach the backend at a forwarded or published port through the existing `--http-port` runtime seam instead of being limited to loopback inside the container |
| DCC-31 | todo | Ensure the Vite dev server binds to a container-reachable host and uses the expected API base URL | DCC-03 | The host browser can load the frontend from the forwarded Vite port and the UI can reach the backend API |
| DCC-32 | todo | Add or adapt a checked-in VS Code task for starting the native app and Vite together in the container | DCC-20, DCC-31, DCC-DEC-4 | One developer action starts the browser-facing workflow without manual command sequencing |
| DCC-33 | todo | Validate that the generated web API client and module alias flow still work inside the container | DCC-32 | The web workflow can regenerate API/client artifacts and run successfully in-container |

## Phase 5 - Validation And Documentation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| DCC-40 | todo | Add a container validation checklist for native build, native debug, native tests, and web access | DCC-22, DCC-23, DCC-31 | Contributors can verify the container setup with a short repeatable checklist |
| DCC-41 | todo | Update build or workflow docs to mention the devcontainer as an option for C++ development | DCC-10, DCC-40 | The repo documents how the container fits the existing CMake and web workflow |
| DCC-42 | todo | Confirm the devcontainer does not change the non-container host workflow unexpectedly | DCC-10 | Host-based development still works and the container remains an additive path |
| DCC-43 | todo | Record any remaining environment-specific limitations or follow-up work for Windows-hosted debugging | DCC-42 | The backlog states any known gaps clearly instead of hiding them |

## Sequencing Notes

- Start with the container toolchain and host-exposure decisions before writing config files.
- Treat backend reachability and debugger attachment as first-class requirements, not postscript cleanup.
- Keep the devcontainer aligned with the existing Linux preset and web scripts unless the configuration proves that an adjustment is necessary.
- If the backend cannot already bind to a container-reachable interface, fix that at the runtime boundary rather than relying on brittle port-forward hacks.
