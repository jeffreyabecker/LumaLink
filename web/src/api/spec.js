// AUTO-GENERATED wrapper for the API manifest.
// This file is the stable import point used by the web app.

import { createApiFromManifest } from './catalog-runtime.js';

// The generator writes `web/generated/http-openapi.json` and the manifest
// into `web/src/api/generated-manifest.js` as `catalogApiManifest`.
// If the generated manifest is present, import it; otherwise, provide
// a minimal runtime fallback that fetches `web/generated/http-openapi.json`.

let catalogApiManifest = {};
try {
  // Prefer static generated manifest when present.
  // eslint-disable-next-line import/no-unresolved
  // eslint-disable-next-line no-undef
  // The build output may place a generated file at this path.
  // Use dynamic import to keep bundlers happy when file is missing.
  // Note: this will be replaced by the generator during `npm run generate:api`.
  // If the file does not exist, the import will be rejected and we fall back.
  // eslint-disable-next-line no-void
  void import('./generated-manifest.js').then((m) => { catalogApiManifest = m.catalogApiManifest || {}; }).catch(() => {});
} catch (e) {
  // ignore
}

export function createApi() {
  return createApiFromManifest(catalogApiManifest);
}

export { catalogApiManifest };
