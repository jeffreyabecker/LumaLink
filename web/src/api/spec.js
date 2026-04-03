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

async function _buildManifestFromSpec(spec)
{
  const manifest = {};
  const components = ((spec.components) || {}).parameters || {};
  for (const [path, pathItem] of Object.entries(spec.paths || {}))
  {
    if (!pathItem || typeof pathItem !== 'object') continue;
    for (const method of ['get','post','put','delete'])
    {
      const operation = pathItem[method];
      if (!operation || typeof operation !== 'object') continue;
      const operationId = operation.operationId || `${method}_${path}`;
      const messageId = ((operation['x-picoled-derived-from'] || {}).messageId) || '';
      const parameters = [];
      const allParams = [].concat(pathItem.parameters || [], operation.parameters || []);
      for (const param of allParams)
      {
        let resolved = param;
        if (param && typeof param === 'object' && param['$ref'])
        {
          const ref = param['$ref'];
          const prefix = '#/components/parameters/';
          if (ref.startsWith(prefix)) resolved = components[ref.substring(prefix.length)];
        }
        if (!resolved || !resolved.in || !resolved.name) continue;
        if (!['path','query'].includes(resolved.in)) continue;
        parameters.push({ sourceKind: resolved.in, sourceName: resolved.name, payloadField: resolved.name });
      }
      manifest[operationId] = {
        operationId,
        proxyPath: (messageId ? messageId.split('.').map(p => p.replace(/[-_]/g, '-').split('-').map((s,i)=> i===0 ? s : s[0].toUpperCase()+s.slice(1)).join('')).join('.') : (operationId)),
        bindingKind: `rest.${method.toUpperCase()}`,
        addressTemplate: path,
        parameters,
        hasBody: !!operation.requestBody,
      };
    }
  }

  return manifest;
}

export async function createApi()
{
  if (!catalogApiManifest || Object.keys(catalogApiManifest).length === 0)
  {
    try {
      const resp = await fetch('/generated/http-openapi.json');
      if (resp.ok)
      {
        const spec = await resp.json();
        catalogApiManifest = await _buildManifestFromSpec(spec);
      }
    }
    catch (e) {
      // fall back to empty manifest
      catalogApiManifest = {};
    }
  }

  return createApiFromManifest(catalogApiManifest);
}

export { catalogApiManifest };
