# HTTP Firmware File Cleanup Backlog

Purpose: reduce superfluous file seams in `modules/http/firmware/` without collapsing real transport boundaries, hiding route ownership, or mixing domain-specific adapter code into overly generic helpers.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: todo.

## Scope

This backlog covers:
- deleting zero-value wrapper files in `modules/http/firmware/`
- collapsing tiny rendering-only helper islands that no longer justify their own files
- standardizing OpenAPI route registration around `HttpOpenApiRouteBuilder` and `HttpOpenApiOperationBuilder`
- shrinking or removing redundant OpenAPI helper functions after builder migration
- verifying that surviving files each own a real transport concern, domain boundary, or reusable helper seam
- updating tests, includes, and nearby docs when cleanup removes or renames files

## Non-Goals

- redesigning the HTTP API shape or changing route behavior beyond file cleanup fallout
- merging unrelated controllers together just to reduce file count
- folding HTTP JSON spec headers into controller implementation files
- moving static web serving, frontend concerns, or non-HTTP module code into this cleanup
- inlining every small class into `HttpModule` when the file still represents a coherent tested adapter seam

## Current Candidate Map

### Clear cleanup targets

- `HttpRenderingRoutes.h` / `HttpRenderingRoutes.cpp`
  - Pure wrapper around `HttpRenderingReadController::registerRoutes()` and `HttpRenderingMutationController::registerRoutes()`.
  - Current evidence: `HttpModule.cpp` is the only meaningful caller.

- `HttpRenderingOpenApi.h` / `HttpRenderingOpenApi.cpp`
  - Very small rendering-only schema-registration island.
  - Holds one rendering schema blob plus `registerRenderingOpenApiSchemas()`.
  - Should be folded into a surviving rendering-owned adapter seam rather than kept as a dedicated two-file island.

### Cleanup targets after standardization

- `HttpOpenApiSupport.h` / `HttpOpenApiSupport.cpp`
  - Currently mixes true shared schema/component registration with ad-hoc operation-shaping helpers.
  - After controller migration to `HttpOpenApiRouteBuilder`, the helper surface should shrink to only the pieces that still provide real shared value.

### Review targets, but do not delete by default

- `HttpCommonSerialization.h` / `HttpCommonSerialization.cpp`
  - Shared response builders used by multiple controllers.
  - May deserve a clearer name later, but is not currently dead or redundant.

- `HttpOpenApiController.h` / `HttpOpenApiController.cpp`
  - Small, but still a coherent dedicated route adapter with test visibility.
  - Only revisit after the broader cleanup if it becomes the last obvious low-value file.

### Explicit non-targets for this backlog

- `HttpCatalogJsonSpecs.h`
- `HttpFoundationJsonSpecs.h`
- `HttpPresetJsonSpecs.h`
- `HttpRenderingJsonSpecs.h`
- `HttpSceneJsonSpecs.h`
- `HttpSystemJsonSpecs.h`
- `HttpRenderingServices.h` / `HttpRenderingServices.cpp`
- `HttpOpenApiAccessor.h` / `HttpOpenApiAccessorImpl.h` / `HttpOpenApiAccessorImpl.cpp`
- controller pairs that each own a real route surface

These files may be small in places, but they currently represent real HTTP transport contracts, reusable service seams, or explicit controller boundaries.

## Architectural Rules

- Prefer deleting pure wrappers over creating new compatibility seams.
- Keep rendering-specific adapter behavior in rendering-owned files rather than moving it into generic HTTP helpers without need.
- Use `HttpOpenApiRouteBuilder` and `HttpOpenApiOperationBuilder` as the canonical route-registration style where they can express the route cleanly.
- If the builder is missing a repeated capability, extend the builder instead of duplicating more raw `JsonDocument` assembly in controllers.
- Keep JSON spec headers explicit and testable; do not hide them inside large controller files just to reduce file count.
- Preserve readable explicit route registration in `HttpModule` and controller classes.

## Work Phases

## Phase 0 - Baseline and Exit Criteria

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTPFILE-01 | todo | Confirm the file inventory and classify each `modules/http/firmware/` file as wrapper, controller, service, JSON contract, OpenAPI support, or module wiring | - | The cleanup target list is explicit and no contract or controller file is being removed only because it is small |
| HTTPFILE-02 | todo | Define exit criteria for this cleanup pass | HTTPFILE-01 | Exit criteria state which files must be removed or merged, which files are intentionally preserved, and which helper surfaces should shrink |

## Phase 1 - Remove Pure Wrapper Files

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTPFILE-03 | todo | Inline rendering route registration into `HttpModule::ensureRenderingRoutes()` and delete `HttpRenderingRoutes.h` / `HttpRenderingRoutes.cpp` | HTTPFILE-02 | `HttpModule` calls the two rendering controllers directly, there is no dedicated rendering-routes wrapper file, and includes are updated cleanly |
| HTTPFILE-04 | todo | Update tests, includes, and comments affected by the rendering-routes wrapper deletion | HTTPFILE-03 | The repo builds without references to `HttpRenderingRoutes.*` and no docs or tests describe that wrapper as a current seam |

## Phase 2 - Collapse Rendering-Only Helper Islands

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTPFILE-05 | todo | Move `RenderingSchemasJson` and `registerRenderingOpenApiSchemas()` out of `HttpRenderingOpenApi.h` / `HttpRenderingOpenApi.cpp` into a surviving rendering-owned adapter seam | HTTPFILE-02 | Rendering OpenAPI schema registration lives beside other rendering HTTP adapter support rather than in a two-file island |
| HTTPFILE-06 | todo | Delete `HttpRenderingOpenApi.h` / `HttpRenderingOpenApi.cpp` and update rendering controllers to include the surviving rendering support seam | HTTPFILE-05 | No source file includes `HttpRenderingOpenApi.h`; rendering controllers still register the same schemas without behavior change |
| HTTPFILE-07 | todo | Verify that rendering-specific OpenAPI schema support did not migrate into an overly generic helper by accident | HTTPFILE-05 | The surviving owner of rendering schema registration is still clearly rendering-specific and does not make `HttpOpenApiSupport` a dumping ground |

## Phase 3 - Standardize OpenAPI Route Registration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTPFILE-08 | todo | Migrate `HttpRenderingReadController` and `HttpRenderingMutationController` OpenAPI registration to `HttpOpenApiRouteBuilder` / `HttpOpenApiOperationBuilder` | HTTPFILE-06 | Rendering controllers no longer hand-assemble route documents with repetitive raw `JsonDocument` code for ordinary route metadata |
| HTTPFILE-09 | todo | Migrate `HttpCatalogController` and `HttpPresetController` OpenAPI registration to the same builder pattern | HTTPFILE-08 | Catalog and preset OpenAPI registration uses the same builder style already present in system and scene controllers |
| HTTPFILE-10 | todo | Re-evaluate `HttpOpenApiSupport` after builder migration and remove `addJsonRequestBody`, `addJsonResponse`, and `addProblemResponse` if they no longer carry real shared value | HTTPFILE-09 | `HttpOpenApiSupport` contains only necessary shared schema or component helpers and no longer duplicates builder responsibilities |
| HTTPFILE-11 | todo | If repeated OpenAPI patterns remain awkward, extend `HttpOpenApiRouteBuilder` or `HttpOpenApiOperationBuilder` instead of reintroducing new ad-hoc helper files | HTTPFILE-08 | Any new helper surface lives in the existing builder seam and reduces raw JSON duplication across controllers |

## Phase 4 - Review Surviving Helper Files

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTPFILE-12 | todo | Reassess whether `HttpCommonSerialization.*` should keep its current name or be renamed to better match its role as shared response builders | HTTPFILE-10 | There is an explicit keep-or-rename decision with rationale; no rename happens unless it materially improves clarity |
| HTTPFILE-13 | deferred | Revisit `HttpOpenApiController.*` only after the higher-value cleanup is complete | HTTPFILE-10 | A conscious decision is recorded to keep the dedicated controller seam or inline it, based on real value rather than file-count pressure |

## Phase 5 - Validation and Repo Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTPFILE-14 | todo | Update affected native tests and any fixture includes to reflect deleted or merged files | HTTPFILE-04, HTTPFILE-06, HTTPFILE-10 | Tests compile cleanly and do not include removed headers |
| HTTPFILE-15 | todo | Run the relevant native test coverage for HTTP adapters and JSON/OpenAPI registration | HTTPFILE-14 | Native tests pass and there is no regression in route registration or schema contribution behavior |
| HTTPFILE-16 | todo | Remove stale comments, docs, and backlog notes that describe deleted wrapper files or obsolete OpenAPI helper patterns as current structure | HTTPFILE-15 | The repo no longer documents removed files or old helper patterns as the preferred structure |

## Sequencing Notes

- Start with `HttpRenderingRoutes.*`; it is the clearest zero-value wrapper and should disappear first.
- Collapse `HttpRenderingOpenApi.*` before standardizing controller OpenAPI registration so the rendering seam settles once.
- Use the existing builder pattern already present in system and scene controllers as the target style for rendering, catalog, and preset controllers.
- Do not merge JSON spec headers into controllers during this cleanup. Those headers are part of the explicit transport contract surface and already have focused native test coverage.
- Do not move rendering-only schema registration into generic support unless there is a compelling reuse case beyond rendering.

## Source References

- `modules/http/firmware/HttpModule.cpp`
- `modules/http/firmware/HttpRenderingRoutes.h`
- `modules/http/firmware/HttpRenderingRoutes.cpp`
- `modules/http/firmware/HttpRenderingOpenApi.h`
- `modules/http/firmware/HttpRenderingOpenApi.cpp`
- `modules/http/firmware/HttpOpenApiAccessor.h`
- `modules/http/firmware/HttpOpenApiSupport.h`
- `modules/http/firmware/HttpOpenApiSupport.cpp`
- `modules/http/firmware/HttpCatalogController.cpp`
- `modules/http/firmware/HttpPresetController.cpp`
- `modules/http/firmware/HttpRenderingReadController.cpp`
- `modules/http/firmware/HttpRenderingMutationController.cpp`
- `modules/http/firmware/HttpSceneController.cpp`
- `modules/http/firmware/HttpSystemController.cpp`
- `docs/vision-plan/07-web-and-http.md`
