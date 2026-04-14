# LumaLink Naming Lock

This note records the canonical naming policy now that the repo has completed the product-name and namespace cutover.

## Canonical Names

- Use `LumaLink` for user-facing product names, page titles, API titles, and prose references.
- Use `lumalink` for the root C++ namespace and project-owned namespace families such as `lumalink::render`, `lumalink::native`, and `lumalink::test`.
- Use `LUMALINK_` for project-owned compile-time macro prefixes.
- Use `lumalink` for slug-shaped runtime identifiers such as default hostnames and cache-key prefixes.
- Use `lumalink.local` for local network examples.
- Use `lumalink:` for browser metadata and storage-key prefixes.
- Use `lumalink-` for package and tooling identifiers.

## Dependency Surfaces

- Use `LumaLinkHttp.h` for HTTP-library imports.
- Use `LumaLinkPlatform.h` for platform-library imports.
- Do not include dependency-internal headers from either library.
- Filesystem-dependent tests and support helpers must use `lumalink::platform::memory::MemoryFileSystem`.
- Do not keep project-owned aliases for LumaWave symbols when direct `lw::*` usage expresses the real contract.

## Repository Policy

- Do not reintroduce legacy product names, legacy slugs, or transitional namespace aliases in code, docs, tests, or generated artifacts.
- Keep module metadata, generated files, OpenAPI extensions, and frontend metadata aligned with the canonical naming above.
- If a future rename-sensitive surface is added, update it directly to the canonical `LumaLink` or `lumalink` form rather than adding compatibility bridges.
